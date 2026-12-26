#include "dispatch/calendar.hpp"

#include <chrono>
#include <iomanip>
#include <sstream>
#include <stdexcept>

#include "dispatch/queue.hpp"
#include "dispatch/sla.hpp"
#include "validation.hpp"
namespace dispatch {
WorkCalendar WorkCalendar::russia_2026() {
    return {
        {"2026-01-01", "2026-01-02", "2026-01-05", "2026-01-06", "2026-01-07", "2026-01-08", "2026-01-09",
         "2026-02-23", "2026-03-09", "2026-05-01", "2026-05-11", "2026-06-12", "2026-11-04", "2026-12-31"},
        {}};
}
bool WorkCalendar::is_working(const std::string& date) const {
    std::chrono::sys_time<std::chrono::minutes> time;
    if (!detail::parse_datetime(date + " 00:00", time)) {
        throw std::invalid_argument("не дата «" + date + "»");
    }
    if (working_days.contains(date)) {
        return true;
    }
    if (holidays.contains(date)) {
        return false;
    }
    const auto month_day = date.substr(5);
    if ((month_day >= "01-01" && month_day <= "01-08") || month_day == "02-23" || month_day == "03-08" ||
        month_day == "05-01" || month_day == "05-09" || month_day == "06-12" || month_day == "11-04") {
        return false;
    }
    const std::chrono::weekday day{std::chrono::floor<std::chrono::days>(time)};
    return day != std::chrono::Saturday && day != std::chrono::Sunday;
}
std::string deadline(const std::string& created, const std::string& priority, const WorkCalendar& calendar) {
    if (priority != "плановая") {
        return deadline(created, priority);
    }
    std::chrono::sys_time<std::chrono::minutes> time;
    if (!detail::parse_datetime(created, time)) {
        throw std::invalid_argument("не дата «" + created + "»");
    }
    auto day = std::chrono::floor<std::chrono::days>(time);
    std::string date;
    int remaining = 5;
    while (remaining > 0) {
        day += std::chrono::days{1};
        const std::chrono::year_month_day value{day};
        std::ostringstream out;
        out << std::setfill('0') << std::setw(4) << static_cast<int>(value.year()) << '-' << std::setw(2)
            << static_cast<unsigned>(value.month()) << '-' << std::setw(2)
            << static_cast<unsigned>(value.day());
        date = out.str();
        if (calendar.is_working(date)) {
            --remaining;
        }
    }
    return date + created.substr(10);
}
bool overdue_at(const Request& request, const std::string& now, const WorkCalendar& calendar) {
    if (request.state == "отменена") {
        return false;
    }
    const auto due = deadline(request.created, request.priority, calendar);
    if (!request.done.empty()) {
        return minutes_between(due, request.done) > 0;
    }
    return is_open(request) && minutes_between(due, now) > 0;
}
bool due_soon(const Request& request, const std::string& now, const WorkCalendar& calendar) {
    if (!is_open(request)) {
        return false;
    }
    const auto remaining = minutes_between(now, deadline(request.created, request.priority, calendar));
    return remaining >= 0 && remaining < 15;
}
}  // namespace dispatch
