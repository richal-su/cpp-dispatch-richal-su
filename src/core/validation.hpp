#pragma once

#include <string_view>

namespace dispatch::detail {

bool is_datetime(std::string_view value);

}  // namespace dispatch::detail
