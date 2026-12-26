#include "dispatch/text.hpp"

#include <cstdint>

namespace dispatch {
namespace {

bool next_codepoint(std::string_view s, std::size_t& i, char32_t& cp) {
    if (i >= s.size()) {
        return false;
    }
    const auto b0 = static_cast<unsigned char>(s[i]);
    if (b0 < 0x80) {
        cp = b0;
        ++i;
        return true;
    }
    if ((b0 & 0xE0) == 0xC0 && i + 1 < s.size()) {
        const auto b1 = static_cast<unsigned char>(s[i + 1]);
        cp = (static_cast<char32_t>(b0 & 0x1F) << 6) | (b1 & 0x3F);
        i += 2;
        return true;
    }
    if ((b0 & 0xF0) == 0xE0 && i + 2 < s.size()) {
        const auto b1 = static_cast<unsigned char>(s[i + 1]);
        const auto b2 = static_cast<unsigned char>(s[i + 2]);
        cp = (static_cast<char32_t>(b0 & 0x0F) << 12) | (static_cast<char32_t>(b1 & 0x3F) << 6) | (b2 & 0x3F);
        i += 3;
        return true;
    }
    if ((b0 & 0xF8) == 0xF0 && i + 3 < s.size()) {
        const auto b1 = static_cast<unsigned char>(s[i + 1]);
        const auto b2 = static_cast<unsigned char>(s[i + 2]);
        const auto b3 = static_cast<unsigned char>(s[i + 3]);
        cp = (static_cast<char32_t>(b0 & 0x07) << 18) | (static_cast<char32_t>(b1 & 0x3F) << 12) |
             (static_cast<char32_t>(b2 & 0x3F) << 6) | (b3 & 0x3F);
        i += 4;
        return true;
    }
    cp = b0;
    ++i;
    return true;
}

void append_utf8(std::string& out, char32_t cp) {
    if (cp < 0x80) {
        out.push_back(static_cast<char>(cp));
    } else if (cp < 0x800) {
        out.push_back(static_cast<char>(0xC0 | (cp >> 6)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    } else if (cp < 0x10000) {
        out.push_back(static_cast<char>(0xE0 | (cp >> 12)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    } else {
        out.push_back(static_cast<char>(0xF0 | (cp >> 18)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    }
}

char32_t to_lower(char32_t cp) {
    if (cp >= U'A' && cp <= U'Z') {
        return cp + 32;
    }
    // А–Я → а–я. Ё отдельно: это не «Е».
    if (cp >= U'\u0410' && cp <= U'\u042F') {
        return cp + 0x20;
    }
    if (cp == U'\u0401') {
        return U'\u0451';
    }
    return cp;
}

}  // namespace

std::size_t utf8_length(std::string_view s) {
    std::size_t n = 0;
    std::size_t i = 0;
    char32_t cp = 0;
    while (next_codepoint(s, i, cp)) {
        ++n;
    }
    return n;
}

std::string pad_left(std::string_view s, std::size_t width) {
    std::string out;
    const std::size_t n = utf8_length(s);
    if (n < width) {
        out.append(width - n, ' ');
    }
    out.append(s);
    return out;
}

std::string pad_right(std::string_view s, std::size_t width) {
    std::string out(s);
    const std::size_t n = utf8_length(s);
    if (n < width) {
        out.append(width - n, ' ');
    }
    return out;
}

std::string utf8_lower(std::string_view s) {
    std::string out;
    out.reserve(s.size());
    std::size_t i = 0;
    char32_t cp = 0;
    while (next_codepoint(s, i, cp)) {
        append_utf8(out, to_lower(cp));
    }
    return out;
}

}  // namespace dispatch
