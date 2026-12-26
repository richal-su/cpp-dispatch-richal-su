#pragma once

#include <array>
#include <chrono>
#include <string_view>

namespace dispatch::detail {

inline constexpr std::array<std::string_view, 6> kKinds = {
    "сантехника", "электрика", "лифт", "отопление", "уборка", "прочее",
};

inline constexpr std::array<std::string_view, 3> kPriorities = {
    "аварийная",
    "обычная",
    "плановая",
};

bool is_datetime(std::string_view value);
bool parse_datetime(std::string_view value, std::chrono::sys_time<std::chrono::minutes>& result);

}  // namespace dispatch::detail
