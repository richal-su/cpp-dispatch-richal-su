#include "dispatch/sla.hpp"

#include <chrono>
#include <iomanip>
#include <locale>
#include <sstream>
#include <stdexcept>
#include <string_view>

#include "dispatch/calendar.hpp"
#include "validation.hpp"

namespace dispatch {
namespace {

std::chrono::sys_time<std::chrono::minutes> parse_time(const std::string& value) {
    std::chrono::sys_time<std::chrono::minutes> result;
    if (!detail::parse_datetime(value, result)) {
        throw std::invalid_argument("не дата «" + value + "»");
    }
    return result;
}

std::chrono::sys_time<std::chrono::minutes> deadline_at(std::chrono::sys_time<std::chrono::minutes> created,
                                                        std::string_view priority) {
    if (priority == "аварийная") {
        return created + std::chrono::hours{1};
    }
    if (priority == "обычная") {
        return created + std::chrono::hours{24};
    }
    if (priority != "плановая") {
        throw std::invalid_argument("неизвестная срочность «" + std::string(priority) + "»");
    }

    auto day = std::chrono::floor<std::chrono::days>(created);
    const auto time_of_day = created - day;
    int remaining = 5;
    while (remaining > 0) {
        day += std::chrono::days{1};
        const std::chrono::weekday weekday{day};
        if (weekday != std::chrono::Saturday && weekday != std::chrono::Sunday) {
            --remaining;
        }
    }
    return day + time_of_day;
}

}  // namespace

std::string deadline(const std::string& created, const std::string& priority) {
    if (priority == "плановая") {
        return deadline(created, priority, WorkCalendar::russia_2026());
    }
    const auto due = deadline_at(parse_time(created), priority);
    const auto day = std::chrono::floor<std::chrono::days>(due);
    const std::chrono::year_month_day date{day};
    const std::chrono::hh_mm_ss time{due - day};
    std::ostringstream out;
    out.imbue(std::locale::classic());
    out << std::setfill('0') << std::setw(4) << static_cast<int>(date.year()) << '-' << std::setw(2)
        << static_cast<unsigned>(date.month()) << '-' << std::setw(2) << static_cast<unsigned>(date.day())
        << ' ' << std::setw(2) << time.hours().count() << ':' << std::setw(2) << time.minutes().count();
    return out.str();
}

long long minutes_between(const std::string& from, const std::string& to) {
    return (parse_time(to) - parse_time(from)).count();
}

bool overdue(const Request& request) {
    if (request.done.empty()) {
        return false;
    }
    return minutes_between(deadline(request.created, request.priority), request.done) > 0;
}

}  // namespace dispatch
