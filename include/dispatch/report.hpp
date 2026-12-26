/** @file
 * @brief Сводный отчёт за выбранный период.
 */
#pragma once
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "dispatch/calendar.hpp"
#include "dispatch/registry.hpp"
namespace dispatch {
/** @brief Число заявок, выполненных в срок и просроченных. */
struct ReportCounts {
    int total = 0;    ///< Зарегистрировано заявок.
    int on_time = 0;  ///< Выполнено в срок.
    int late = 0;  ///< Просрочено на момент отчёта либо при выполнении.
};
/** @brief Сводка по видам, закрытым заявкам мастеров и дням. */
struct PeriodReport {
    std::string from;                               ///< Первый день периода.
    std::string to;                                 ///< Последний день периода.
    std::map<std::string, ReportCounts> kinds;      ///< Показатели по видам работ.
    std::map<std::string, int> masters;             ///< Закрытые заявки по мастерам.
    std::vector<std::pair<std::string, int>> days;  ///< Количество заявок по дням.
    ReportCounts totals;                            ///< Общие итоги.
};
/** @brief Строит отчёт по дате регистрации, обе границы включены.
 * @param registry Реестр.
 * @param from Первый день ГГГГ-ММ-ДД.
 * @param to Последний день ГГГГ-ММ-ДД.
 * @param now Время формирования.
 * @param calendar Производственный календарь.
 * @return Сводный отчёт.
 */
PeriodReport make_report(const Registry& registry, const std::string& from, const std::string& to,
                         const std::string& now, const WorkCalendar& calendar);
}  // namespace dispatch
