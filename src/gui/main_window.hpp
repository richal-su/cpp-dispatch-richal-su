#pragma once

#include <QMainWindow>

#include "dispatch/registry.hpp"
#include "workspace.hpp"

class QLabel;
class QTableView;
class RequestModel;
class RequestFilter;
class DayChart;

class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(QWidget* parent = nullptr);
    bool open_file(const QString& path);
    bool add_request(const dispatch::Request& draft, const QString& now);

private:
    void refresh_table();
    void install_workflow();
    bool ensure_login();
    void create_account(bool first = false);
    void update_session();
    void show_card();
    void change_request(const QString& action);
    void show_report();
    void edit_calendar();
    int selected_id() const;
    Workspace workspace_;
    QLabel* session_ = nullptr;
    QTableView* table_;
    QLabel* summary_;
    QLabel* shown_;
    RequestModel* model_;
    RequestFilter* filter_;
    DayChart* chart_;
    dispatch::Registry registry_;
    QString path_;
    std::size_t file_errors_ = 0;
};
