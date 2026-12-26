#pragma once
#include <QString>

#include "dispatch/report.hpp"
// Записывает книгу Excel с таблицами и встроенной диаграммой без внешних программ.
void export_report(const dispatch::PeriodReport& report, const QString& path);
