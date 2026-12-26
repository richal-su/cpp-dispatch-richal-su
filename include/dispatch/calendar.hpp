/** @file
 * @brief Производственный календарь и сроки открытых заявок.
 */
#pragma once
#include <set>
#include <string>

#include "dispatch/request.hpp"
namespace dispatch {
/** @brief Пятидневная неделя с праздниками и переносами. */
struct WorkCalendar {
    std::set<std::string> holidays;      ///< Дополнительные нерабочие даты.
    std::set<std::string> working_days;  ///< Явно назначенные рабочие даты.
    /** @brief Возвращает федеральный календарь на 2026 год.
     * @return Праздники и перенесённые выходные.
     */
    static WorkCalendar russia_2026();
    /** @brief Проверяет рабочий день.
     * @param date Дата ГГГГ-ММ-ДД.
     * @return true для рабочего дня.
     */
    bool is_working(const std::string& date) const;
};
/** @brief Рассчитывает срок с учётом производственного календаря.
 * @param created Время регистрации.
 * @param priority Срочность.
 * @param calendar Производственный календарь.
 * @return Время окончания срока.
 */
std::string deadline(const std::string& created, const std::string& priority, const WorkCalendar& calendar);
/** @brief Проверяет просрочку открытой или выполненной заявки.
 * @param request Заявка.
 * @param now Время проверки.
 * @param calendar Производственный календарь.
 * @return true при нарушении срока.
 */
bool overdue_at(const Request& request, const std::string& now, const WorkCalendar& calendar);
/** @brief Проверяет интервал строго менее 15 минут до срока открытой заявки.
 * @param request Заявка.
 * @param now Время проверки.
 * @param calendar Производственный календарь.
 * @return true от нуля до четырнадцати минут включительно.
 */
bool due_soon(const Request& request, const std::string& now, const WorkCalendar& calendar);
}  // namespace dispatch
