#pragma once

#include <QMainWindow>

class QLabel;
class QTableWidget;

class MainWindow : public QMainWindow {
  Q_OBJECT

public:
  explicit MainWindow(QWidget* parent = nullptr);
  bool open_file(const QString& path);

private:
  QTableWidget* table_;
  QLabel* summary_;
};
