#include "dispatch/store.hpp"

#include <cctype>
#include <fstream>
#include <iostream>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>

namespace dispatch {
namespace {

constexpr std::string_view kHeader =
    "номер;создана;дом;подъезд;квартира;телефон;вид;срочность;состояние;мастер;выполнена;описание";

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

}  // namespace

std::vector<Request> read_requests(std::istream& in, std::ostream& errors, ReadStats* stats) {
  std::string line;
  if (!std::getline(in, line)) {
    throw FileError("не файл заявок: первая строка — не заголовок");
  }
  strip_cr(line);
  strip_utf8_bom(line);
  if (line != kHeader) {
    throw FileError("не файл заявок: первая строка — не заголовок");
  }

  std::vector<Request> out;
  ReadStats counts;
  std::unordered_map<int, int> first_line;
  int line_no = 1;
  while (std::getline(in, line)) {
    ++line_no;
    strip_cr(line);
    if (is_blank(line)) {
      continue;
    }
    ++counts.rows;
    try {
      Request req = parse_request(line);
      const auto it = first_line.find(req.id);
      if (it != first_line.end()) {
        errors << "строка " << line_no << ": номер " << req.id << " уже был в строке " << it->second
               << '\n';
        continue;
      }
      first_line.emplace(req.id, line_no);
      out.push_back(std::move(req));
    } catch (const ParseError& e) {
      errors << "строка " << line_no << ": " << e.what() << '\n';
    }
  }
  counts.errors = counts.rows - out.size();
  if (stats != nullptr) {
    *stats = counts;
  }
  return out;
}

std::vector<Request> load_requests(const std::string& path, std::ostream& errors, ReadStats* stats) {
  std::ifstream in(path);
  if (!in) {
    throw FileError("не открыть файл: " + path);
  }
  return read_requests(in, errors, stats);
}

const Request* find_request(const std::vector<Request>& all, int id) {
  for (const Request& req : all) {
    if (req.id == id) {
      return &req;
    }
  }
  return nullptr;
}

}  // namespace dispatch
