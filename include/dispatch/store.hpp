#pragma once

#include "dispatch/request.hpp"

#include <cstddef>
#include <iosfwd>
#include <stdexcept>
#include <string>
#include <vector>

namespace dispatch {

class FileError : public std::runtime_error {
  using std::runtime_error::runtime_error;
};

struct ReadStats {
  std::size_t rows = 0;
  std::size_t errors = 0;
};

// Заявки из потока: заголовок (с BOM или без), строки с '\r' или без.
// Ошибки строк пишутся в errors («строка N: …»). Неверный заголовок — FileError.
// stats — итог без заголовка и пустых строк, заполняется после успешного чтения.
std::vector<Request> read_requests(std::istream& in, std::ostream& errors,
                                  ReadStats* stats = nullptr);

// Открывает файл и вызывает read_requests. Нет файла — FileError «не открыть файл».
std::vector<Request> load_requests(const std::string& path, std::ostream& errors,
                                  ReadStats* stats = nullptr);

const Request* find_request(const std::vector<Request>& all, int id);

}  // namespace dispatch
