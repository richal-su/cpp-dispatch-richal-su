#include "version.hpp"

#include <array>
#include <cctype>
#include <fstream>
#include <iostream>
#include <string>
#include <string_view>

namespace {

constexpr std::string_view kHeader =
    "номер;создана;дом;подъезд;квартира;телефон;вид;срочность;состояние;мастер;выполнена;описание";

constexpr std::array<std::string_view, 6> kKinds = {
    "сантехника", "электрика", "лифт", "отопление", "уборка", "прочее",
};

void print_help(std::ostream& out) {
  out << "Использование: dispatch <команда> [параметры]\n"
      << "  --version          показать версию программы\n"
      << "  --help             показать эту справку\n"
      << "  count <файл.csv>   сводка заявок по видам работ\n";
}

void print_count_usage(std::ostream& out) {
  out << "Использование: dispatch count <файл.csv>\n";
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

// Первые 11 полей режем по ';', всё после 11-го разделителя — описание (там ';' можно).
std::size_t field_count_and_kind(std::string_view line, std::string& kind_out) {
  kind_out.clear();
  std::size_t start = 0;
  std::size_t field = 0;
  while (field < 11) {
    const auto pos = line.find(';', start);
    if (pos == std::string_view::npos) {
      if (field == 6) {
        kind_out = std::string(line.substr(start));
      }
      return field + 1;
    }
    if (field == 6) {
      kind_out = std::string(line.substr(start, pos - start));
    }
    start = pos + 1;
    ++field;
  }
  // 12-е поле (описание) — остаток строки, даже с ';'.
  return 12;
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

  const std::string path = argv[2];
  std::ifstream in(path);
  if (!in) {
    std::cerr << "не открыть файл: " << path << '\n';
    return 1;
  }

  std::string line;
  if (!std::getline(in, line)) {
    std::cerr << "не файл заявок: первая строка — не заголовок\n";
    return 1;
  }
  strip_cr(line);
  strip_utf8_bom(line);
  if (line != kHeader) {
    std::cerr << "не файл заявок: первая строка — не заголовок\n";
    return 1;
  }

  std::array<int, 6> counts{};
  int total = 0;
  int line_no = 1;

  while (std::getline(in, line)) {
    ++line_no;
    strip_cr(line);
    if (is_blank(line)) {
      continue;
    }

    std::string kind;
    const std::size_t nfields = field_count_and_kind(line, kind);
    if (nfields < 12) {
      std::cerr << "строка " << line_no << ": полей " << nfields << ", нужно 12\n";
      continue;
    }

    const int idx = kind_index(kind);
    if (idx < 0) {
      std::cerr << "строка " << line_no << ": неизвестный вид работ «" << kind << "»\n";
      continue;
    }

    ++counts[static_cast<std::size_t>(idx)];
    ++total;
  }

  for (std::size_t i = 0; i < kKinds.size(); ++i) {
    std::cout << kKinds[i] << ": " << counts[i] << '\n';
  }
  std::cout << "всего: " << total << '\n';
  return 0;
}

}  // namespace

int main(int argc, char* argv[]) {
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

  std::cerr << "неизвестный параметр: " << arg << '\n'
            << "введите dispatch --help для справки\n";
  return 2;
}
