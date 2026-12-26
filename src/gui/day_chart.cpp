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
    if (days_.empty()) {
        return;
    }
    int max_count = 0;
    for (const auto& day : days_) {
        max_count = std::max(max_count, day.second);
    }
    if (max_count == 0) {
        return;
    }
    const QRectF plot(40, 12, std::max(1, width() - 52), std::max(1, this->height() - 40));
    painter.setPen(palette().text().color());
    painter.drawLine(plot.bottomLeft(), plot.bottomRight());
    painter.drawLine(plot.bottomLeft(), plot.topLeft());
    painter.drawText(QRectF(0, 0, 34, 24), Qt::AlignRight | Qt::AlignVCenter, QString::number(max_count));
    painter.drawText(QRectF(0, plot.bottom() - 12, 34, 24), Qt::AlignRight | Qt::AlignVCenter,
                     QStringLiteral("0"));
    painter.drawText(QRectF(plot.left(), plot.bottom() + 4, plot.width() / 2, 24), Qt::AlignLeft,
                     QString::fromStdString(days_.front().first));
    painter.drawText(QRectF(plot.center().x(), plot.bottom() + 4, plot.width() / 2, 24), Qt::AlignRight,
                     QString::fromStdString(days_.back().first));
    const double width_per_day = plot.width() / static_cast<double>(days_.size());
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(55, 125, 210));
    for (std::size_t i = 0; i < days_.size(); ++i) {
        const double height = plot.height() * days_[i].second / max_count;
        painter.drawRect(QRectF(plot.left() + static_cast<double>(i) * width_per_day + width_per_day * 0.1,
                                plot.bottom() - height, width_per_day * 0.8, height));
    }
}
