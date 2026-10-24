#include "text.hpp"
#include "version.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#include <windows.h>
#endif

namespace {

constexpr std::string_view kHeader =
    "номер;создана;дом;подъезд;квартира;телефон;вид;срочность;состояние;мастер;выполнена;описание";

constexpr std::array<std::string_view, 6> kKinds = {
    "сантехника", "электрика", "лифт", "отопление", "уборка", "прочее",
};

constexpr std::array<std::string_view, 3> kUrgencies = {
    "аварийная", "обычная", "плановая",
};

constexpr std::array<std::string_view, 5> kStates = {
    "новая", "назначена", "выполнена", "закрыта", "отменена",
};

struct Request {
  int id = 0;
  std::string created;
  std::string house;
  int entrance = 0;
  int flat = 0;
  std::string phone;
  std::string kind;
  std::string urgency;
  std::string state;
  std::string master;
  std::string done;
  std::string description;
};

class ParseError : public std::runtime_error {
  using std::runtime_error::runtime_error;
};

void print_help(std::ostream& out) {
  out << "Использование: dispatch <команда> [параметры]\n"
      << "  --version                 показать версию программы\n"
      << "  --help                    показать эту справку\n"
      << "  count <файл.csv>          сводка заявок по видам работ\n"
      << "  show <файл.csv> <номер>   показать заявку по номеру\n"
      << "  report <файл.csv>         таблица «вид работ × состояние»\n"
      << "  find <файл.csv> <слова…>  поиск по адресу, телефону, описанию\n";
}

void print_count_usage(std::ostream& out) {
  out << "Использование: dispatch count <файл.csv>\n";
}

void print_show_usage(std::ostream& out) {
  out << "Использование: dispatch show <файл.csv> <номер>\n";
}

void print_report_usage(std::ostream& out) {
  out << "Использование: dispatch report <файл.csv>\n";
}

void print_find_usage(std::ostream& out) {
  out << "Использование: dispatch find <файл.csv> <слова…>\n";
}

bool is_blank(std::string_view s) {
  for (unsigned char ch : s) {
    if (!std::isspace(ch)) {
      return false;
    }
  }
  return true;
}

void strip_cr(std::string& s) {
  if (!s.empty() && s.back() == '\r') {
    s.pop_back();
  }
}

void strip_utf8_bom(std::string& s) {
  constexpr std::string_view bom = "\xEF\xBB\xBF";
  if (s.size() >= bom.size() && s.compare(0, bom.size(), bom) == 0) {
    s.erase(0, bom.size());
  }
}

std::vector<std::string> split_fields(std::string_view line) {
  std::vector<std::string> fields;
  std::size_t start = 0;
  for (int i = 0; i < 11; ++i) {
    const auto pos = line.find(';', start);
    if (pos == std::string_view::npos) {
      fields.emplace_back(line.substr(start));
      return fields;
    }
    fields.emplace_back(line.substr(start, pos - start));
    start = pos + 1;
  }
  fields.emplace_back(line.substr(start));
  return fields;
}

bool is_positive_int(std::string_view s, int& out) {
  if (s.empty()) {
    return false;
  }
  int value = 0;
  for (unsigned char ch : s) {
    if (ch < '0' || ch > '9') {
      return false;
    }
    value = value * 10 + (ch - '0');
  }
  if (value <= 0) {
    return false;
  }
  out = value;
  return true;
}

bool parse_two_digits(std::string_view s, std::size_t pos, int& out) {
  if (pos + 1 >= s.size()) {
    return false;
  }
  const unsigned char a = static_cast<unsigned char>(s[pos]);
  const unsigned char b = static_cast<unsigned char>(s[pos + 1]);
  if (a < '0' || a > '9' || b < '0' || b > '9') {
    return false;
  }
  out = (a - '0') * 10 + (b - '0');
  return true;
}

bool is_datetime(std::string_view s) {
  // ГГГГ-ММ-ДД ЧЧ:ММ — длина 16
  if (s.size() != 16) {
    return false;
  }
  for (std::size_t i = 0; i < 4; ++i) {
    if (s[i] < '0' || s[i] > '9') {
      return false;
    }
  }
  if (s[4] != '-' || s[7] != '-' || s[10] != ' ' || s[13] != ':') {
    return false;
  }
  int month = 0;
  int day = 0;
  int hour = 0;
  int minute = 0;
  if (!parse_two_digits(s, 5, month) || !parse_two_digits(s, 8, day) ||
      !parse_two_digits(s, 11, hour) || !parse_two_digits(s, 14, minute)) {
    return false;
  }
  return month >= 1 && month <= 12 && day >= 1 && day <= 31 && hour <= 23 && minute <= 59;
}

bool is_phone(std::string_view s) {
  if (s.size() != 12) {
    return false;
  }
  if (s[0] != '+' || s[1] != '7') {
    return false;
  }
  for (std::size_t i = 2; i < s.size(); ++i) {
    if (s[i] < '0' || s[i] > '9') {
      return false;
    }
  }
  return true;
}

template <typename List>
bool in_list(std::string_view value, const List& list) {
  for (const auto& item : list) {
    if (item == value) {
      return true;
    }
  }
  return false;
}

Request parse_request(const std::string& line) {
  const auto fields = split_fields(line);
  if (fields.size() < 12) {
    throw ParseError("полей " + std::to_string(fields.size()) + ", нужно 12");
  }

  Request r;
  if (!is_positive_int(fields[0], r.id)) {
    throw ParseError("номер: не целое больше нуля «" + fields[0] + "»");
  }
  if (!is_datetime(fields[1])) {
    throw ParseError("создана: не дата «" + fields[1] + "»");
  }
  r.created = fields[1];

  if (is_blank(fields[2])) {
    throw ParseError("дом: пусто");
  }
  r.house = fields[2];

  if (!is_positive_int(fields[3], r.entrance)) {
    throw ParseError("подъезд: не целое больше нуля «" + fields[3] + "»");
  }
  if (!is_positive_int(fields[4], r.flat)) {
    throw ParseError("квартира: не целое больше нуля «" + fields[4] + "»");
  }

  if (!is_phone(fields[5])) {
    throw ParseError("телефон: не номер «" + fields[5] + "»");
  }
  r.phone = fields[5];

  if (!in_list(fields[6], kKinds)) {
    throw ParseError("неизвестный вид работ «" + fields[6] + "»");
  }
  r.kind = fields[6];

  if (!in_list(fields[7], kUrgencies)) {
    throw ParseError("неизвестная срочность «" + fields[7] + "»");
  }
  r.urgency = fields[7];

  if (!in_list(fields[8], kStates)) {
    throw ParseError("неизвестное состояние «" + fields[8] + "»");
  }
  r.state = fields[8];
  r.master = fields[9];
  r.done = fields[10];
  r.description = fields[11];

  if ((r.state == "назначена" || r.state == "выполнена" || r.state == "закрыта") &&
      is_blank(r.master)) {
    throw ParseError("нет мастера у заявки в состоянии «" + r.state + "»");
  }

  if (!is_blank(r.done) && !is_datetime(r.done)) {
    throw ParseError("выполнена: не дата «" + r.done + "»");
  }
  if ((r.state == "выполнена" || r.state == "закрыта") && is_blank(r.done)) {
    throw ParseError("нет даты выполнения у заявки в состоянии «" + r.state + "»");
  }

  return r;
}

// false — фатальная ошибка файла (код 1 у вызывающего).
bool load_requests(const std::string& path, std::vector<Request>& out) {
  out.clear();
  std::ifstream in(path);
  if (!in) {
    std::cerr << "не открыть файл: " << path << '\n';
    return false;
  }

  std::string line;
  if (!std::getline(in, line)) {
    std::cerr << "не файл заявок: первая строка — не заголовок\n";
    return false;
  }
  strip_cr(line);
  strip_utf8_bom(line);
  if (line != kHeader) {
    std::cerr << "не файл заявок: первая строка — не заголовок\n";
    return false;
  }

  std::unordered_map<int, int> first_line;
  int line_no = 1;
  while (std::getline(in, line)) {
    ++line_no;
    strip_cr(line);
    if (is_blank(line)) {
      continue;
    }
    try {
      Request req = parse_request(line);
      const auto it = first_line.find(req.id);
      if (it != first_line.end()) {
        std::cerr << "строка " << line_no << ": номер " << req.id << " уже был в строке "
                  << it->second << '\n';
        continue;
      }
      first_line.emplace(req.id, line_no);
      out.push_back(std::move(req));
    } catch (const ParseError& e) {
      std::cerr << "строка " << line_no << ": " << e.what() << '\n';
    }
  }
  return true;
}

const Request* find_request(const std::vector<Request>& all, int id) {
  for (const Request& req : all) {
    if (req.id == id) {
      return &req;
    }
  }
  return nullptr;
}

void print_labeled(std::ostream& out, std::string_view label, std::string_view value) {
  out << label;
  const std::size_t width = dispatch::utf8_length(label);
  for (std::size_t i = width; i < 12; ++i) {
    out << ' ';
  }
  out << value << '\n';
}

void print_request(std::ostream& out, const Request& r) {
  out << "Заявка №" << r.id << '\n';
  print_labeled(out, "Создана:", r.created);
  print_labeled(out, "Адрес:",
                r.house + ", подъезд " + std::to_string(r.entrance) + ", кв. " +
                    std::to_string(r.flat));
  print_labeled(out, "Телефон:", r.phone);
  print_labeled(out, "Вид работ:", r.kind);
  print_labeled(out, "Срочность:", r.urgency);
  print_labeled(out, "Состояние:", r.state);
  print_labeled(out, "Мастер:", is_blank(r.master) ? "—" : r.master);
  print_labeled(out, "Выполнена:", is_blank(r.done) ? "—" : r.done);
  print_labeled(out, "Описание:", r.description);
}

int kind_index(std::string_view kind);

int state_index(std::string_view state) {
  for (std::size_t i = 0; i < kStates.size(); ++i) {
    if (kStates[i] == state) {
      return static_cast<int>(i);
    }
  }
  return -1;
}

// Ширина столбца — длина заголовка плюс 2 символа.
constexpr std::array<std::size_t, 6> kReportWidths = {7, 11, 11, 9, 10, 7};

void print_report_row(std::ostream& out, std::string_view name, const std::array<int, 5>& cells,
                       int total) {
  out << dispatch::pad_right(name, 12);
  for (std::size_t i = 0; i < cells.size(); ++i) {
    out << dispatch::pad_left(std::to_string(cells[i]), kReportWidths[i]);
  }
  out << dispatch::pad_left(std::to_string(total), kReportWidths[5]) << '\n';
}

void print_report_header(std::ostream& out) {
  out << dispatch::pad_right("Вид работ", 12);
  for (std::size_t i = 0; i < kStates.size(); ++i) {
    out << dispatch::pad_left(kStates[i], kReportWidths[i]);
  }
  out << dispatch::pad_left("всего", kReportWidths[5]) << '\n';
}

int cmd_report(int argc, char* argv[]) {
  if (argc < 3) {
    print_report_usage(std::cerr);
    return 2;
  }

  std::vector<Request> requests;
  if (!load_requests(argv[2], requests)) {
    return 1;
  }

  std::array<std::array<int, 5>, 6> table{};
  std::array<int, 5> col_totals{};
  for (const Request& req : requests) {
    const int kind = kind_index(req.kind);
    const int state = state_index(req.state);
    if (kind < 0 || state < 0) {
      continue;
    }
    ++table[static_cast<std::size_t>(kind)][static_cast<std::size_t>(state)];
    ++col_totals[static_cast<std::size_t>(state)];
  }

  print_report_header(std::cout);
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

void print_find_line(std::ostream& out, const Request& req) {
  out << "№" << req.id << " | " << req.created << " | " << req.house << ", кв. " << req.flat
      << " | " << req.kind << " | " << req.state << '\n';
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

  std::vector<Request> requests;
  if (!load_requests(argv[2], requests)) {
    return 1;
  }

  std::vector<const Request*> found;
  for (const Request& req : requests) {
    if (dispatch::utf8_contains_ci(req.house, needle) ||
        dispatch::utf8_contains_ci(req.phone, needle) ||
        dispatch::utf8_contains_ci(req.description, needle)) {
      found.push_back(&req);
    }
  }
  std::sort(found.begin(), found.end(),
            [](const Request* a, const Request* b) { return a->id < b->id; });

  for (const Request* req : found) {
    print_find_line(std::cout, *req);
  }
  std::cout << "найдено: " << found.size() << '\n';
  return 0;
}

int kind_index(std::string_view kind) {
  for (std::size_t i = 0; i < kKinds.size(); ++i) {
    if (kKinds[i] == kind) {
      return static_cast<int>(i);
    }
  }
  return -1;
}

int cmd_count(int argc, char* argv[]) {
  if (argc < 3) {
    print_count_usage(std::cerr);
    return 2;
  }

  std::vector<Request> requests;
  if (!load_requests(argv[2], requests)) {
    return 1;
  }

  std::array<int, 6> counts{};
  for (const Request& req : requests) {
    const int idx = kind_index(req.kind);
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

  std::vector<Request> requests;
  if (!load_requests(argv[2], requests)) {
    return 1;
  }

  const Request* found = find_request(requests, id);
  if (found == nullptr) {
    std::cerr << "заявка " << id << " не найдена\n";
    return 1;
  }
  print_request(std::cout, *found);
  return 0;
}

}  // namespace

#ifdef _WIN32
// MinGW отдаёт argv в системной кодировке. Проверки и файлы — в UTF-8.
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
  LocalFree(wargv);
  return args;
}
#endif

int main(int argc, char* argv[]) {
#ifdef _WIN32
  // Иначе MinGW переводит \n в \r\n, и проверки курса (diff по LF) падают.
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
  if (arg == "find") {
    return cmd_find(argc, argv);
  }

  std::cerr << "неизвестный параметр: " << arg << '\n'
            << "введите dispatch --help для справки\n";
  return 2;
}
