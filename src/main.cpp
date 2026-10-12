#include "version.hpp"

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
      << "  show <файл.csv> <номер>   показать заявку по номеру\n";
}

void print_count_usage(std::ostream& out) {
  out << "Использование: dispatch count <файл.csv>\n";
}

void print_show_usage(std::ostream& out) {
  out << "Использование: dispatch show <файл.csv> <номер>\n";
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

std::size_t utf8_chars(std::string_view s) {
  std::size_t n = 0;
  for (unsigned char ch : s) {
    if ((ch & 0xC0) != 0x80) {
      ++n;
    }
  }
  return n;
}

void print_labeled(std::ostream& out, std::string_view label, std::string_view value) {
  out << label;
  const std::size_t width = utf8_chars(label);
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

int main(int argc, char* argv[]) {
#ifdef _WIN32
  // Иначе MinGW переводит \n в \r\n, и проверки курса (diff по LF) падают.
  _setmode(_fileno(stdout), _O_BINARY);
  _setmode(_fileno(stderr), _O_BINARY);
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

  std::cerr << "неизвестный параметр: " << arg << '\n'
            << "введите dispatch --help для справки\n";
  return 2;
}
