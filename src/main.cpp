#include "version.hpp"

#include <iostream>
#include <string_view>

namespace {

void print_help(std::ostream& out) {
  out << "Использование: dispatch <команда> [параметры]\n"
      << "  --version  показать версию программы\n"
      << "  --help     показать эту справку\n";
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

  std::cerr << "неизвестный параметр: " << arg << '\n'
            << "введите dispatch --help для справки\n";
  return 2;
}
