#include "dispatch/registry.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <limits>
#include <locale>
#include <sstream>
#include <unordered_set>
#include <utility>

#include "csv.hpp"
#include "dispatch/store.hpp"
#include "validation.hpp"

#ifdef _WIN32
#include <windows.h>
#endif

namespace dispatch {
namespace {

void write_request(std::ostream& out, const Request& request, bool excel = false) {
    out << request.id << ';' << request.created << ';' << request.house << ';' << request.entrance << ';'
        << request.flat << ';' << request.phone << ';' << request.kind << ';' << request.priority << ';'
        << request.state << ';' << request.master << ';' << request.done << ';';
    if (excel && request.text.find_first_of(";\"") != std::string::npos) {
        out << '"';
        for (const char character : request.text) {
            if (character == '"') {
                out << '"';
            }
            out << character;
        }
        out << '"';
    } else {
        out << request.text;
    }
}

void require_state(const Request& request, bool allowed, const std::string& action) {
    if (!allowed) {
        throw TransitionError("заявка " + std::to_string(request.id) + ": нельзя " + action +
                              " заявку в состоянии «" + request.state + "»");
    }
}

}  // namespace

Registry::Registry(std::vector<Request> requests) : requests_(std::move(requests)) {
    std::unordered_set<int> ids;
    for (const Request& request : requests_) {
        if (!ids.insert(request.id).second) {
            throw std::invalid_argument("повтор номера заявки " + std::to_string(request.id));
        }
    }
}

Registry Registry::load(const std::string& path, std::ostream& errors) {
    return Registry(load_requests(path, errors));
}

void Registry::save(const std::string& path) const { save_impl(path, false); }
void Registry::save_excel(const std::string& path) const { save_impl(path, true); }
void Registry::save_impl(const std::string& path, bool excel) const {
    const std::filesystem::path target(std::u8string(path.begin(), path.end()));
    auto temporary = target;
    temporary += ".tmp";

    std::ofstream out(temporary, std::ios::binary | std::ios::trunc);
    if (!out) {
        throw FileError("не записать файл: " + path);
    }
    try {
        out.imbue(std::locale::classic());
        out.exceptions(std::ios::failbit | std::ios::badbit);
        out << "\xEF\xBB\xBF" << detail::kRequestHeader << "\r\n";
        for (const Request& request : requests_) {
            write_request(out, request, excel);
            out << "\r\n";
        }
        out.close();
    } catch (const std::ios_base::failure&) {
        // Освобождаем файл перед удалением временной копии, в том числе в Windows.
        out.exceptions(std::ios::goodbit);
        out.close();
        std::error_code ignored;
        std::filesystem::remove(temporary, ignored);
        throw FileError("не записать файл: " + path);
    }

    std::error_code error;
    std::filesystem::rename(temporary, target, error);
#ifdef _WIN32
    // В Windows rename не заменяет существующий файл. MoveFileExW делает замену
    // в той же папке без предварительного удаления исходного файла.
    if (error && MoveFileExW(temporary.c_str(), target.c_str(), MOVEFILE_REPLACE_EXISTING)) {
        error.clear();
    }
#endif
    if (error) {
        std::error_code ignored;
        std::filesystem::remove(temporary, ignored);
        throw FileError("не заменить файл: " + path);
    }
}

const std::vector<Request>& Registry::all() const { return requests_; }

const Request* Registry::find(int id) const { return find_request(requests_, id); }

std::size_t Registry::size() const { return requests_.size(); }

Request& Registry::get(int id) {
    for (Request& request : requests_) {
        if (request.id == id) {
            return request;
        }
    }
    throw NotFound("заявка " + std::to_string(id) + " не найдена");
}

int Registry::add(Request draft, const std::string& now) {
    int max_id = 0;
    for (const Request& request : requests_) {
        max_id = std::max(max_id, request.id);
    }
    if (max_id == std::numeric_limits<int>::max()) {
        throw ParseError("номер: нет свободного номера");
    }
    draft.id = max_id + 1;
    draft.created = now;
    draft.state = "новая";
    draft.master.clear();
    draft.done.clear();

    if (draft.house.find_first_of(";\r\n") != std::string::npos) {
        throw ParseError("дом: недопустимый символ");
    }
    if (!detail::is_datetime(now)) {
        throw ParseError("создана: не дата «" + now + "»");
    }
    for (const std::string* field : {&draft.phone, &draft.kind, &draft.priority}) {
        if (field->find(';') != std::string::npos) {
            throw ParseError("поле заявки содержит разделитель «;»");
        }
    }
    std::ostringstream line;
    line.imbue(std::locale::classic());
    write_request(line, draft, true);
    Request checked = parse_request(line.str());
    if (draft.text.find_first_of("\r\n") != std::string::npos) {
        throw ParseError("описание: перевод строки");
    }
    if (draft.text.find_first_not_of(" \t\f\v") == std::string::npos) {
        throw ParseError("описание: пусто");
    }
    requests_.push_back(std::move(checked));
    return draft.id;
}

void Registry::assign(int id, const std::string& master) {
    Request& request = get(id);
    if (master.find_first_not_of(" \t\r\n\f\v") == std::string::npos) {
        throw std::invalid_argument("мастер: пусто");
    }
    require_state(request, request.state == "новая" || request.state == "назначена", "назначить");
    // Аргумент может ссылаться на поле заявки. Копии создаём до изменения полей.
    std::string next_master = master;
    std::string next_state = "назначена";
    request.master.swap(next_master);
    request.state.swap(next_state);
}

void Registry::complete(int id, const std::string& when) {
    Request& request = get(id);
    require_state(request, request.state == "назначена", "отметить выполненной");
    if (!detail::is_datetime(when)) {
        throw std::invalid_argument("выполнена: не дата «" + when + "»");
    }
    if (when < request.created) {
        throw std::invalid_argument("выполнена раньше создания");
    }
    std::string next_done = when;
    std::string next_state = "выполнена";
    request.done.swap(next_done);
    request.state.swap(next_state);
}

void Registry::close(int id) {
    Request& request = get(id);
    require_state(request, request.state == "выполнена", "закрыть");
    request.state = "закрыта";
}

void Registry::cancel(int id) {
    Request& request = get(id);
    require_state(request, request.state == "новая" || request.state == "назначена", "отменить");
    request.state = "отменена";
}

}  // namespace dispatch
