#define CHECK_MAIN
#include <chrono>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

#include "check.hpp"
#include "dispatch/masters.hpp"
#include "dispatch/queue.hpp"
#include "dispatch/registry.hpp"
#include "dispatch/request.hpp"
#include "dispatch/sla.hpp"
#include "dispatch/store.hpp"
#include "dispatch/text.hpp"

namespace {

const std::string kHeader =
    "номер;создана;дом;подъезд;квартира;телефон;вид;срочность;состояние;мастер;выполнена;описание";

const std::string kGood =
    "7;2026-09-01 01:20;Речная 38;2;62;+79350184637;отопление;обычная;новая;;;Течёт батарея";

}  // namespace

TEST("parse_request читает правильную строку") {
    const dispatch::Request r = dispatch::parse_request(kGood);
    CHECK_EQ(r.id, 7);
    CHECK_EQ(r.house, std::string("Речная 38"));
    CHECK_EQ(r.flat, 62);
    CHECK_EQ(r.kind, std::string("отопление"));
    CHECK_EQ(r.priority, std::string("обычная"));
    CHECK_EQ(r.state, std::string("новая"));
    CHECK_EQ(r.text, std::string("Течёт батарея"));
}

TEST("parse_request: мало полей — ParseError") {
    CHECK_THROWS(dispatch::parse_request("7;2026-09-01"), dispatch::ParseError);
}

TEST("parse_request: плохая дата — ParseError") {
    CHECK_THROWS(dispatch::parse_request("7;вчера;Речная 38;2;62;+79350184637;отопление;обычная;"
                                         "новая;;;Течёт батарея"),
                 dispatch::ParseError);
}

TEST("parse_request: пустой дом — ParseError") {
    CHECK_THROWS(dispatch::parse_request("7;2026-09-01 01:20;   ;2;62;+79350184637;отопление;обычная;"
                                         "новая;;;Течёт батарея"),
                 dispatch::ParseError);
}

TEST("parse_request: нет мастера у назначенной — ParseError") {
    CHECK_THROWS(dispatch::parse_request("7;2026-09-01 01:20;Речная 38;2;62;+79350184637;отопление;"
                                         "обычная;назначена;;;Течёт батарея"),
                 dispatch::ParseError);
}

TEST("read_requests принимает BOM и перевод строки Windows") {
    std::istringstream in("\xEF\xBB\xBF" + kHeader + "\r\n" + kGood + "\r\n");
    std::ostringstream errors;
    const auto all = dispatch::read_requests(in, errors);
    CHECK_EQ(all.size(), std::size_t{1});
    CHECK(errors.str().empty());
    if (!all.empty()) {
        CHECK_EQ(all[0].text, std::string("Течёт батарея"));
    }
}

TEST("find_request возвращает пустой указатель, если номера нет") {
    std::istringstream in(kHeader + "\n" + kGood + "\n");
    std::ostringstream errors;
    const auto all = dispatch::read_requests(in, errors);
    CHECK(dispatch::find_request(all, 99) == nullptr);
    const dispatch::Request* hit = dispatch::find_request(all, 7);
    CHECK(hit != nullptr);
}

TEST("read_requests считает строки без пустых, включая ошибки и повторные номера") {
    std::istringstream in(kHeader + "\n\n" + kGood + "\n \t\n7;плохо\n" + kGood);
    std::ostringstream errors;
    dispatch::ReadStats stats;
    const auto all = dispatch::read_requests(in, errors, &stats);
    CHECK_EQ(all.size(), std::size_t{1});
    CHECK_EQ(stats.rows, std::size_t{3});
    CHECK_EQ(stats.errors, std::size_t{2});
    CHECK_EQ(errors.str(), std::string("строка 5: полей 2, нужно 12\n"
                                       "строка 6: номер 7 уже был в строке 3\n"));

    std::istringstream empty(kHeader + "\n\n");
    CHECK(dispatch::read_requests(empty, errors, &stats).empty());
    CHECK_EQ(stats.rows, std::size_t{0});
    CHECK_EQ(stats.errors, std::size_t{0});
}

TEST("pad_right дополняет русское слово пробелами по символам") {
    CHECK_EQ(dispatch::utf8_length("отопление"), std::size_t{9});
    CHECK_EQ(dispatch::pad_right("отопление", 12), std::string("отопление   "));
    CHECK_EQ(dispatch::pad_left("ёлка", 6), std::string("  ёлка"));
}

TEST("utf8_lower опускает регистр и не смешивает е с ё") {
    CHECK_EQ(dispatch::utf8_lower("ЁЛКА"), std::string("ёлка"));
    CHECK(dispatch::utf8_lower("елка") != dispatch::utf8_lower("ёлка"));
}

TEST("Registry проверяет существование, мастера и переход в установленном порядке") {
    dispatch::Registry registry({dispatch::parse_request(kGood)});
    CHECK_THROWS(registry.assign(99, ""), dispatch::NotFound);
    CHECK_THROWS(registry.complete(7, "вчера"), dispatch::TransitionError);
    registry.cancel(7);
    CHECK_THROWS(registry.assign(7, " \t"), std::invalid_argument);
    CHECK_EQ(registry.find(7)->state, std::string("отменена"));
    CHECK(registry.find(7)->master.empty());
}

