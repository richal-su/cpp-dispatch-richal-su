#define CHECK_MAIN
#define CHECK_QT
#include <QBrush>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QJsonObject>
#include <QLineEdit>
#include <QTableView>
#include <QTemporaryDir>
#include <algorithm>
#include <sstream>

#include "check.hpp"
#include "dispatch/calendar.hpp"
#include "dispatch/masters.hpp"
#include "dispatch/report.hpp"
#include "dispatch/sla.hpp"
#include "dispatch/store.hpp"
#include "main_window.hpp"
#include "report_export.hpp"
#include "request_model.hpp"
#include "workspace.hpp"
namespace {
dispatch::Request draft(const std::string& priority = "обычная") {
    dispatch::Request request;
    request.house = "Лесная 12";
    request.entrance = 2;
    request.flat = 45;
    request.phone = "+79161234567";
    request.kind = "сантехника";
    request.priority = priority;
    request.text = "Течёт кран; нужна замена";
    return request;
}
struct Fixture {
    QTemporaryDir directory;
    QString path = directory.filePath(QStringLiteral("requests.csv"));
    Workspace workspace;
    Fixture() {
        dispatch::Registry{}.save(path.toStdString());
        workspace.open(path);
        workspace.create_account("dispatcher", "correct-password", QStringLiteral("Анна Иванова"), true);
        workspace.login("dispatcher", "correct-password");
    }
};
template <typename Function>
bool rejected(Function function) {
    try {
        function();
    } catch (const std::exception&) {
        return true;
    }
    return false;
}
QByteArray read(const QString& path) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        throw std::runtime_error("файл не открыт");
    }
    return file.readAll();
}
void write(const QString& path, const QByteArray& bytes) {
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size()) {
        throw std::runtime_error("файл не записан");
    }
}
}  // namespace
TEST("ПИ-01: регистрация, сохранение, уникальный номер и поиск") {
    Fixture fixture;
    CHECK_EQ(fixture.workspace.add(draft(), "2026-10-05 08:15"), 1);
    CHECK_EQ(fixture.workspace.add(draft(), "2026-10-05 08:16"), 2);
    MainWindow window;
    CHECK(window.open_file(fixture.path));
    auto* search = window.findChild<QLineEdit*>("searchEdit");
    auto* view = window.findChild<QTableView*>("requestsTable");
    CHECK(search && view);
    if (!search || !view) {
        return;
    }
    search->setText("2");
    CHECK_EQ(view->model()->rowCount(), 1);
    CHECK_EQ(view->model()->data(view->model()->index(0, 0)).toInt(), 2);
    CHECK_EQ(fixture.workspace.registry().find(2)->text, draft().text);
    auto quoted = draft();
    quoted.text = "\"Кран\"; заменить прокладку";
    fixture.workspace.add(quoted, "2026-10-05 08:17");
    Workspace reopened;
    CHECK(reopened.open(fixture.path));
    CHECK_EQ(reopened.registry().find(3)->text, quoted.text);
}
TEST("ПИ-02: часы, пять рабочих дней, праздники, переносы, открытая просрочка") {
    const auto calendar = dispatch::WorkCalendar::russia_2026();
    CHECK_EQ(dispatch::deadline("2026-10-05 08:15", "аварийная", calendar), std::string("2026-10-05 09:15"));
    CHECK_EQ(dispatch::deadline("2026-10-05 08:15", "обычная", calendar), std::string("2026-10-06 08:15"));
    CHECK_EQ(dispatch::deadline("2026-10-09 08:15", "плановая", calendar), std::string("2026-10-16 08:15"));
    CHECK_EQ(dispatch::deadline("2026-04-30 08:15", "плановая", calendar), std::string("2026-05-08 08:15"));
    CHECK_EQ(dispatch::deadline("2026-01-02 08:15", "плановая", calendar), std::string("2026-01-16 08:15"));
    CHECK_EQ(dispatch::deadline("2026-11-02 08:15", "плановая", calendar), std::string("2026-11-10 08:15"));
    dispatch::Registry registry;
    registry.add(draft("аварийная"), "2026-10-05 08:15");
    CHECK(!dispatch::overdue_at(*registry.find(1), "2026-10-05 09:15", calendar));
    CHECK(dispatch::overdue_at(*registry.find(1), "2026-10-05 09:16", calendar));
    auto changed = calendar;
    changed.working_days.insert("2026-10-10");
    CHECK_EQ(dispatch::deadline("2026-10-09 08:15", "плановая", changed), std::string("2026-10-15 08:15"));
}
TEST("ПИ-03: свободный специалист, универсал, минимальная загрузка") {
    dispatch::Registry registry;
    const std::vector<dispatch::Master> masters{
        {"Петров", "сантехника"}, {"Сидоров", "универсал"}, {"Иванов", "электрика"}};
    const auto request = draft();
    dispatch::DispatcherPolicy policy;
    CHECK_EQ(policy.choose(request, masters, registry)->name, std::string("Петров"));
    for (int i = 0; i < 3; ++i) {
        const auto id = registry.add(request, "2026-10-05 08:15");
        registry.assign(id, "Петров");
    }
    CHECK_EQ(policy.choose(request, masters, registry)->name, std::string("Сидоров"));
    for (int i = 0; i < 3; ++i) {
        const auto id = registry.add(request, "2026-10-05 08:15");
        registry.assign(id, "Сидоров");
    }
    CHECK_EQ(policy.choose(request, masters, registry)->name, std::string("Иванов"));
}
TEST("ПИ-04: поиск в окне по номеру, телефону и адресу со состоянием и мастером") {
    Fixture fixture;
    fixture.workspace.add(draft(), "2026-10-05 08:15");
    fixture.workspace.assign(1, QStringLiteral("Петров"), "2026-10-05 08:20");
    MainWindow window;
    CHECK(window.open_file(fixture.path));
    auto* search = window.findChild<QLineEdit*>("searchEdit");
    auto* view = window.findChild<QTableView*>("requestsTable");
    CHECK(search && view);
    if (!search || !view) {
        return;
    }
    for (const auto& text :
         {QStringLiteral("1"), QStringLiteral("+79161234567"), QStringLiteral("ЛЕСНАЯ 12")}) {
        search->setText(text);
        CHECK_EQ(view->model()->rowCount(), 1);
        CHECK_EQ(view->model()->data(view->model()->index(0, 4)).toString().toStdString(),
                 std::string("назначена"));
        CHECK_EQ(view->model()->data(view->model()->index(0, 6)).toString().toStdString(),
                 std::string("Петров"));
    }
}
TEST("ПИ-05: отчёт за неделю, месяц, квартал; сроки, мастера и границы периода") {
    Fixture fixture;
    fixture.workspace.add(draft(), "2026-10-05 08:15");
    fixture.workspace.assign(1, QStringLiteral("Петров"), "2026-10-05 08:20");
    fixture.workspace.complete(1, QStringLiteral("Петров"), "2026-10-05 09:00");
    fixture.workspace.close(1, true, "2026-10-05 09:05");
    fixture.workspace.add(draft("аварийная"), "2026-10-06 08:00");
    fixture.workspace.add(draft(), "2026-11-01 08:00");
    const auto calendar = dispatch::WorkCalendar::russia_2026();
    const auto week = dispatch::make_report(fixture.workspace.registry(), "2026-10-05", "2026-10-11",
                                            "2026-11-01 10:00", calendar);
    const auto month = dispatch::make_report(fixture.workspace.registry(), "2026-10-01", "2026-10-31",
                                             "2026-11-01 10:00", calendar);
    const auto quarter = dispatch::make_report(fixture.workspace.registry(), "2026-10-01", "2026-12-31",
                                               "2026-11-01 10:00", calendar);
    CHECK_EQ(week.totals.total, 2);
    CHECK_EQ(week.totals.on_time, 1);
    CHECK_EQ(week.totals.late, 1);
    CHECK_EQ(week.masters.at("Петров"), 1);
    CHECK_EQ(week.days.size(), std::size_t{7});
    CHECK_EQ(week.days.back().second, 0);
    CHECK_EQ(month.days.size(), std::size_t{31});
    CHECK_EQ(month.totals.total, 2);
    CHECK_EQ(quarter.totals.total, 3);
    CHECK(rejected([&] {
        dispatch::make_report(fixture.workspace.registry(), "2026-11-01", "2026-10-01", "2026-11-01 10:00",
                              calendar);
    }));
}
TEST("ПИ-06: Excel-книга со сводкой, днями и встроенной диаграммой") {
    dispatch::Registry registry;
    registry.add(draft(), "2026-10-05 08:15");
    const auto report = dispatch::make_report(registry, "2026-10-01", "2026-10-31", "2026-10-05 09:00",
                                              dispatch::WorkCalendar::russia_2026());
    const auto directory = QDir::tempPath() + QStringLiteral("/dispatch-acceptance");
    CHECK(QDir().mkpath(directory));
    const auto path = directory + QStringLiteral("/report.xlsx");
    export_report(report, path);
    const auto bytes = read(path);
    CHECK(bytes.startsWith("PK"));
    CHECK(bytes.contains("xl/charts/chart1.xml"));
    CHECK(bytes.contains("xl/worksheets/sheet2.xml"));
    CHECK(bytes.contains(QStringLiteral("Заявки по дням").toUtf8()));
}
TEST("ПИ-07: журнал сохраняется, время нельзя исправить задним числом") {
    Fixture fixture;
    fixture.workspace.add(draft(), "2026-10-05 08:15");
    fixture.workspace.assign(1, QStringLiteral("Петров"), "2026-10-05 08:20");
    CHECK(rejected([&] { fixture.workspace.complete(1, QStringLiteral("Петров"), "2026-10-05 08:19"); }));
    CHECK_EQ(fixture.workspace.registry().find(1)->state, std::string("назначена"));
    Workspace reopened;
    CHECK(reopened.open(fixture.path));
    CHECK_EQ(reopened.history(1).size(), 2);
    CHECK_EQ(reopened.history(1).last().toObject().value("who").toString().toStdString(),
             std::string("Анна Иванова"));
    auto bytes = read(fixture.path);
    bytes.replace("2026-10-05 08:15", "2026-10-04 08:15");
    write(fixture.path, bytes);
    CHECK(rejected([&] { reopened.open(fixture.path); }));
}
TEST("ПИ-09: выполнена со слов указанного мастера, отдельная запись в журнале") {
    Fixture fixture;
    fixture.workspace.add(draft(), "2026-10-05 08:15");
    fixture.workspace.assign(1, QStringLiteral("Петров"), "2026-10-05 08:20");
    CHECK(rejected([&] { fixture.workspace.complete(1, "", "2026-10-05 09:00"); }));
    fixture.workspace.complete(1, QStringLiteral("Петров"), "2026-10-05 09:00");
    CHECK_EQ(fixture.workspace.registry().find(1)->state, std::string("выполнена"));
    CHECK_EQ(fixture.workspace.history(1).last().toObject().value("detail").toString().toStdString(),
             std::string("Петров"));
}
TEST("ПИ-10: права мастера, пароль, подтверждение жильца и граница двух суток") {
    Fixture fixture;
    fixture.workspace.create_account("master", "master-password", QStringLiteral("Петров"), false);
    fixture.workspace.add(draft(), "2026-10-05 08:15");
    fixture.workspace.assign(1, QStringLiteral("Петров"), "2026-10-05 08:20");
    fixture.workspace.complete(1, QStringLiteral("Петров"), "2026-10-05 09:00");
    CHECK(rejected([&] { fixture.workspace.close(1, false, "2026-10-07 08:59"); }));
    CHECK(!fixture.workspace.login("master", "wrong-password"));
    CHECK(fixture.workspace.login("master", "master-password"));
    CHECK(rejected([&] { fixture.workspace.close(1, true, "2026-10-07 09:00"); }));
    CHECK(rejected([&] { fixture.workspace.assign(1, "Другой", "2026-10-07 09:00"); }));
    CHECK(fixture.workspace.login("dispatcher", "correct-password"));
    fixture.workspace.close(1, false, "2026-10-07 09:00");
    CHECK_EQ(fixture.workspace.registry().find(1)->state, std::string("закрыта"));
    CHECK(!read(fixture.path + ".users.json").contains("correct-password"));
}
TEST("ПИ-11: аварийная первая, подсветка за 14 минут, обновление времени") {
    dispatch::Registry registry;
    registry.add(draft(), "2026-10-05 08:00");
    registry.add(draft("аварийная"), "2026-10-05 08:15");
    RequestModel model;
    model.set_clock("2026-10-05 09:00");
    model.set_registry(registry);
    CHECK_EQ(model.request(0).id, 2);
    CHECK_EQ(model.data(model.index(0, 0), Qt::BackgroundRole).value<QBrush>().color(),
             QColor(255, 220, 220));
    model.set_clock("2026-10-05 09:01");
    CHECK_EQ(model.data(model.index(0, 0), Qt::BackgroundRole).value<QBrush>().color(),
             QColor(255, 235, 155));
    CHECK(model.data(model.index(0, 0), Qt::ToolTipRole).toString().contains(QStringLiteral("меньше 15")));
    model.set_clock("2026-10-05 09:16");
    CHECK(model.data(model.index(0, 0), Qt::ToolTipRole).toString().contains(QStringLiteral("Просрочена")));
}
TEST("ПИ-12: CSV UTF-8 BOM и 12 столбцов, русские данные и точка с запятой") {
    const auto directory = QDir::tempPath() + QStringLiteral("/dispatch-acceptance");
    CHECK(QDir().mkpath(directory));
    dispatch::Registry registry;
    registry.add(draft(), "2026-10-05 08:15");
    auto plain = draft();
    plain.text = "Проверка чтения в Excel";
    registry.add(plain, "2026-10-05 08:20");
    registry.save_excel((directory + QStringLiteral("/requests.csv")).toStdString());
    const auto bytes = read(directory + QStringLiteral("/requests.csv"));
    CHECK(bytes.startsWith("\xEF\xBB\xBF"));
    CHECK(bytes.contains("\r\n"));
    std::ostringstream errors;
    const auto loaded =
        dispatch::Registry::load((directory + QStringLiteral("/requests.csv")).toStdString(), errors);
    CHECK_EQ(loaded.size(), std::size_t{2});
    CHECK_EQ(loaded.find(1)->text, draft().text);
    CHECK(errors.str().empty());
}
TEST("Сохранение: восстановление после прерывания и запрет потерянного обновления") {
    Fixture fixture;
    fixture.workspace.add(draft(), "2026-10-05 08:15");
    const auto old = read(fixture.path);
    Workspace stale;
    stale.open(fixture.path);
    CHECK(stale.login("dispatcher", "correct-password"));
    fixture.workspace.assign(1, QStringLiteral("Петров"), "2026-10-05 08:20");
    CHECK(rejected([&] { stale.assign(1, "Другой", "2026-10-05 08:21"); }));
    write(fixture.path, old);
    Workspace recovered;
    CHECK(recovered.open(fixture.path));
    CHECK_EQ(recovered.registry().find(1)->state, std::string("назначена"));
    CHECK_EQ(recovered.history(1).size(), 2);
}
