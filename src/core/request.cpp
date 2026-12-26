#include "dispatch/request.hpp"

#include <array>
#include <cctype>
#include <string>
#include <string_view>
#include <vector>

#include "validation.hpp"

namespace dispatch {
namespace {

constexpr std::array<std::string_view, 5> kStates = {
    "новая", "назначена", "выполнена", "закрыта", "отменена",
};

bool is_blank(std::string_view s) {
    for (unsigned char ch : s) {
        if (!std::isspace(ch)) {
            return false;
        }
    }
    return true;
}

std::vector<std::string> split_fields(std::string_view line) {
    std::vector<std::string> fields;
    std::size_t start = 0;
    for (int i = 0; i < 11; ++i) {
        const auto pos = line.find(';', start);
        if (pos == std::string_view::npos) {
            fields.emplace_back(line.substr(start));
            return fields;
        }
        fields.emplace_back(line.substr(start, pos - start));
        start = pos + 1;
    }
    fields.emplace_back(line.substr(start));
    return fields;
}

bool is_positive_int(std::string_view s, int& out) {
    if (s.empty()) {
        return false;
    }
    int value = 0;
    for (unsigned char ch : s) {
        if (ch < '0' || ch > '9') {
            return false;
        }
        value = value * 10 + (ch - '0');
    }
    if (value <= 0) {
        return false;
    }
    out = value;
    return true;
}

bool parse_two_digits(std::string_view s, std::size_t pos, int& out) {
    if (pos + 1 >= s.size()) {
        return false;
    }
    const unsigned char a = static_cast<unsigned char>(s[pos]);
    const unsigned char b = static_cast<unsigned char>(s[pos + 1]);
    if (a < '0' || a > '9' || b < '0' || b > '9') {
        return false;
    }
    out = (a - '0') * 10 + (b - '0');
    return true;
}

}  // namespace

namespace detail {

bool parse_datetime(std::string_view s, std::chrono::sys_time<std::chrono::minutes>& result) {
    if (s.size() != 16) {
        return false;
    }
    int year = 0;
    for (std::size_t i = 0; i < 4; ++i) {
        if (s[i] < '0' || s[i] > '9') {
            return false;
        }
        year = year * 10 + (s[i] - '0');
    }
    if (s[4] != '-' || s[7] != '-' || s[10] != ' ' || s[13] != ':') {
        return false;
    }
    int month = 0;
    int day = 0;
    int hour = 0;
    int minute = 0;
    if (!parse_two_digits(s, 5, month) || !parse_two_digits(s, 8, day) || !parse_two_digits(s, 11, hour) ||
        !parse_two_digits(s, 14, minute)) {
        return false;
    }
    const std::chrono::year_month_day date{std::chrono::year{year},
                                           std::chrono::month{static_cast<unsigned>(month)},
                                           std::chrono::day{static_cast<unsigned>(day)}};
    if (!date.ok() || hour > 23 || minute > 59) {
        return false;
    }
    result = std::chrono::sys_days{date} + std::chrono::hours{hour} + std::chrono::minutes{minute};
    return true;
}

bool is_datetime(std::string_view s) {
    std::chrono::sys_time<std::chrono::minutes> result;
    return parse_datetime(s, result);
}

}  // namespace detail

namespace {

bool is_phone(std::string_view s) {
    if (s.size() != 12 || s[0] != '+' || s[1] != '7') {
        return false;
    }
    for (std::size_t i = 2; i < s.size(); ++i) {
        if (s[i] < '0' || s[i] > '9') {
            return false;
        }
    }
    return true;
}

template <typename List>
bool in_list(std::string_view value, const List& list) {
    for (const auto& item : list) {
        if (item == value) {
            return true;
        }
    }
    return false;
}

}  // namespace

Request parse_request(const std::string& line) {
    const auto fields = split_fields(line);
    if (fields.size() < 12) {
        throw ParseError("полей " + std::to_string(fields.size()) + ", нужно 12");
    }

    Request r;
    if (!is_positive_int(fields[0], r.id)) {
        throw ParseError("номер: не целое больше нуля «" + fields[0] + "»");
    }
    if (!detail::is_datetime(fields[1])) {
        throw ParseError("создана: не дата «" + fields[1] + "»");
    }
    r.created = fields[1];

    if (is_blank(fields[2])) {
        throw ParseError("дом: пусто");
    }
    r.house = fields[2];

    if (!is_positive_int(fields[3], r.entrance)) {
        throw ParseError("подъезд: не целое больше нуля «" + fields[3] + "»");
    }
    if (!is_positive_int(fields[4], r.flat)) {
        throw ParseError("квартира: не целое больше нуля «" + fields[4] + "»");
    }

    if (!is_phone(fields[5])) {
        throw ParseError("телефон: не номер «" + fields[5] + "»");
    }
    r.phone = fields[5];

    if (!in_list(fields[6], detail::kKinds)) {
        throw ParseError("неизвестный вид работ «" + fields[6] + "»");
    }
    r.kind = fields[6];

    if (!in_list(fields[7], detail::kPriorities)) {
        throw ParseError("неизвестная срочность «" + fields[7] + "»");
    }
    r.priority = fields[7];

    if (!in_list(fields[8], kStates)) {
        throw ParseError("неизвестное состояние «" + fields[8] + "»");
    }
    r.state = fields[8];
    r.master = fields[9];
    r.done = fields[10];
    r.text = fields[11];
    if (r.text.size() >= 2 && r.text.front() == '"' && r.text.back() == '"') {
        std::string decoded;
        bool quoted = true;
        for (std::size_t i = 1; i + 1 < r.text.size(); ++i) {
            if (r.text[i] == '"') {
                if (i + 2 >= r.text.size() || r.text[i + 1] != '"') {
                    quoted = false;
                    break;
                }
                ++i;
            }
            decoded += r.text[i];
        }
        if (quoted) {
            r.text = std::move(decoded);
        }
    }

    if ((r.state == "назначена" || r.state == "выполнена" || r.state == "закрыта") && is_blank(r.master)) {
        throw ParseError("нет мастера у заявки в состоянии «" + r.state + "»");
    }

    if (!is_blank(r.done) && !detail::is_datetime(r.done)) {
        throw ParseError("выполнена: не дата «" + r.done + "»");
    }
    if ((r.state == "выполнена" || r.state == "закрыта") && is_blank(r.done)) {
        throw ParseError("нет даты выполнения у заявки в состоянии «" + r.state + "»");
    }

    return r;
}

}  // namespace dispatch
