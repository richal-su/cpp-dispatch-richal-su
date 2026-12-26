#include "main_window.hpp"

#include <QAction>
#include <QColor>
#include <QComboBox>
#include <QDateTime>
#include <QDockWidget>
#include <QFileDialog>
#include <QFileInfo>
#include <QHeaderView>
#include <QLabel>
#include <QMenu>
#include <QMenuBar>
#include <QStatusBar>
#include <QStringList>
#include <QTableView>
#include <QToolBar>
#include <algorithm>
#include <sstream>
#include <utility>

#include "day_chart.hpp"
#include "dispatch/queue.hpp"
#include "dispatch/registry.hpp"
#include "dispatch/stats.hpp"
#include "dispatch/store.hpp"
#include "new_request_dialog.hpp"
#include "request_model.hpp"

MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent),
      table_(new QTableView(this)),
      summary_(new QLabel(this)),
      shown_(new QLabel(this)),
      model_(new RequestModel(this)),
      filter_(new RequestFilter(this)),
      chart_(new DayChart(this)) {
    setWindowTitle(QStringLiteral("Диспетчер"));
    resize(1150, 650);

    table_->setObjectName(QStringLiteral("requestsTable"));
    filter_->setSourceModel(model_);
    table_->setModel(filter_);
    table_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table_->setSelectionBehavior(QAbstractItemView::SelectRows);
    table_->setSelectionMode(QAbstractItemView::SingleSelection);
    table_->verticalHeader()->setVisible(false);
    table_->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    table_->horizontalHeader()->setSectionResizeMode(5, QHeaderView::Stretch);
    setCentralWidget(table_);

    summary_->setObjectName(QStringLiteral("summaryLabel"));
    summary_->setText(QStringLiteral("заявок: 0, открытых: 0, ошибок в файле: 0"));
    statusBar()->addPermanentWidget(summary_, 1);
    shown_->setObjectName(QStringLiteral("shownLabel"));
    statusBar()->addPermanentWidget(shown_);
    auto* toolbar = addToolBar(QStringLiteral("Фильтры"));
    auto* kind = new QComboBox(toolbar);
    kind->setObjectName(QStringLiteral("kindFilter"));
    kind->addItems({QStringLiteral("все виды"), QStringLiteral("сантехника"), QStringLiteral("электрика"),
                    QStringLiteral("лифт"), QStringLiteral("отопление"), QStringLiteral("уборка"),
                    QStringLiteral("прочее")});
    toolbar->addWidget(kind);
    auto* state = new QComboBox(toolbar);
    state->setObjectName(QStringLiteral("stateFilter"));
    state->addItems({QStringLiteral("все"), QStringLiteral("открытые"), QStringLiteral("новая"),
                     QStringLiteral("назначена"), QStringLiteral("выполнена"), QStringLiteral("закрыта"),
                     QStringLiteral("отменена")});
    toolbar->addWidget(state);
    auto update_shown = [this] { shown_->setText(QStringLiteral("показано: %1").arg(filter_->rowCount())); };
    connect(kind, &QComboBox::currentIndexChanged, this,
            [this, kind](int index) { filter_->set_kind(index == 0 ? QString() : kind->currentText()); });
    connect(state, &QComboBox::currentIndexChanged, this,
            [this, state](int index) { filter_->set_state(index == 0 ? QString() : state->currentText()); });
    connect(filter_, &QAbstractItemModel::modelReset, this, update_shown);
    connect(filter_, &QAbstractItemModel::rowsInserted, this, update_shown);
    connect(filter_, &QAbstractItemModel::rowsRemoved, this, update_shown);
    update_shown();

    auto* dock = new QDockWidget(QStringLiteral("Заявки по дням"), this);
    chart_->setObjectName(QStringLiteral("dayChart"));
    dock->setWidget(chart_);
    addDockWidget(Qt::BottomDockWidgetArea, dock);

    auto* file_menu = menuBar()->addMenu(QStringLiteral("Файл"));
    auto* open_action = file_menu->addAction(QStringLiteral("Открыть…"));
    open_action->setObjectName(QStringLiteral("openAction"));
    open_action->setShortcut(QKeySequence::Open);
    connect(open_action, &QAction::triggered, this, [this] {
        const QString path = QFileDialog::getOpenFileName(this, QStringLiteral("Открыть файл заявок"), {},
                                                          QStringLiteral("CSV (*.csv);;Все файлы (*)"));
        if (!path.isEmpty()) {
            open_file(path);
        }
    });

    auto* requests_menu = menuBar()->addMenu(QStringLiteral("Заявки"));
    auto* action = requests_menu->addAction(QStringLiteral("Новая заявка"));
    action->setObjectName(QStringLiteral("newRequestAction"));
    action->setShortcut(QKeySequence::New);
    connect(action, &QAction::triggered, this, [this] {
        if (path_.isEmpty()) {
            summary_->setText(QStringLiteral("файл не открыт"));
            return;
        }
        if (!ensure_login()) {
            return;
        }
        NewRequestDialog dialog(this);
        if (dialog.exec() == QDialog::Accepted) {
            add_request(dialog.draft(),
                        QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd HH:mm")));
        }
    });
    install_workflow();
}

bool MainWindow::open_file(const QString& path) {
    model_->set_registry(dispatch::Registry{});
    chart_->set_days({});
    path_.clear();
    registry_ = {};
    file_errors_ = 0;
    setWindowTitle(QStringLiteral("Диспетчер"));
    workspace_.logout();
    update_session();
    try {
        std::ostringstream errors;
        dispatch::ReadStats stats;
        registry_ = dispatch::Registry(dispatch::load_requests(path.toStdString(), errors, &stats));
        path_ = QFileInfo(path).absoluteFilePath();
        file_errors_ = stats.errors;
        if (file_errors_ == 0) {
            workspace_.open(path_);
            registry_ = workspace_.registry();
        }
        refresh_table();
        setWindowTitle(QStringLiteral("Диспетчер — %1").arg(QFileInfo(path).fileName()));
        update_session();
        return true;
    } catch (const dispatch::FileError& error) {
        summary_->setText(QString::fromStdString(error.what()));
        return false;
    } catch (const std::exception& error) {
        path_.clear();
        registry_ = {};
        summary_->setText(QString::fromStdString(error.what()));
        return false;
    }
}

bool MainWindow::add_request(const dispatch::Request& draft, const QString& now) {
    if (path_.isEmpty()) {
        summary_->setText(QStringLiteral("файл не открыт"));
        return false;
    }
    if (file_errors_ != 0) {
        summary_->setText(QStringLiteral("в файле есть ошибки — сначала исправьте их (dispatch check)"));
        return false;
    }
    try {
        if (workspace_.has_accounts()) {
            workspace_.add(draft, now);
            model_->set_registry(dispatch::Registry{});
            registry_ = workspace_.registry();
            refresh_table();
            return true;
        }
        auto updated = registry_;
        updated.add(draft, now.toStdString());
        updated.save(path_.toStdString());
        model_->set_registry(dispatch::Registry{});
        registry_ = std::move(updated);
        refresh_table();
        return true;
    } catch (const dispatch::ParseError& error) {
        summary_->setText(QString::fromStdString(error.what()));
    } catch (const dispatch::FileError& error) {
        summary_->setText(QString::fromStdString(error.what()));
    } catch (const std::exception& error) {
        summary_->setText(QString::fromStdString(error.what()));
    }
    return false;
}

void MainWindow::refresh_table() {
    const auto& requests = registry_.all();
    const auto open_count = std::count_if(requests.begin(), requests.end(), dispatch::is_open);
    model_->set_registry(registry_);
    model_->set_calendar(workspace_.calendar());
    chart_->set_days(dispatch::per_day(registry_));
    shown_->setText(QStringLiteral("показано: %1").arg(filter_->rowCount()));

    summary_->setText(QStringLiteral("заявок: %1, открытых: %2, ошибок в файле: %3")
                          .arg(static_cast<qulonglong>(requests.size()))
                          .arg(static_cast<qlonglong>(open_count))
                          .arg(static_cast<qulonglong>(file_errors_)));
}
