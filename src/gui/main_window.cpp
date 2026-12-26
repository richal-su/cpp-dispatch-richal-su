#include "main_window.hpp"
#include "new_request_dialog.hpp"

#include "dispatch/queue.hpp"
#include "dispatch/registry.hpp"
#include "dispatch/store.hpp"

#include <QColor>
#include <QAction>
#include <QDateTime>
#include <QFileInfo>
#include <QHeaderView>
#include <QLabel>
#include <QMenu>
#include <QMenuBar>
#include <QStatusBar>
#include <QStringList>
#include <QTableWidget>

#include <algorithm>
#include <sstream>
#include <utility>

MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent), table_(new QTableWidget(this)), summary_(new QLabel(this)) {
  setWindowTitle(QStringLiteral("Диспетчер"));
  resize(1150, 650);

  table_->setObjectName(QStringLiteral("requestsTable"));
  table_->setColumnCount(7);
  table_->setHorizontalHeaderLabels({QStringLiteral("№"), QStringLiteral("Создана"),
                                     QStringLiteral("Срочность"), QStringLiteral("Вид работ"),
                                     QStringLiteral("Состояние"), QStringLiteral("Адрес"),
                                     QStringLiteral("Мастер")});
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

  auto* requests_menu = menuBar()->addMenu(QStringLiteral("Заявки"));
  auto* action = requests_menu->addAction(QStringLiteral("Новая заявка"));
  action->setObjectName(QStringLiteral("newRequestAction"));
  action->setShortcut(QKeySequence::New);
  connect(action, &QAction::triggered, this, [this] {
    if (path_.isEmpty()) {
      summary_->setText(QStringLiteral("файл не открыт"));
      return;
    }
    NewRequestDialog dialog(this);
    if (dialog.exec() == QDialog::Accepted) {
      add_request(dialog.draft(),
                  QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd HH:mm")));
    }
  });
}

bool MainWindow::open_file(const QString& path) {
  table_->setRowCount(0);
  path_.clear();
  registry_ = {};
  file_errors_ = 0;
  setWindowTitle(QStringLiteral("Диспетчер"));
  try {
    std::ostringstream errors;
    dispatch::ReadStats stats;
    registry_ = dispatch::Registry(dispatch::load_requests(path.toStdString(), errors, &stats));
    path_ = QFileInfo(path).absoluteFilePath();
    file_errors_ = stats.errors;
    refresh_table();
    setWindowTitle(QStringLiteral("Диспетчер — %1").arg(QFileInfo(path).fileName()));
    return true;
  } catch (const dispatch::FileError& error) {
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
    auto updated = registry_;
    updated.add(draft, now.toStdString());
    updated.save(path_.toStdString());
    registry_ = std::move(updated);
    refresh_table();
    return true;
  } catch (const dispatch::ParseError& error) {
    summary_->setText(QString::fromStdString(error.what()));
  } catch (const dispatch::FileError& error) {
    summary_->setText(QString::fromStdString(error.what()));
  }
  return false;
}

void MainWindow::refresh_table() {
  const auto requests = dispatch::display_order(registry_);
  const auto open_count = std::count_if(requests.begin(), requests.end(), dispatch::is_open);
  table_->setRowCount(static_cast<int>(requests.size()));

  int row = 0;
  for (const dispatch::Request& request : requests) {
    const QString master = QString::fromStdString(request.master);
    const QStringList values = {
        QString::number(request.id), QString::fromStdString(request.created),
        QString::fromStdString(request.priority), QString::fromStdString(request.kind),
        QString::fromStdString(request.state),
        QString::fromStdString(request.house) + QStringLiteral(", кв. ") + QString::number(request.flat),
        master.trimmed().isEmpty() ? QStringLiteral("—") : master};
    const bool emergency = dispatch::is_open_emergency(request);
    for (int column = 0; column < values.size(); ++column) {
      auto* item = new QTableWidgetItem(values[column]);
      if (emergency) {
        item->setBackground(QColor(255, 220, 220));
        item->setForeground(QColor(30, 30, 30));
      }
      table_->setItem(row, column, item);
    }
    ++row;
  }

  summary_->setText(QStringLiteral("заявок: %1, открытых: %2, ошибок в файле: %3")
                        .arg(static_cast<qulonglong>(requests.size()))
                        .arg(static_cast<qlonglong>(open_count))
                        .arg(static_cast<qulonglong>(file_errors_)));
}
