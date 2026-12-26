#pragma once

#include <QMainWindow>
#include "dispatch/registry.hpp"

class QLabel;
class QTableWidget;

class MainWindow : public QMainWindow {
  Q_OBJECT

public:
  explicit MainWindow(QWidget* parent = nullptr);
  bool open_file(const QString& path);
  bool add_request(const dispatch::Request& draft, const QString& now);

private:
  void refresh_table();
  QTableWidget* table_;
  QLabel* summary_;
  dispatch::Registry registry_;
  QString path_;
  std::size_t file_errors_ = 0;
};
