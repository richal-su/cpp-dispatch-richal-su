#pragma once

#include <string>
#include <string_view>

namespace dispatch::detail {

inline constexpr std::string_view kRequestHeader =
    "номер;создана;дом;подъезд;квартира;телефон;вид;срочность;состояние;мастер;выполнена;описание";

inline void strip_cr(std::string& s) {
    if (!s.empty() && s.back() == '\r') {
        s.pop_back();
    }
}

inline void strip_utf8_bom(std::string& s) {
    constexpr std::string_view bom = "\xEF\xBB\xBF";
    if (s.size() >= bom.size() && s.compare(0, bom.size(), bom) == 0) {
        s.erase(0, bom.size());
    }
}

}  // namespace dispatch::detail
