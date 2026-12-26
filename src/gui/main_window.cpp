#include "main_window.hpp"

#include "dispatch/queue.hpp"
#include "dispatch/registry.hpp"
#include "dispatch/store.hpp"

#include <QColor>
#include <QFileInfo>
#include <QHeaderView>
#include <QLabel>
#include <QStatusBar>
#include <QStringList>
#include <QTableWidget>

#include <algorithm>
#include <sstream>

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
}

bool MainWindow::open_file(const QString& path) {
  table_->setRowCount(0);
  setWindowTitle(QStringLiteral("Диспетчер"));
  try {
    std::ostringstream errors;
    dispatch::ReadStats stats;
    const dispatch::Registry registry(dispatch::load_requests(path.toStdString(), errors, &stats));
    const auto requests = dispatch::display_order(registry);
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
                          .arg(static_cast<qulonglong>(stats.errors)));
    setWindowTitle(QStringLiteral("Диспетчер — %1").arg(QFileInfo(path).fileName()));
    return true;
  } catch (const dispatch::FileError& error) {
    summary_->setText(QString::fromStdString(error.what()));
    return false;
  }
}
