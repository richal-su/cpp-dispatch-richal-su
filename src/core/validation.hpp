#pragma once

#include <array>
#include <string_view>

namespace dispatch::detail {

inline constexpr std::array<std::string_view, 6> kKinds = {
    "сантехника", "электрика", "лифт", "отопление", "уборка", "прочее",
};

inline constexpr std::array<std::string_view, 3> kPriorities = {
    "аварийная", "обычная", "плановая",
};

bool is_datetime(std::string_view value);

}  // namespace dispatch::detail
