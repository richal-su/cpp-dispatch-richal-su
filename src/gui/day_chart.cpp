#include "day_chart.hpp"

#include <QPainter>
#include <algorithm>
#include <utility>
DayChart::DayChart(QWidget* parent) : QWidget(parent) { setMinimumHeight(140); }
void DayChart::set_days(std::vector<std::pair<std::string, int>> days) {
    days_ = std::move(days);
    update();
}
std::vector<std::pair<std::string, int>> DayChart::days() const { return days_; }
void DayChart::paintEvent(QPaintEvent*) {
    QPainter painter(this);
    painter.fillRect(rect(), palette().base());
    if (days_.empty()) return;
    int max_count = 0;
    for (const auto& day : days_) max_count = std::max(max_count, day.second);
    if (max_count == 0) return;
    const double width_per_day = static_cast<double>(width()) / static_cast<double>(days_.size());
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(55, 125, 210));
    for (std::size_t i = 0; i < days_.size(); ++i) {
        const double height = (this->height() - 10.0) * days_[i].second / max_count;
        painter.drawRect(QRectF(static_cast<double>(i) * width_per_day + width_per_day * 0.1,
                                this->height() - height, width_per_day * 0.8, height));
    }
}
