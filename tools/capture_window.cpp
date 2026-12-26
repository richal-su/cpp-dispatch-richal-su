#include <QAction>
#include <QApplication>
#include <QDialog>
#include <QDir>
#include <QTableView>
#include <QTimer>

#include "main_window.hpp"
int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    const auto args = app.arguments();
    if (args.size() != 3) {
        return 2;
    }
    QDir().mkpath(args[2]);
    MainWindow window;
    if (!window.open_file(args[1])) {
        return 1;
    }
    window.show();
    app.processEvents();
    if (!window.grab().save(args[2] + "/dispatch-window.png")) {
        return 1;
    }
    auto capture_dialog = [&args](const QString& name) {
        QTimer::singleShot(150, [&args, name] {
            for (auto* widget : QApplication::topLevelWidgets()) {
                auto* dialog = qobject_cast<QDialog*>(widget);
                if (dialog && dialog->isVisible()) {
                    dialog->grab().save(args[2] + '/' + name);
                    dialog->accept();
                }
            }
        });
    };
    capture_dialog("dispatch-report.png");
    window.findChild<QAction*>("periodReportAction")->trigger();
    auto* table = window.findChild<QTableView*>("requestsTable");
    table->setCurrentIndex(table->model()->index(0, 0));
    capture_dialog("dispatch-card.png");
    window.findChild<QAction*>("cardAction")->trigger();
    return 0;
}
