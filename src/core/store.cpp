#include "dispatch/store.hpp"

#include <cctype>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>

#include "csv.hpp"

namespace dispatch {
namespace {

bool is_blank(std::string_view s) {
    for (unsigned char ch : s) {
        if (!std::isspace(ch)) {
            return false;
        }
    }
    return true;
}

}  // namespace

std::vector<Request> read_requests(std::istream& in, std::ostream& errors, ReadStats* stats) {
    std::string line;
    if (!std::getline(in, line)) {
        throw FileError("не файл заявок: первая строка — не заголовок");
    }
    detail::strip_cr(line);
    detail::strip_utf8_bom(line);
    if (line != detail::kRequestHeader) {
        throw FileError("не файл заявок: первая строка — не заголовок");
    }

    std::vector<Request> out;
    ReadStats counts;
    std::unordered_map<int, int> first_line;
    int line_no = 1;
    while (std::getline(in, line)) {
        ++line_no;
        detail::strip_cr(line);
        if (is_blank(line)) {
            continue;
        }
        ++counts.rows;
        try {
            Request req = parse_request(line);
            const auto it = first_line.find(req.id);
            if (it != first_line.end()) {
                errors << "строка " << line_no << ": номер " << req.id << " уже был в строке " << it->second
                       << '\n';
                continue;
            }
            first_line.emplace(req.id, line_no);
            out.push_back(std::move(req));
        } catch (const ParseError& e) {
            errors << "строка " << line_no << ": " << e.what() << '\n';
        }
    }
    counts.errors = counts.rows - out.size();
    if (stats != nullptr) {
        *stats = counts;
    }
    return out;
}

std::vector<Request> load_requests(const std::string& path, std::ostream& errors, ReadStats* stats) {
    std::ifstream in(std::filesystem::path(std::u8string(path.begin(), path.end())));
    if (!in) {
        throw FileError("не открыть файл: " + path);
    }
    return read_requests(in, errors, stats);
}

const Request* find_request(const std::vector<Request>& all, int id) {
    for (const Request& req : all) {
        if (req.id == id) {
            return &req;
        }
    }
    return nullptr;
}

}  // namespace dispatch
