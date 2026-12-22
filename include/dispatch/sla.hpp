#pragma once

#include "dispatch/request.hpp"

#include <string>

namespace dispatch {

// Даты имеют формат ГГГГ-ММ-ДД ЧЧ:ММ. Некорректный ввод — invalid_argument.
// Плановая заявка — через пять рабочих дней (понедельник–пятница).
std::string deadline(const std::string& created, const std::string& priority);

// to − from, в минутах, включая отрицательный результат.
long long minutes_between(const std::string& from, const std::string& to);

// Выполнена позже срока. При пустом done возвращает false.
bool overdue(const Request& request);

}  // namespace dispatch
