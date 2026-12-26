#include "dispatch/stats.hpp"

#include <chrono>
#include <iomanip>
#include <map>
#include <sstream>

#include "validation.hpp"

namespace dispatch {
std::vector<std::pair<std::string, int>> per_day(const Registry& registry) {
    std::map<std::chrono::sys_days, int> counts;
    for (const auto& request : registry.all()) {
        std::chrono::sys_time<std::chrono::minutes> time;
        if (detail::parse_datetime(request.created, time)) {
            ++counts[std::chrono::floor<std::chrono::days>(time)];
        }
    }
    std::vector<std::pair<std::string, int>> result;
    if (counts.empty()) {
        return result;
    }
    for (auto day = counts.begin()->first; day <= counts.rbegin()->first; day += std::chrono::days{1}) {
        const std::chrono::year_month_day date{day};
        std::ostringstream text;
        text << std::setfill('0') << std::setw(4) << static_cast<int>(date.year()) << '-' << std::setw(2)
             << static_cast<unsigned>(date.month()) << '-' << std::setw(2)
             << static_cast<unsigned>(date.day());
        const auto found = counts.find(day);
        result.emplace_back(text.str(), found == counts.end() ? 0 : found->second);
    }
    return result;
}
}  // namespace dispatch
