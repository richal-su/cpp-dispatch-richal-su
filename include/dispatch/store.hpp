#pragma once

#include "dispatch/request.hpp"

#include <iosfwd>
#include <stdexcept>
#include <string>
#include <vector>

namespace dispatch {

class FileError : public std::runtime_error {
  using std::runtime_error::runtime_error;
};

// Заявки из потока: заголовок (с BOM или без), строки с '\r' или без.
// Ошибки строк пишутся в errors («строка N: …»). Неверный заголовок — FileError.
std::vector<Request> read_requests(std::istream& in, std::ostream& errors);

// Открывает файл и вызывает read_requests. Нет файла — FileError «не открыть файл».
std::vector<Request> load_requests(const std::string& path, std::ostream& errors);

const Request* find_request(const std::vector<Request>& all, int id);

}  // namespace dispatch