TEST("Registry complete сохраняет поля при ошибке и допускает время создания") {
    dispatch::Registry registry({dispatch::parse_request(kGood)});
    registry.assign(7, "Петров");
    CHECK_THROWS(registry.complete(7, "вчера"), std::invalid_argument);
    CHECK_THROWS(registry.complete(7, "2026-08-31 23:59"), std::invalid_argument);
    CHECK_EQ(registry.find(7)->state, std::string("назначена"));
    CHECK_EQ(registry.find(7)->master, std::string("Петров"));
    CHECK(registry.find(7)->done.empty());
    registry.complete(7, registry.find(7)->created);
    CHECK_EQ(registry.find(7)->done, registry.find(7)->created);
    CHECK_EQ(registry.find(7)->state, std::string("выполнена"));
}

TEST("Registry заменяет файл с русским именем и сохраняет старый при ошибке записи") {
    const auto suffix = std::chrono::steady_clock::now().time_since_epoch().count();
    const auto folder =
        std::filesystem::temp_directory_path() / ("dispatch-registry-test-" + std::to_string(suffix));
    std::filesystem::create_directory(folder);
    const auto file = folder / u8"заявки.csv";
    const auto utf8_path = file.u8string();
    const std::string path(utf8_path.begin(), utf8_path.end());
    dispatch::Registry registry({dispatch::parse_request(kGood)});
    registry.save(path);
    registry.assign(7, "Петров");
    registry.save(path);
    std::ostringstream errors;
    const auto saved = dispatch::Registry::load(path, errors);
    CHECK_EQ(saved.find(7)->master, std::string("Петров"));
    CHECK(errors.str().empty());

    std::ifstream before(file, std::ios::binary);
    std::ostringstream original;
    original << before.rdbuf();
    before.close();
    auto temporary = file;
    temporary += ".tmp";
    std::filesystem::create_directory(temporary);
    registry.assign(7, "Иванов");
    CHECK_THROWS(registry.save(path), dispatch::FileError);
    std::ifstream after(file, std::ios::binary);
    std::ostringstream unchanged;
    unchanged << after.rdbuf();
    after.close();
    CHECK_EQ(unchanged.str(), original.str());
    CHECK(std::filesystem::is_directory(temporary));
    std::filesystem::remove(temporary);
    std::filesystem::remove(file);
    std::filesystem::remove(folder);
}

TEST("SpecialtyPolicy предпочитает свободного специалиста незагруженному универсалу") {
    const std::vector<dispatch::Master> masters = {
        {"Васильев", "универсал"}, {"Сидоров", "лифт"}, {"Яковлев", "отопление"}};
    dispatch::Request first = dispatch::parse_request(kGood);
    first.state = "назначена";
    first.master = "Яковлев";
    dispatch::Request second = first;
    second.id = 8;
    const dispatch::Registry registry({first, second});
    const auto request = dispatch::parse_request(kGood);
    const dispatch::SpecialtyPolicy policy;
    CHECK(policy.choose(request, masters, registry) == &masters[2]);

    const std::vector<dispatch::Master> unrelated = {{"Сидоров", "лифт"}};
    CHECK(policy.choose(request, unrelated, registry) == nullptr);
    CHECK(policy.choose(request, {}, registry) == nullptr);
}

TEST("очередь сравнивает дату до номера и возвращает независимые копии открытых заявок") {
    dispatch::Request later = dispatch::parse_request(kGood);
    dispatch::Request earlier = later;
    earlier.id = 8;
    earlier.created = "2026-09-01 01:19";
    dispatch::Request completed = later;
    completed.id = 9;
    completed.state = "выполнена";
    completed.master = "Петров";
    completed.done = "2026-09-01 02:00";
    dispatch::Request cancelled = later;
    cancelled.id = 10;
    cancelled.state = "отменена";
    const dispatch::Registry registry({later, earlier, completed, cancelled});
    auto queue = dispatch::open_queue(registry);
    CHECK_EQ(queue.size(), std::size_t{2});
    CHECK(dispatch::compare_urgency(earlier, later) < 0);
    CHECK(dispatch::compare_urgency(later, earlier) > 0);
    CHECK(dispatch::compare_urgency(later, later) == 0);
    if (queue.size() == 2) {
        CHECK_EQ(queue[0].id, 8);
        CHECK_EQ(queue[1].id, 7);
        queue[0].text = "изменённая копия";
        CHECK_EQ(registry.find(8)->text, earlier.text);
    }
    CHECK_EQ(registry.all()[0].id, 7);
}

TEST("календарь отвергает несуществующую дату при чтении CSV и расчёте срока") {
    std::string invalid = kGood;
    invalid.replace(invalid.find("2026-09-01"), 10, "2026-02-29");
    CHECK_THROWS(dispatch::parse_request(invalid), dispatch::ParseError);
    CHECK_THROWS(dispatch::deadline("2026-02-29 10:00", "обычная"), std::invalid_argument);
    CHECK_THROWS(dispatch::deadline("2026-04-31 10:00", "плановая"), std::invalid_argument);
    invalid.replace(invalid.find("2026-02-29"), 10, "2028-02-29");
    CHECK_EQ(dispatch::parse_request(invalid).created, std::string("2028-02-29 01:20"));
}

TEST("minutes_between сохраняет знак и учитывает календарные границы века") {
    CHECK_EQ(dispatch::minutes_between("2027-01-01 00:15", "2026-12-31 23:45"), -30LL);
    CHECK_EQ(dispatch::minutes_between("2000-02-28 00:00", "2000-03-01 00:00"), 2880LL);
    CHECK_EQ(dispatch::minutes_between("2100-02-28 00:00", "2100-03-01 00:00"), 1440LL);
}
