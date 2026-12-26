#include <algorithm>
#include <array>
#include <cctype>
#include <charconv>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <locale>
#include <sstream>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include "dispatch/masters.hpp"
#include "dispatch/queue.hpp"
#include "dispatch/registry.hpp"
#include "dispatch/sla.hpp"
#include "dispatch/store.hpp"
#include "dispatch/text.hpp"
#include "version.hpp"

#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#include <windows.h>
#endif

namespace {

constexpr std::array<std::string_view, 6> kKinds = {
    "сантехника", "электрика", "лифт", "отопление", "уборка", "прочее",
};

constexpr std::array<std::string_view, 5> kStates = {
    "новая", "назначена", "выполнена", "закрыта", "отменена",
};

constexpr std::array<std::size_t, 6> kReportWidths = {7, 11, 11, 9, 10, 7};

constexpr std::array<std::size_t, 4> kStatsWidths = {11, 12, 11, 9};

struct StatsTotals {
    std::size_t completed = 0;
    std::size_t late = 0;
    long long minutes = 0;
};

void print_help(std::ostream& out) {
    out << "Использование: dispatch <команда> [параметры]\n"
        << "  --version                 показать версию программы\n"
        << "  --help                    показать эту справку\n"
        << "  count <файл.csv>          сводка заявок по видам работ\n"
        << "  show <файл.csv> <номер>   показать заявку по номеру\n"
        << "  report <файл.csv>         таблица «вид работ × состояние»\n"
        << "  stats <файл.csv>          сроки выполнения и лучшие мастера\n"
        << "  find <файл.csv> <слова…>  поиск по адресу, телефону, описанию\n"
        << "  check <файл.csv>          проверка файла заявок\n"
        << "  queue <файл.csv>          очередь открытых заявок\n"
        << "  suggest <файл.csv> <мастера.csv> <номер> [правило]  подсказать мастера\n"
        << "  assign <файл.csv> <номер> <мастер>  назначить мастера\n"
        << "  done <файл.csv> <номер> <ГГГГ-ММ-ДД ЧЧ:ММ>  отметить выполнение\n"
        << "  close <файл.csv> <номер>  закрыть выполненную заявку\n"
        << "  cancel <файл.csv> <номер> отменить новую или назначенную заявку\n";
}

void print_count_usage(std::ostream& out) { out << "Использование: dispatch count <файл.csv>\n"; }

void print_show_usage(std::ostream& out) { out << "Использование: dispatch show <файл.csv> <номер>\n"; }

void print_report_usage(std::ostream& out) { out << "Использование: dispatch report <файл.csv>\n"; }

void print_find_usage(std::ostream& out) { out << "Использование: dispatch find <файл.csv> <слова…>\n"; }

bool is_blank(std::string_view s) {
    for (unsigned char ch : s) {
        if (!std::isspace(ch)) {
            return false;
        }
    }
    return true;
}

bool is_positive_int(std::string_view s, int& out) {
    if (s.empty()) {
        return false;
    }
    int value = 0;
    const auto [end, error] = std::from_chars(s.data(), s.data() + s.size(), value);
    if (error != std::errc{} || end != s.data() + s.size() || value <= 0) {
        return false;
    }
    out = value;
    return true;
}

bool contains_ci(std::string_view haystack, std::string_view needle) {
    return dispatch::utf8_lower(haystack).find(dispatch::utf8_lower(needle)) != std::string::npos;
}

bool load_file(const std::string& path, std::vector<dispatch::Request>& out) {
    try {
        out = dispatch::load_requests(path, std::cerr);
        return true;
    } catch (const dispatch::FileError& e) {
        std::cerr << e.what() << '\n';
        return false;
    }
}

void print_labeled(std::ostream& out, std::string_view label, std::string_view value) {
    out << label;
    const std::size_t width = dispatch::utf8_length(label);
    for (std::size_t i = width; i < 12; ++i) {
        out << ' ';
    }
    out << value << '\n';
}

void print_request(std::ostream& out, const dispatch::Request& r) {
    out << "Заявка №" << r.id << '\n';
    print_labeled(out, "Создана:", r.created);
    print_labeled(out, "Адрес:",
                  r.house + ", подъезд " + std::to_string(r.entrance) + ", кв. " + std::to_string(r.flat));
    print_labeled(out, "Телефон:", r.phone);
    print_labeled(out, "Вид работ:", r.kind);
    print_labeled(out, "Срочность:", r.priority);
    print_labeled(out, "Состояние:", r.state);
    print_labeled(out, "Мастер:", is_blank(r.master) ? "—" : r.master);
    print_labeled(out, "Выполнена:", is_blank(r.done) ? "—" : r.done);
    print_labeled(out, "Описание:", r.text);
}

int index_of(std::string_view value, const auto& list) {
    for (std::size_t i = 0; i < list.size(); ++i) {
        if (list[i] == value) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

void print_report_row(std::ostream& out, std::string_view name, const std::array<int, 5>& cells, int total) {
    out << dispatch::pad_right(name, 12);
    for (std::size_t i = 0; i < cells.size(); ++i) {
        out << dispatch::pad_left(std::to_string(cells[i]), kReportWidths[i]);
    }
    out << dispatch::pad_left(std::to_string(total), kReportWidths[5]) << '\n';
}

void print_stats_row(std::ostream& out, std::string_view name, const StatsTotals& totals) {
    std::string percentage = "—";
    std::string average = "—";
    if (totals.completed > 0) {
        std::ostringstream value;
        value.imbue(std::locale::classic());
        value << std::fixed << std::setprecision(1)
              << 100.0 * static_cast<double>(totals.completed - totals.late) /
                     static_cast<double>(totals.completed);
        percentage = value.str();
        const auto mean = totals.minutes / static_cast<long long>(totals.completed);
        const auto magnitude = mean < 0 ? -mean : mean;
        const auto minutes = std::to_string(magnitude % 60);
        average = (mean < 0 ? "-" : "") + std::to_string(magnitude / 60) + ":" +
                  std::string(2 - minutes.size(), '0') + minutes;
    }
    out << dispatch::pad_right(name, 12)
        << dispatch::pad_left(std::to_string(totals.completed), kStatsWidths[0])
        << dispatch::pad_left(std::to_string(totals.late), kStatsWidths[1])
        << dispatch::pad_left(percentage, kStatsWidths[2]) << dispatch::pad_left(average, kStatsWidths[3])
        << '\n';
}

int cmd_stats(int argc, char* argv[]) {
    if (argc != 3) {
        std::cerr << "Использование: dispatch stats <файл.csv>\n";
        return 2;
    }
    std::vector<dispatch::Request> requests;
    if (!load_file(argv[2], requests)) {
        return 1;
    }
    std::array<StatsTotals, 6> by_kind{};
    std::unordered_map<std::string, std::size_t> master_counts;
    for (const dispatch::Request& request : requests) {
        if (request.state != "выполнена" && request.state != "закрыта") {
            continue;
        }
        const int kind = index_of(request.kind, kKinds);
        auto& totals = by_kind[static_cast<std::size_t>(kind)];
        ++totals.completed;
        totals.late += dispatch::overdue(request);
        totals.minutes += dispatch::minutes_between(request.created, request.done);
        ++master_counts[request.master];
    }

    constexpr std::array<std::string_view, 4> headings = {"выполнено", "просрочено", "в срок, %", "среднее"};
    std::cout << dispatch::pad_right("Вид работ", 12);
    for (std::size_t i = 0; i < headings.size(); ++i) {
        std::cout << dispatch::pad_left(headings[i], kStatsWidths[i]);
    }
    std::cout << '\n';
    StatsTotals total;
    for (std::size_t i = 0; i < kKinds.size(); ++i) {
        print_stats_row(std::cout, kKinds[i], by_kind[i]);
        total.completed += by_kind[i].completed;
        total.late += by_kind[i].late;
        total.minutes += by_kind[i].minutes;
    }
    print_stats_row(std::cout, "всего", total);

    std::vector<std::pair<std::string, std::size_t>> ranking(master_counts.begin(), master_counts.end());
    std::sort(ranking.begin(), ranking.end(), [](const auto& a, const auto& b) {
        if (a.second != b.second) {
            return a.second > b.second;
        }
        return a.first < b.first;
    });
    if (!ranking.empty()) {
        std::cout << "\nЛучшие мастера:\n";
        for (std::size_t i = 0; i < std::min(std::size_t{3}, ranking.size()); ++i) {
            std::cout << "  " << i + 1 << ". " << ranking[i].first << " — " << ranking[i].second << '\n';
        }
    }
    return 0;
}

int cmd_queue(int argc, char* argv[]) {
    if (argc != 3) {
        std::cerr << "Использование: dispatch queue <файл.csv>\n";
        return 2;
    }
    try {
        const auto registry = dispatch::Registry::load(argv[2], std::cerr);
        const auto queue = dispatch::open_queue(registry);
        for (const dispatch::Request& request : queue) {
            std::cout << "№" << request.id << " | " << request.priority << " | " << request.created << " | "
                      << request.kind << " | " << request.state << " | " << request.house << ", кв. "
                      << request.flat << '\n';
        }
        std::cout << "в очереди: " << queue.size() << '\n';
        return 0;
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}

int cmd_suggest(int argc, char* argv[]) {
    int id = 0;
    if ((argc != 5 && argc != 6) || !is_positive_int(argv[4], id)) {
        std::cerr << "Использование: dispatch suggest <файл.csv> <мастера.csv> <номер> [правило]\n";
        return 2;
    }
    try {
        const auto registry = dispatch::Registry::load(argv[2], std::cerr);
        const auto masters = dispatch::load_masters(argv[3]);
        const auto policy = dispatch::make_policy(argc == 6 ? argv[5] : "specialty");
        const std::string label = "заявка " + std::to_string(id);
        const dispatch::Request* request = registry.find(id);
        if (request == nullptr) {
            throw dispatch::NotFound(label + " не найдена");
        }
        if (request->state != "новая" && request->state != "назначена") {
            throw dispatch::TransitionError(label + ": нельзя назначить заявку в состоянии «" +
                                            request->state + "»");
        }
        const dispatch::Master* master = policy->choose(*request, masters, registry);
        if (master == nullptr) {
            throw std::runtime_error(label + ": некого назначить");
        }
        std::cout << label << " (" << request->kind << "): " << master->name << ", в работе "
                  << dispatch::workload(registry, master->name) << '\n';
        return 0;
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}

int cmd_update(int argc, char* argv[]) {
    const std::string_view command = argv[1];
    int required_args = 4;
    if (command == "assign" || command == "done") {
        required_args = 5;
    }
    int id = 0;
    if (argc < required_args || (command != "done" && argc != required_args) ||
        !is_positive_int(argv[3], id)) {
        std::cerr << "Использование: dispatch " << command << " <файл.csv> <номер>";
        if (command == "assign") {
            std::cerr << " <мастер>";
        } else if (command == "done") {
            std::cerr << " <ГГГГ-ММ-ДД ЧЧ:ММ>";
        }
        std::cerr << '\n';
        return 2;
    }

    try {
        const std::string managed_path = std::string(argv[2]) + ".users.json";
        if (std::filesystem::exists(
                std::filesystem::path(std::u8string(managed_path.begin(), managed_path.end())))) {
            std::cerr
                << "Для этого реестра настроены права доступа. Изменяйте заявки через окно после входа.\n";
            return 1;
        }
        std::ostringstream errors;
        auto registry = dispatch::Registry::load(argv[2], errors);
        if (!errors.str().empty()) {
            std::cerr << errors.str() << "в файле есть ошибки — сначала исправьте их (dispatch check)\n";
            return 1;
        }

        std::string result;
        if (command == "assign") {
            registry.assign(id, argv[4]);
            result = "назначена, мастер " + registry.find(id)->master;
        } else if (command == "done") {
            std::string when = argv[4];
            for (int i = 5; i < argc; ++i) {
                when += ' ';
                when += argv[i];
            }
            registry.complete(id, when);
            result = "выполнена " + registry.find(id)->done;
        } else if (command == "close") {
            registry.close(id);
            result = "закрыта";
        } else {
            registry.cancel(id);
            result = "отменена";
        }
        registry.save(argv[2]);
        std::cout << "заявка " << id << ": " << result << '\n';
        return 0;
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}

int cmd_check(int argc, char* argv[]) {
    if (argc != 3) {
        std::cerr << "Использование: dispatch check <файл.csv>\n";
        return 2;
    }
    try {
        dispatch::ReadStats stats;
        const auto requests = dispatch::load_requests(argv[2], std::cout, &stats);
        std::cout << "строк: " << stats.rows << ", заявок: " << requests.size()
                  << ", ошибок: " << stats.errors << '\n';
        return stats.errors == 0 ? 0 : 1;
    } catch (const dispatch::FileError& e) {
        std::cerr << e.what() << '\n';
        return 2;
    }
}

int cmd_count(int argc, char* argv[]) {
    if (argc < 3) {
        print_count_usage(std::cerr);
        return 2;
    }
    std::vector<dispatch::Request> requests;
    if (!load_file(argv[2], requests)) {
        return 1;
    }
    std::array<int, 6> counts{};
    for (const dispatch::Request& req : requests) {
        const int idx = index_of(req.kind, kKinds);
        if (idx >= 0) {
            ++counts[static_cast<std::size_t>(idx)];
        }
    }
    for (std::size_t i = 0; i < kKinds.size(); ++i) {
        std::cout << kKinds[i] << ": " << counts[i] << '\n';
    }
    std::cout << "всего: " << requests.size() << '\n';
    return 0;
}

int cmd_show(int argc, char* argv[]) {
    if (argc < 4) {
        print_show_usage(std::cerr);
        return 2;
    }
    int id = 0;
    if (!is_positive_int(argv[3], id)) {
        print_show_usage(std::cerr);
        return 2;
    }
    std::vector<dispatch::Request> requests;
    if (!load_file(argv[2], requests)) {
        return 1;
    }
    const dispatch::Request* found = dispatch::find_request(requests, id);
    if (found == nullptr) {
        std::cerr << "заявка " << id << " не найдена\n";
        return 1;
    }
    print_request(std::cout, *found);
    return 0;
}

int cmd_report(int argc, char* argv[]) {
    if (argc < 3) {
        print_report_usage(std::cerr);
        return 2;
    }
    std::vector<dispatch::Request> requests;
    if (!load_file(argv[2], requests)) {
        return 1;
    }
    std::array<std::array<int, 5>, 6> table{};
    std::array<int, 5> col_totals{};
    for (const dispatch::Request& req : requests) {
        const int kind = index_of(req.kind, kKinds);
        const int state = index_of(req.state, kStates);
        if (kind < 0 || state < 0) {
            continue;
        }
        ++table[static_cast<std::size_t>(kind)][static_cast<std::size_t>(state)];
        ++col_totals[static_cast<std::size_t>(state)];
    }
    std::cout << dispatch::pad_right("Вид работ", 12);
    for (std::size_t i = 0; i < kStates.size(); ++i) {
        std::cout << dispatch::pad_left(kStates[i], kReportWidths[i]);
    }
    std::cout << dispatch::pad_left("всего", kReportWidths[5]) << '\n';
    int grand = 0;
    for (std::size_t k = 0; k < kKinds.size(); ++k) {
        int row = 0;
        for (int cell : table[k]) {
            row += cell;
        }
        grand += row;
        print_report_row(std::cout, kKinds[k], table[k], row);
    }
    print_report_row(std::cout, "всего", col_totals, grand);
    return 0;
}

int cmd_find(int argc, char* argv[]) {
    if (argc < 4) {
        print_find_usage(std::cerr);
        return 2;
    }
    std::string needle = argv[3];
    for (int i = 4; i < argc; ++i) {
        needle.push_back(' ');
        needle += argv[i];
    }
    std::vector<dispatch::Request> requests;
    if (!load_file(argv[2], requests)) {
        return 1;
    }
    std::vector<const dispatch::Request*> found;
    for (const dispatch::Request& req : requests) {
        if (contains_ci(req.house, needle) || contains_ci(req.phone, needle) ||
            contains_ci(req.text, needle)) {
            found.push_back(&req);
        }
    }
    std::sort(found.begin(), found.end(),
              [](const dispatch::Request* a, const dispatch::Request* b) { return a->id < b->id; });
    for (const dispatch::Request* req : found) {
        std::cout << "№" << req->id << " | " << req->created << " | " << req->house << ", кв. " << req->flat
                  << " | " << req->kind << " | " << req->state << '\n';
    }
    std::cout << "найдено: " << found.size() << '\n';
    return 0;
}

}  // namespace

#ifdef _WIN32
std::vector<std::string> windows_utf8_args() {
    int wargc = 0;
    wchar_t** wargv = CommandLineToArgvW(GetCommandLineW(), &wargc);
    std::vector<std::string> args;
    if (wargv == nullptr) {
        return args;
    }
    args.reserve(static_cast<std::size_t>(wargc));
    for (int i = 0; i < wargc; ++i) {
        const int bytes = WideCharToMultiByte(CP_UTF8, 0, wargv[i], -1, nullptr, 0, nullptr, nullptr);
        std::string utf8(bytes > 0 ? static_cast<std::size_t>(bytes - 1) : 0, '\0');
        if (bytes > 1) {
            WideCharToMultiByte(CP_UTF8, 0, wargv[i], -1, utf8.data(), bytes, nullptr, nullptr);
        }
        args.push_back(std::move(utf8));
    }
    LocalFree(static_cast<void*>(wargv));
    return args;
}
#endif

int main(int argc, char* argv[]) {
#ifdef _WIN32
    _setmode(_fileno(stdout), _O_BINARY);
    _setmode(_fileno(stderr), _O_BINARY);
    std::vector<std::string> arg_storage = windows_utf8_args();
    std::vector<char*> arg_ptrs;
    if (!arg_storage.empty()) {
        arg_ptrs.reserve(arg_storage.size());
        for (std::string& arg : arg_storage) {
            arg_ptrs.push_back(arg.data());
        }
        argc = static_cast<int>(arg_ptrs.size());
        argv = arg_ptrs.data();
    }
#endif

    if (argc < 2) {
        print_help(std::cout);
        return 0;
    }

    const std::string_view arg = argv[1];
    if (arg == "--version") {
        std::cout << "dispatch " << dispatch::kVersion << '\n';
        return 0;
    }
    if (arg == "--help") {
        print_help(std::cout);
        return 0;
    }
    if (arg == "count") {
        return cmd_count(argc, argv);
    }
    if (arg == "show") {
        return cmd_show(argc, argv);
    }
    if (arg == "report") {
        return cmd_report(argc, argv);
    }
    if (arg == "stats") {
        return cmd_stats(argc, argv);
    }
    if (arg == "find") {
        return cmd_find(argc, argv);
    }
    if (arg == "check") {
        return cmd_check(argc, argv);
    }
    if (arg == "queue") {
        return cmd_queue(argc, argv);
    }
    if (arg == "suggest") {
        return cmd_suggest(argc, argv);
    }
    if (arg == "assign" || arg == "done" || arg == "close" || arg == "cancel") {
        return cmd_update(argc, argv);
    }

    std::cerr << "неизвестный параметр: " << arg << '\n' << "введите dispatch --help для справки\n";
    return 2;
}
