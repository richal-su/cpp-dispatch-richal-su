#include <QApplication>
#include <QStringList>

#include "main_window.hpp"

int main(int argc, char* argv[]) {
    QApplication application(argc, argv);
    MainWindow window;
    const QStringList args = application.arguments();
    if (args.size() > 1) {
        window.open_file(args[1]);
    }
    window.show();
    return application.exec();
}
