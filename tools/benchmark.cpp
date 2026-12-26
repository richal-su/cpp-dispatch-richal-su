#include <QCoreApplication>
#include <QElapsedTimer>
#include <QTemporaryDir>
#include <iostream>
#include <sstream>

#include "dispatch/report.hpp"
#include "dispatch/store.hpp"
#include "dispatch/text.hpp"
#include "report_export.hpp"
int main(int argc, char* argv[]) {
    QCoreApplication app(argc, argv);
    QTemporaryDir directory;
    std::vector<dispatch::Request> rows;
    rows.reserve(150000);
    for (int id = 1; id <= 150000; ++id) {
        dispatch::Request request;
        request.id = id;
        request.created = "2026-10-05 08:15";
        request.house = "Лесная 12";
        request.entrance = 1;
        request.flat = id % 500 + 1;
        request.phone = "+79161234567";
        request.kind = "сантехника";
        request.priority = id % 3 == 0 ? "плановая" : id % 3 == 1 ? "обычная" : "аварийная";
        request.state = "новая";
        request.text = "Проверка производительности";
        rows.push_back(std::move(request));
    }
    dispatch::Registry source(std::move(rows));
    const auto path = directory.filePath("requests.csv");
    source.save_excel(path.toStdString());
    QElapsedTimer clock;
    clock.start();
    std::ostringstream errors;
    const auto loaded = dispatch::Registry::load(path.toStdString(), errors);
    const auto* found = loaded.find(150000);
    std::size_t matches = 0;
    for (const auto& request : loaded.all()) {
        if (dispatch::utf8_lower(request.house).find("лесная") != std::string::npos &&
            request.phone == "+79161234567") {
            ++matches;
        }
    }
    const auto search_ms = clock.elapsed();
    clock.restart();
    const auto report = dispatch::make_report(loaded, "2026-10-01", "2026-12-31", "2026-12-26 12:00",
                                              dispatch::WorkCalendar::russia_2026());
    export_report(report, directory.filePath("report.xlsx"));
    const auto report_ms = clock.elapsed();
    std::cout << "150000 requests: load and search " << search_ms << " ms; report and XLSX " << report_ms
              << " ms\n";
    return found && matches == 150000 && errors.str().empty() && search_ms <= 3000 && report_ms <= 10000 ? 0
                                                                                                         : 1;
}
