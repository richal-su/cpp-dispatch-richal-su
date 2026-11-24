#define CHECK_MAIN
#include "check.hpp"
#include "dispatch/request.hpp"
#include "dispatch/store.hpp"
#include "dispatch/text.hpp"

#include <sstream>
#include <string>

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
