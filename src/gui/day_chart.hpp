#pragma once
#include <QWidget>
#include <string>
#include <utility>
#include <vector>
class DayChart : public QWidget {
    Q_OBJECT
public:
    explicit DayChart(QWidget* parent = nullptr);
    void set_days(std::vector<std::pair<std::string, int>> days);
    std::vector<std::pair<std::string, int>> days() const;

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    std::vector<std::pair<std::string, int>> days_;
};
