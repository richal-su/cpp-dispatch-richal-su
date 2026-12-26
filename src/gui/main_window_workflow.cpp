#include <QAbstractButton>
#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDateEdit>
#include <QDateTime>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFile>
#include <QFileDialog>
#include <QFormLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSignalBlocker>
#include <QStatusBar>
#include <QTableView>
#include <QTableWidget>
#include <QTimer>
#include <QToolBar>
#include <QVBoxLayout>

#include "day_chart.hpp"
#include "dispatch/masters.hpp"
#include "dispatch/report.hpp"
#include "dispatch/store.hpp"
#include "main_window.hpp"
#include "report_export.hpp"
#include "request_model.hpp"
namespace {
QString now() { return QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd HH:mm")); }
void error(QWidget* parent, const std::exception& exception) {
    QMessageBox::warning(parent, QStringLiteral("Операция не выполнена"),
                         QString::fromStdString(exception.what()));
}
QMessageBox::StandardButton question(QWidget* parent, const QString& title, const QString& text,
                                     QMessageBox::StandardButtons buttons = QMessageBox::Yes |
                                                                            QMessageBox::No) {
    QMessageBox dialog(QMessageBox::Question, title, text, buttons, parent);
    if (dialog.button(QMessageBox::Yes)) {
        dialog.button(QMessageBox::Yes)->setText(QStringLiteral("Да"));
    }
    if (dialog.button(QMessageBox::No)) {
        dialog.button(QMessageBox::No)->setText(QStringLiteral("Нет"));
    }
    if (dialog.button(QMessageBox::Cancel)) {
        dialog.button(QMessageBox::Cancel)->setText(QStringLiteral("Отмена"));
    }
    return static_cast<QMessageBox::StandardButton>(dialog.exec());
}
}  // namespace
void MainWindow::install_workflow() {
    auto* search_bar = addToolBar(QStringLiteral("Поиск"));
    auto* search = new QLineEdit(search_bar);
    search->setObjectName(QStringLiteral("searchEdit"));
    search->setPlaceholderText(QStringLiteral("Номер, телефон, адрес или текст заявки"));
    search->setClearButtonEnabled(true);
    search->setMinimumWidth(290);
    search_bar->addWidget(search);
    connect(search, &QLineEdit::textChanged, filter_, &RequestFilter::set_search);
    auto* card_action = search_bar->addAction(QStringLiteral("Карточка"));
    card_action->setObjectName(QStringLiteral("cardAction"));
    connect(card_action, &QAction::triggered, this, &MainWindow::show_card);
    connect(table_, &QTableView::doubleClicked, this, [this] { show_card(); });
    auto* file_menu = menuBar()->actions().first()->menu();
    auto* create = file_menu->addAction(QStringLiteral("Создать файл заявок…"));
    connect(create, &QAction::triggered, this, [this] {
        const auto path = QFileDialog::getSaveFileName(this, QStringLiteral("Новый файл заявок"), {},
                                                       QStringLiteral("CSV (*.csv)"));
        if (path.isEmpty()) {
            return;
        }
        if (QFile::exists(path)) {
            QMessageBox::warning(
                this, QStringLiteral("Новый файл"),
                QStringLiteral("Выберите новое имя, чтобы сохранить существующие заявки и журнал."));
            return;
        }
        try {
            dispatch::Registry{}.save(path.toStdString());
            if (open_file(path)) {
                ensure_login();
            }
        } catch (const std::exception& exception) {
            error(this, exception);
        }
    });
    auto* operations = menuBar()->addMenu(QStringLiteral("Действия"));
    for (const auto& text : {QStringLiteral("Назначить мастера"), QStringLiteral("Выполнена"),
                             QStringLiteral("Закрыть"), QStringLiteral("Отменить")}) {
        auto* action = operations->addAction(text);
        connect(action, &QAction::triggered, this, [this, text] { change_request(text); });
    }
    auto* report = operations->addAction(QStringLiteral("Отчёт за период…"));
    report->setObjectName(QStringLiteral("periodReportAction"));
    connect(report, &QAction::triggered, this, &MainWindow::show_report);
    auto* settings = menuBar()->addMenu(QStringLiteral("Доступ и календарь"));
    auto* login_action = settings->addAction(QStringLiteral("Войти / сменить пользователя…"));
    connect(login_action, &QAction::triggered, this, [this] {
        workspace_.logout();
        ensure_login();
    });
    auto* logout = settings->addAction(QStringLiteral("Выйти из учётной записи"));
    connect(logout, &QAction::triggered, this, [this] {
        workspace_.logout();
        update_session();
    });
    auto* account = settings->addAction(QStringLiteral("Добавить пользователя…"));
    connect(account, &QAction::triggered, this, [this] {
        if (ensure_login()) {
            create_account();
        }
    });
    auto* calendar = settings->addAction(QStringLiteral("Производственный календарь…"));
    connect(calendar, &QAction::triggered, this, &MainWindow::edit_calendar);
    session_ = new QLabel(this);
    session_->setObjectName(QStringLiteral("sessionLabel"));
    statusBar()->addWidget(session_);
    update_session();
    auto* timer = new QTimer(this);
    timer->setInterval(30000);
    connect(timer, &QTimer::timeout, model_, &RequestModel::refresh_deadlines);
    timer->start();
}
void MainWindow::update_session() {
    if (!session_) {
        return;
    }
    session_->setText(workspace_.actor().isEmpty()
                          ? QStringLiteral("Просмотр")
                          : QStringLiteral("%1 · %2").arg(
                                workspace_.actor(), workspace_.is_dispatcher() ? QStringLiteral("диспетчер")
                                                                               : QStringLiteral("мастер")));
}
void MainWindow::create_account(bool first) {
    QDialog dialog(this);
    dialog.setWindowTitle(first ? QStringLiteral("Учётная запись диспетчера")
                                : QStringLiteral("Новый пользователь"));
    auto* form = new QFormLayout(&dialog);
    QLineEdit login_name;
    QLineEdit name;
    QLineEdit password;
    password.setEchoMode(QLineEdit::Password);
    QCheckBox dispatcher(QStringLiteral("Диспетчер: регистрация и изменение заявок"));
    dispatcher.setChecked(first);
    dispatcher.setEnabled(!first);
    form->addRow(QStringLiteral("Логин"), &login_name);
    form->addRow(QStringLiteral("Имя и фамилия"), &name);
    form->addRow(QStringLiteral("Пароль (не менее 8 символов)"), &password);
    form->addRow(&dispatcher);
    QDialogButtonBox buttons(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    buttons.button(QDialogButtonBox::Cancel)->setText(QStringLiteral("Отмена"));
    form->addRow(&buttons);
    connect(&buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(&buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    if (dialog.exec() != QDialog::Accepted) {
        return;
    }
    try {
        workspace_.create_account(login_name.text(), password.text(), name.text(), dispatcher.isChecked());
        if (first) {
            workspace_.login(login_name.text(), password.text());
        }
        update_session();
    } catch (const std::exception& exception) {
        error(this, exception);
    }
}
bool MainWindow::ensure_login() {
    if (path_.isEmpty() || file_errors_ != 0) {
        QMessageBox::information(this, QStringLiteral("Файл заявок"),
                                 QStringLiteral("Откройте корректный файл заявок."));
        return false;
    }
    if (!workspace_.has_accounts()) {
        create_account(true);
    }
    if (workspace_.has_accounts() && workspace_.actor().isEmpty()) {
        QDialog dialog(this);
        dialog.setWindowTitle(QStringLiteral("Вход"));
        auto* form = new QFormLayout(&dialog);
        QLineEdit login_name;
        QLineEdit password;
        password.setEchoMode(QLineEdit::Password);
        form->addRow(QStringLiteral("Логин"), &login_name);
        form->addRow(QStringLiteral("Пароль"), &password);
        QDialogButtonBox buttons(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
        buttons.button(QDialogButtonBox::Cancel)->setText(QStringLiteral("Отмена"));
        form->addRow(&buttons);
        connect(&buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
        connect(&buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
        if (dialog.exec() != QDialog::Accepted) {
            return false;
        }
        if (!workspace_.login(login_name.text(), password.text())) {
            QMessageBox::warning(this, QStringLiteral("Вход"), QStringLiteral("Неверный логин или пароль"));
        }
        update_session();
    }
    if (!workspace_.is_dispatcher() && !workspace_.actor().isEmpty()) {
        QMessageBox::information(this, QStringLiteral("Доступ"),
                                 QStringLiteral("Мастеру доступен просмотр. Изменения выполняет диспетчер."));
    }
    return workspace_.is_dispatcher();
}
int MainWindow::selected_id() const {
    const auto selected = table_->currentIndex();
    if (!selected.isValid()) {
        return 0;
    }
    return model_->request(filter_->mapToSource(selected).row()).id;
}
void MainWindow::show_card() {
    const int id = selected_id();
    const auto* request = registry_.find(id);
    if (!request) {
        return;
    }
    QDialog dialog(this);
    dialog.setWindowTitle(QStringLiteral("Заявка №%1").arg(id));
    dialog.resize(780, 560);
    auto* layout = new QVBoxLayout(&dialog);
    auto* details = new QPlainTextEdit(&dialog);
    details->setReadOnly(true);
    QString text =
        QStringLiteral(
            "№%1\nСоздана: %2\nАдрес: %3, подъезд %4, кв. %5\nТелефон: %6\nВид работ: %7\nСрочность: "
            "%8\nСостояние: %9\nМастер: %10\nВыполнена: %11\nОписание: %12\n\nЖурнал действий\n")
            .arg(id)
            .arg(QString::fromStdString(request->created), QString::fromStdString(request->house))
            .arg(request->entrance)
            .arg(request->flat)
            .arg(QString::fromStdString(request->phone), QString::fromStdString(request->kind),
                 QString::fromStdString(request->priority), QString::fromStdString(request->state),
                 QString::fromStdString(request->master), QString::fromStdString(request->done),
                 QString::fromStdString(request->text));
    const auto history = workspace_.history(id);
    for (const auto& value : history) {
        const auto event = value.toObject();
        text += QStringLiteral("%1 · %2 · %3 · %4 → %5 · %6\n")
                    .arg(event.value("when").toString(), event.value("who").toString(),
                         event.value("action").toString(), event.value("before").toString(),
                         event.value("after").toString(), event.value("detail").toString());
    }
    if (history.isEmpty()) {
        text +=
            QStringLiteral("Заявка загружена из исходного CSV. Новые действия будут записаны в журнал.\n");
    }
    details->setPlainText(text);
    layout->addWidget(details);
    QDialogButtonBox buttons(QDialogButtonBox::Close);
    buttons.button(QDialogButtonBox::Close)->setText(QStringLiteral("Закрыть"));
    connect(&buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    layout->addWidget(&buttons);
    dialog.exec();
}
void MainWindow::change_request(const QString& action) {
    if (!ensure_login()) {
        return;
    }
    const int id = selected_id();
    if (id == 0) {
        QMessageBox::information(this, QStringLiteral("Заявка"), QStringLiteral("Выберите строку в таблице"));
        return;
    }
    try {
        bool ok = false;
        if (action == QStringLiteral("Назначить мастера")) {
            const auto masters_path = QFileDialog::getOpenFileName(
                this, QStringLiteral("Справочник мастеров"), {}, QStringLiteral("CSV (*.csv)"));
            if (masters_path.isEmpty()) {
                return;
            }
            const auto masters = dispatch::load_masters(masters_path.toStdString());
            const auto* suggested =
                dispatch::DispatcherPolicy{}.choose(*registry_.find(id), masters, registry_);
            QStringList names;
            int current = 0;
            for (const auto& master : masters) {
                if (&master == suggested) {
                    current = static_cast<int>(names.size());
                }
                names.append(QString::fromStdString(master.name));
            }
            if (names.isEmpty()) {
                throw std::invalid_argument("справочник мастеров пуст");
            }
            const auto name = QInputDialog::getItem(
                this, QStringLiteral("Назначение мастера"),
                QStringLiteral("Рекомендован свободный специалист; можно выбрать другого мастера"), names,
                current, false, &ok);
            if (!ok) {
                return;
            }
            workspace_.assign(id, name, now());
        } else if (action == QStringLiteral("Выполнена")) {
            const auto reporter =
                QInputDialog::getText(this, QStringLiteral("Подтверждение выполнения"),
                                      QStringLiteral("Мастер, сообщивший о выполнении"), QLineEdit::Normal,
                                      QString::fromStdString(registry_.find(id)->master), &ok);
            if (!ok) {
                return;
            }
            workspace_.complete(id, reporter, now());
        } else if (action == QStringLiteral("Закрыть")) {
            const auto answer = question(
                this, QStringLiteral("Закрытие заявки"),
                QStringLiteral(
                    "Жилец подтвердил выполнение?\n«Нет» — закрыть по истечении двух суток без жалоб."),
                QMessageBox::Yes | QMessageBox::No | QMessageBox::Cancel);
            if (answer == QMessageBox::Cancel) {
                return;
            }
            workspace_.close(id, answer == QMessageBox::Yes, now());
        } else {
            if (question(this, QStringLiteral("Отмена"), QStringLiteral("Отменить выбранную заявку?")) !=
                QMessageBox::Yes) {
                return;
            }
            workspace_.cancel(id, now());
        }
        model_->set_registry(dispatch::Registry{});
        registry_ = workspace_.registry();
        refresh_table();
    } catch (const std::exception& exception) {
        error(this, exception);
    }
}
void MainWindow::edit_calendar() {
    if (!ensure_login()) {
        return;
    }
    QDialog dialog(this);
    dialog.setWindowTitle(QStringLiteral("Производственный календарь"));
    dialog.resize(560, 500);
    auto* form = new QFormLayout(&dialog);
    QPlainTextEdit holidays;
    QPlainTextEdit working;
    QStringList dates;
    for (const auto& date : workspace_.calendar().holidays) {
        dates.append(QString::fromStdString(date));
    }
    holidays.setPlainText(dates.join('\n'));
    dates.clear();
    for (const auto& date : workspace_.calendar().working_days) {
        dates.append(QString::fromStdString(date));
    }
    working.setPlainText(dates.join('\n'));
    form->addRow(new QLabel(QStringLiteral(
        "Даты ГГГГ-ММ-ДД, по одной в строке.\nСуббота и воскресенье исключаются автоматически.")));
    form->addRow(QStringLiteral("Праздники и перенесённые выходные"), &holidays);
    form->addRow(QStringLiteral("Рабочие субботы и воскресенья"), &working);
    QDialogButtonBox buttons(QDialogButtonBox::Save | QDialogButtonBox::Cancel);
    buttons.button(QDialogButtonBox::Save)->setText(QStringLiteral("Сохранить"));
    buttons.button(QDialogButtonBox::Cancel)->setText(QStringLiteral("Отмена"));
    form->addRow(&buttons);
    connect(&buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(&buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    if (dialog.exec() != QDialog::Accepted) {
        return;
    }
    try {
        dispatch::WorkCalendar calendar;
        for (const auto& date : holidays.toPlainText().split('\n', Qt::SkipEmptyParts)) {
            calendar.holidays.insert(date.trimmed().toStdString());
        }
        for (const auto& date : working.toPlainText().split('\n', Qt::SkipEmptyParts)) {
            calendar.working_days.insert(date.trimmed().toStdString());
        }
        workspace_.set_calendar(calendar);
        model_->set_calendar(calendar);
    } catch (const std::exception& exception) {
        error(this, exception);
    }
}
void MainWindow::show_report() {
    if (path_.isEmpty()) {
        return;
    }
    QDialog dialog(this);
    dialog.setWindowTitle(QStringLiteral("Отчёт за период"));
    dialog.resize(900, 650);
    auto* layout = new QVBoxLayout(&dialog);
    auto* form = new QFormLayout;
    QComboBox period;
    period.addItems({QStringLiteral("Неделя"), QStringLiteral("Месяц"), QStringLiteral("Квартал"),
                     QStringLiteral("Произвольный период")});
    QDate reference;
    for (const auto& request : registry_.all()) {
        const auto day = QDate::fromString(QString::fromStdString(request.created.substr(0, 10)),
                                           QStringLiteral("yyyy-MM-dd"));
        if (!reference.isValid() || day > reference) {
            reference = day;
        }
    }
    if (!reference.isValid()) {
        reference = QDate::currentDate();
    }
    QDateEdit from(reference);
    QDateEdit to(reference);
    from.setCalendarPopup(true);
    to.setCalendarPopup(true);
    from.setDisplayFormat(QStringLiteral("dd.MM.yyyy"));
    to.setDisplayFormat(QStringLiteral("dd.MM.yyyy"));
    form->addRow(QStringLiteral("Период"), &period);
    form->addRow(QStringLiteral("С"), &from);
    form->addRow(QStringLiteral("По"), &to);
    layout->addLayout(form);
    auto* table = new QTableWidget(&dialog);
    table->setColumnCount(4);
    table->setHorizontalHeaderLabels({QStringLiteral("Вид работ / мастер"), QStringLiteral("Всего / закрыто"),
                                      QStringLiteral("В срок"), QStringLiteral("Просрочено")});
    table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    layout->addWidget(table);
    auto* chart = new DayChart(&dialog);
    layout->addWidget(chart);
    dispatch::PeriodReport report;
    auto rebuild = [&] {
        try {
            report = dispatch::make_report(registry_,
                                           from.date().toString(QStringLiteral("yyyy-MM-dd")).toStdString(),
                                           to.date().toString(QStringLiteral("yyyy-MM-dd")).toStdString(),
                                           now().toStdString(), workspace_.calendar());
            table->setRowCount(static_cast<int>(report.kinds.size() + report.masters.size() + 1));
            int row = 0;
            auto add = [&](const QString& name, int count, int on_time, int late) {
                const QStringList values{name, QString::number(count), QString::number(on_time),
                                         QString::number(late)};
                for (int col = 0; col < 4; ++col) {
                    table->setItem(row, col, new QTableWidgetItem(values[col]));
                }
                ++row;
            };
            for (const auto& [kind, counts] : report.kinds) {
                add(QString::fromStdString(kind), counts.total, counts.on_time, counts.late);
            }
            add(QStringLiteral("Итого"), report.totals.total, report.totals.on_time, report.totals.late);
            for (const auto& [master, count] : report.masters) {
                add(QString::fromStdString(master), count, 0, 0);
            }
            chart->set_days(report.days);
        } catch (const std::exception& exception) {
            error(&dialog, exception);
        }
    };
    auto choose_period = [&](int index) {
        const auto day = to.date();
        const QSignalBlocker block_from(&from);
        const QSignalBlocker block_to(&to);
        if (index == 0) {
            from.setDate(day.addDays(1 - day.dayOfWeek()));
            to.setDate(from.date().addDays(6));
        }
        if (index == 1) {
            from.setDate(QDate(day.year(), day.month(), 1));
            to.setDate(QDate(day.year(), day.month(), day.daysInMonth()));
        }
        if (index == 2) {
            from.setDate(QDate(day.year(), ((day.month() - 1) / 3) * 3 + 1, 1));
            to.setDate(from.date().addMonths(3).addDays(-1));
        }
        rebuild();
    };
    connect(&period, &QComboBox::currentIndexChanged, &dialog, choose_period);
    connect(&from, &QDateEdit::dateChanged, &dialog, [&] { rebuild(); });
    connect(&to, &QDateEdit::dateChanged, &dialog, [&] { choose_period(period.currentIndex()); });
    QDialogButtonBox buttons(QDialogButtonBox::Close);
    buttons.button(QDialogButtonBox::Close)->setText(QStringLiteral("Закрыть"));
    auto* save = buttons.addButton(QStringLiteral("Сохранить в Excel…"), QDialogButtonBox::ActionRole);
    connect(save, &QPushButton::clicked, &dialog, [&] {
        try {
            report = dispatch::make_report(registry_,
                                           from.date().toString(QStringLiteral("yyyy-MM-dd")).toStdString(),
                                           to.date().toString(QStringLiteral("yyyy-MM-dd")).toStdString(),
                                           now().toStdString(), workspace_.calendar());
            const auto path =
                QFileDialog::getSaveFileName(&dialog, QStringLiteral("Отчёт Excel"),
                                             QStringLiteral("Отчёт.xlsx"), QStringLiteral("Excel (*.xlsx)"));
            if (!path.isEmpty()) {
                export_report(report, path);
            }
        } catch (const std::exception& exception) {
            error(&dialog, exception);
        }
    });
    connect(&buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    layout->addWidget(&buttons);
    period.setCurrentIndex(1);
    choose_period(1);
    dialog.exec();
}
