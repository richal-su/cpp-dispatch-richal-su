/** @file
 * @brief Публичный интерфейс модуля request.
 */
#pragma once

#include <stdexcept>
#include <string>

namespace dispatch {

/** @brief Запись заявки. */
struct Request {
    int id = 0;            ///< Уникальный номер.
    std::string created;   ///< Дата и время регистрации.
    std::string house;     ///< Улица и дом.
    int entrance = 0;      ///< Номер подъезда.
    int flat = 0;          ///< Номер квартиры.
    std::string phone;     ///< Телефон жильца.
    std::string kind;      ///< Вид работ.
    std::string priority;  ///< Срочность.
    std::string state;     ///< Состояние заявки.
    std::string master;    ///< Назначенный мастер.
    std::string done;      ///< Дата и время выполнения.
    std::string text;      ///< Описание заявки.
};

/** @brief Ошибка проверки заявки. */
class ParseError : public std::runtime_error {
    using std::runtime_error::runtime_error;
};

// Строка файла без '\r'. Первое нарушение — ParseError с текстом из DSP-3.
/** @brief Разбирает и проверяет строку заявки.
 * @param line Строка CSV.
 * @return Проверенная заявка.
 * @throws ParseError При неверных полях.
 */
Request parse_request(const std::string& line);

}  // namespace dispatch
