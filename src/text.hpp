#pragma once

#include <cstddef>
#include <string>
#include <string_view>

namespace dispatch {

// Длина в символах UTF-8, не в байтах.
std::size_t utf8_length(std::string_view s);

// Дополнение пробелами: left — по правому краю, right — по левому.
std::string pad_left(std::string_view s, std::size_t width);
std::string pad_right(std::string_view s, std::size_t width);

// Нижний регистр для латиницы и русских букв. «Е» и «Ё» не смешиваются.
std::string utf8_lower(std::string_view s);

// Вхождение needle в haystack без учёта регистра.
bool utf8_contains_ci(std::string_view haystack, std::string_view needle);

}  // namespace dispatch
