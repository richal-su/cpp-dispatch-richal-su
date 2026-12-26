/** @file
 * @brief Публичный интерфейс модуля sla.
 */
#pragma once

#include <string>

#include "dispatch/request.hpp"

namespace dispatch {

// Даты имеют формат ГГГГ-ММ-ДД ЧЧ:ММ. Некорректный ввод — invalid_argument.
// Плановая заявка — через пять рабочих дней по федеральному календарю 2026 года.
/** @brief Рассчитывает срок выполнения.
 * @param created Дата и время регистрации.
 * @param priority Срочность.
 * @return Дата и время срока.
 * @throws std::invalid_argument При неверной дате или срочности.
 */
std::string deadline(const std::string& created, const std::string& priority);

// to − from, в минутах, включая отрицательный результат.
/** @brief Вычисляет разницу дат в минутах.
 * @param from Начальная дата и время.
 * @param to Конечная дата и время.
 * @return Разница to минус from.
 * @throws std::invalid_argument При неверной дате.
 */
long long minutes_between(const std::string& from, const std::string& to);

// Выполнена позже срока. При пустом done возвращает false.
/** @brief Проверяет выполнение позже срока.
 * @param request Заявка.
 * @return true если выполнена с просрочкой.
 * @throws std::invalid_argument При неверной дате или срочности.
 */
bool overdue(const Request& request);

}  // namespace dispatch
