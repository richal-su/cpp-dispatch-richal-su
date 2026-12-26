#include "dispatch/masters.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <tuple>
#include <unordered_set>
#include <utility>

#include "csv.hpp"
#include "dispatch/store.hpp"
#include "validation.hpp"

namespace dispatch {

std::vector<Master> read_masters(std::istream& in) {
    std::string line;
    if (!std::getline(in, line)) {
        throw ParseError("мастера: первая строка — не заголовок");
    }
    detail::strip_cr(line);
    detail::strip_utf8_bom(line);
    if (line != "мастер;специальность") {
        throw ParseError("мастера: первая строка — не заголовок");
    }

    std::vector<Master> masters;
    std::unordered_set<std::string> names;
    std::size_t line_no = 1;
    while (std::getline(in, line)) {
        ++line_no;
        detail::strip_cr(line);
        if (line.find_first_not_of(" \t\r\n\f\v") == std::string::npos) {
            continue;
        }
        const std::string prefix = "мастера, строка " + std::to_string(line_no) + ": ";
        const auto fields = std::count(line.begin(), line.end(), ';') + 1;
        if (fields != 2) {
            throw ParseError(prefix + "полей " + std::to_string(fields) + ", нужно 2");
        }
        const auto separator = line.find(';');
        Master master{line.substr(0, separator), line.substr(separator + 1)};
        if (master.name.find_first_not_of(" \t\r\n\f\v") == std::string::npos) {
            throw ParseError(prefix + "пустая фамилия");
        }
        if (master.specialty != "универсал" && std::find(detail::kKinds.begin(), detail::kKinds.end(),
                                                         master.specialty) == detail::kKinds.end()) {
            throw ParseError(prefix + "неизвестная специальность «" + master.specialty + "»");
        }
        if (!names.insert(master.name).second) {
            throw ParseError(prefix + "мастер «" + master.name + "» уже есть");
        }
        masters.push_back(std::move(master));
    }
    if (in.bad()) {
        throw ParseError("мастера: ошибка чтения файла");
    }
    return masters;
}

std::vector<Master> load_masters(const std::string& path) {
    std::ifstream in(std::filesystem::path(std::u8string(path.begin(), path.end())));
    if (!in) {
        throw FileError("не открыть файл: " + path);
    }
    return read_masters(in);
}

int workload(const Registry& registry, const std::string& master) {
    int count = 0;
    for (const Request& request : registry.all()) {
        if (request.state == "назначена" && request.master == master) {
            ++count;
        }
    }
    return count;
}

const Master* SpecialtyPolicy::choose(const Request& request, const std::vector<Master>& masters,
                                      const Registry& registry) const {
    const Master* best = nullptr;
    int best_group = 0;
    int best_load = 0;
    for (const Master& master : masters) {
        if (master.specialty != request.kind && master.specialty != "универсал") {
            continue;
        }
        const int load = workload(registry, master.name);
        // Сначала свободные специалисты, затем свободные универсалы, затем занятые.
        int group = 2;
        if (load < 3) {
            group = master.specialty == request.kind ? 0 : 1;
        }
        if (best == nullptr ||
            std::tie(group, load, master.name) < std::tie(best_group, best_load, best->name)) {
            best = &master;
            best_group = group;
            best_load = load;
        }
    }
    return best;
}

const Master* LeastLoadedPolicy::choose(const Request&, const std::vector<Master>& masters,
                                        const Registry& registry) const {
    const Master* best = nullptr;
    int best_load = 0;
    for (const Master& master : masters) {
        const int load = workload(registry, master.name);
        if (best == nullptr || std::tie(load, master.name) < std::tie(best_load, best->name)) {
            best = &master;
            best_load = load;
        }
    }
    return best;
}

std::unique_ptr<AssignPolicy> make_policy(const std::string& name) {
    if (name == "dispatch") {
        return std::make_unique<DispatcherPolicy>();
    }
    if (name == "specialty") {
        return std::make_unique<SpecialtyPolicy>();
    }
    if (name == "least") {
        return std::make_unique<LeastLoadedPolicy>();
    }
    throw std::invalid_argument("неизвестное правило «" + name + "»");
}

const Master* DispatcherPolicy::choose(const Request& request, const std::vector<Master>& masters,
                                       const Registry& registry) const {
    const Master* best = nullptr;
    int best_group = 0;
    int best_load = 0;
    for (const auto& master : masters) {
        const int load = workload(registry, master.name);
        int group = 2;
        if (load < 3 && master.specialty == request.kind) {
            group = 0;
        } else if (load < 3 && master.specialty == "универсал") {
            group = 1;
        }
        if (best == nullptr ||
            std::tie(group, load, master.name) < std::tie(best_group, best_load, best->name)) {
            best = &master;
            best_group = group;
            best_load = load;
        }
    }
    return best;
}

}  // namespace dispatch
