#pragma once

#include <stdexcept>
#include <string>

namespace dispatch {

struct Request {
  int id = 0;
  std::string created, house;
  int entrance = 0, flat = 0;
  std::string phone, kind, priority, state, master, done, text;
};

class ParseError : public std::runtime_error {
  using std::runtime_error::runtime_error;
};

// Строка файла без '\r'. Первое нарушение — ParseError с текстом из DSP-3.
Request parse_request(const std::string& line);

}  // namespace dispatch
