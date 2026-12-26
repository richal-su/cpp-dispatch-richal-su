/** @file
 * @brief Публичный интерфейс модуля store.
 */
#pragma once

#include "dispatch/request.hpp"

#include <cstddef>
#include <iosfwd>
#include <stdexcept>
#include <string>
#include <vector>

namespace dispatch {

/** @brief Ошибка файла заявок. */
class FileError : public std::runtime_error {
  using std::runtime_error::runtime_error;
};

/** @brief Итоги чтения файла. */
struct ReadStats {
  std::size_t rows = 0; ///< Непустые строки заявок.
  std::size_t errors = 0; ///< Строки с ошибками.
};

// Заявки из потока: заголовок (с BOM или без), строки с '\r' или без.
// Ошибки строк пишутся в errors («строка N: …»). Неверный заголовок — FileError.
// stats — итог без заголовка и пустых строк, заполняется после успешного чтения.
/** @brief Читает заявки из потока, пропуская ошибочные строки.
 * @param in Входной поток.
 * @param errors Поток ошибок строк.
 * @param stats Необязательная статистика чтения.
 * @return Корректные заявки.
 * @throws FileError При неверном заголовке.
 */
std::vector<Request> read_requests(std::istream& in, std::ostream& errors,
                                  ReadStats* stats = nullptr);

// Открывает файл и вызывает read_requests. Нет файла — FileError «не открыть файл».
/** @brief Открывает CSV и читает заявки.
 * @param errors Поток ошибок строк.
 * @param stats Необязательная статистика чтения.
 * @param path Путь к файлу.
 * @return Корректные заявки.
 * @throws FileError При ошибке открытия или заголовка.
 */
std::vector<Request> load_requests(const std::string& path, std::ostream& errors,
                                  ReadStats* stats = nullptr);

/** @brief Находит заявку по номеру.
 * @param all Список заявок.
 * @param id Номер заявки.
 * @return Указатель на заявку или nullptr.
 */
const Request* find_request(const std::vector<Request>& all, int id);

}  // namespace dispatch
