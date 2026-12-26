#include "dispatch/report.hpp"

#include <chrono>
#include <iomanip>
#include <sstream>

#include "dispatch/sla.hpp"
#include "validation.hpp"
namespace dispatch {
PeriodReport make_report(const Registry& registry, const std::string& from, const std::string& to,
                         const std::string& now, const WorkCalendar& calendar) {
    const auto span = minutes_between(from + " 00:00", to + " 00:00");
    if (span < 0 || span > 366LL * 24 * 60) {
        throw std::invalid_argument("период: от 1 до 367 дней");
    }
    static_cast<void>(minutes_between(now, now));
    PeriodReport report;
    report.from = from;
    report.to = to;
    for (const auto kind : detail::kKinds) {
        report.kinds[std::string(kind)] = {};
    }
    std::map<std::string, int> counts;
    for (const auto& request : registry.all()) {
        const auto day = request.created.substr(0, 10);
        if (day < from || day > to) {
            continue;
        }
        auto& kind = report.kinds[request.kind];
        ++kind.total;
        ++report.totals.total;
        if (overdue_at(request, now, calendar)) {
            ++kind.late;
            ++report.totals.late;
        } else if (!request.done.empty() && request.state != "отменена") {
            ++kind.on_time;
            ++report.totals.on_time;
        }
        if (request.state == "закрыта") {
            ++report.masters[request.master];
        }
        ++counts[day];
    }
    std::chrono::sys_time<std::chrono::minutes> first;
    detail::parse_datetime(from + " 00:00", first);
    for (long long offset = 0; offset <= span / (24LL * 60); ++offset) {
        const std::chrono::year_month_day date{std::chrono::floor<std::chrono::days>(first) +
                                               std::chrono::days{offset}};
        std::ostringstream text;
        text << std::setfill('0') << std::setw(4) << static_cast<int>(date.year()) << '-' << std::setw(2)
             << static_cast<unsigned>(date.month()) << '-' << std::setw(2)
             << static_cast<unsigned>(date.day());
        const auto day = text.str();
        report.days.emplace_back(day, counts[day]);
    }
    return report;
}
}  // namespace dispatch
