#pragma once

#include <cstddef>
#include <string>
#include <string_view>

namespace dispatch {

std::size_t utf8_length(std::string_view s);
std::string utf8_lower(std::string_view s);
std::string pad_right(std::string_view s, std::size_t width);
std::string pad_left(std::string_view s, std::size_t width);

}  // namespace dispatch
