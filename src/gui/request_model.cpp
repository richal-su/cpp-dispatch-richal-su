#include "request_model.hpp"

#include <QBrush>
#include <QColor>
#include <QDateTime>
#include <algorithm>

#include "dispatch/queue.hpp"
void RequestModel::set_calendar(const dispatch::WorkCalendar& calendar) {
    calendar_ = calendar;
    refresh_deadlines();
}
void RequestModel::set_clock(const QString& now) {
    now_ = now;
    refresh_deadlines();
}
void RequestModel::refresh_deadlines() {
    if (rowCount() > 0) {
        emit dataChanged(index(0, 0), index(rowCount() - 1, columnCount() - 1));
    }
}

RequestModel::RequestModel(QObject* parent) : QAbstractTableModel(parent) {}
void RequestModel::set_registry(const dispatch::Registry& registry) {
    beginResetModel();
    rows_.clear();
    for (const auto& request : registry.all()) {
        rows_.push_back(&request);
    }
    std::sort(rows_.begin(), rows_.end(), [](const auto* a, const auto* b) {
        const bool open_a = dispatch::is_open(*a);
        const bool open_b = dispatch::is_open(*b);
        if (open_a != open_b) {
            return open_a;
        }
        return open_a ? dispatch::compare_urgency(*a, *b) < 0 : a->id < b->id;
    });
    endResetModel();
}
int RequestModel::rowCount(const QModelIndex& parent) const {
    return parent.isValid() ? 0 : static_cast<int>(rows_.size());
}
int RequestModel::columnCount(const QModelIndex& parent) const { return parent.isValid() ? 0 : 7; }
const dispatch::Request& RequestModel::request(int row) const {
    return *rows_.at(static_cast<std::size_t>(row));
}
QVariant RequestModel::data(const QModelIndex& index, int role) const {
    if (!index.isValid() || index.row() < 0 || index.row() >= rowCount() || index.column() < 0 ||
        index.column() >= columnCount()) {
        return {};
    }
    const auto& r = request(index.row());
    const auto now =
        (now_.isEmpty() ? QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd HH:mm")) : now_)
            .toStdString();
    const bool soon = dispatch::due_soon(r, now, calendar_);
    const bool late = dispatch::overdue_at(r, now, calendar_);
    if (role == Qt::ForegroundRole && (soon || (late && dispatch::is_open(r)))) {
        return QBrush(QColor(30, 30, 30));
    }
    if (role == Qt::ToolTipRole) {
        return QStringLiteral("Телефон: %1\nСрок: %2\n%3")
            .arg(QString::fromStdString(r.phone),
                 QString::fromStdString(dispatch::deadline(r.created, r.priority, calendar_)),
                 late   ? QStringLiteral("Просрочена")
                 : soon ? QStringLiteral("До срока меньше 15 минут")
                        : QStringLiteral("В пределах срока"));
    }
    if (role == Qt::BackgroundRole && soon) {
        return QBrush(QColor(255, 235, 155));
    }
    if (role == Qt::BackgroundRole && late && dispatch::is_open(r) && !dispatch::is_open_emergency(r)) {
        return QBrush(QColor(255, 205, 190));
    }
    if (dispatch::is_open_emergency(r)) {
        if (role == Qt::BackgroundRole) {
            return QBrush(QColor(255, 220, 220));
        }
        if (role == Qt::ForegroundRole) {
            return QBrush(QColor(30, 30, 30));
        }
    }
    if (role != Qt::DisplayRole) {
        return {};
    }
    switch (index.column()) {
        case 0:
            return r.id;
        case 1:
            return QString::fromStdString(r.created);
        case 2:
            return QString::fromStdString(r.priority);
        case 3:
            return QString::fromStdString(r.kind);
        case 4:
            return QString::fromStdString(r.state);
        case 5:
            return QString::fromStdString(r.house) + QStringLiteral(", кв. ") + QString::number(r.flat);
        case 6:
            return r.master.find_first_not_of(" \t\r\n\f\v") == std::string::npos
                       ? QStringLiteral("—")
                       : QString::fromStdString(r.master);
    }
    return {};
}
QVariant RequestModel::headerData(int section, Qt::Orientation orientation, int role) const {
    if (role != Qt::DisplayRole || orientation != Qt::Horizontal || section < 0 || section >= 7) {
        return {};
    }
    static const QStringList names = {QStringLiteral("№"),         QStringLiteral("Создана"),
                                      QStringLiteral("Срочность"), QStringLiteral("Вид работ"),
                                      QStringLiteral("Состояние"), QStringLiteral("Адрес"),
                                      QStringLiteral("Мастер")};
    return names.at(section);
}
RequestFilter::RequestFilter(QObject* parent) : QSortFilterProxyModel(parent) {}
void RequestFilter::set_search(const QString& text) {
#if QT_VERSION >= QT_VERSION_CHECK(6, 10, 0)
    beginFilterChange();
    search_ = text.trimmed();
    endFilterChange(QSortFilterProxyModel::Direction::Rows);
#else
    search_ = text.trimmed();
    invalidateFilter();
#endif
}
void RequestFilter::set_kind(const QString& kind) {
#if QT_VERSION >= QT_VERSION_CHECK(6, 10, 0)
    beginFilterChange();
    kind_ = kind;
    endFilterChange(QSortFilterProxyModel::Direction::Rows);
#else
    kind_ = kind;
    invalidateFilter();
#endif
}
void RequestFilter::set_state(const QString& state) {
#if QT_VERSION >= QT_VERSION_CHECK(6, 10, 0)
    beginFilterChange();
    state_ = state;
    endFilterChange(QSortFilterProxyModel::Direction::Rows);
#else
    state_ = state;
    invalidateFilter();
#endif
}
bool RequestFilter::filterAcceptsRow(int row, const QModelIndex&) const {
    const auto* model = static_cast<const RequestModel*>(sourceModel());
    const auto& r = model->request(row);
    if (!search_.isEmpty()) {
        bool number = false;
        const int id = search_.toInt(&number);
        number = number && id > 0 && !search_.startsWith('+');
        const QString values = QStringLiteral("%1 %2 %3 %4 %5 %6 %7")
                                   .arg(r.id)
                                   .arg(QString::fromStdString(r.house))
                                   .arg(r.flat)
                                   .arg(QString::fromStdString(r.phone), QString::fromStdString(r.text),
                                        QString::fromStdString(r.state), QString::fromStdString(r.master));
        if (number ? r.id != id : !values.contains(search_, Qt::CaseInsensitive)) {
            return false;
        }
    }
    if (!kind_.isEmpty() && QString::fromStdString(r.kind) != kind_) {
        return false;
    }
    if (state_ == QStringLiteral("открытые")) {
        return dispatch::is_open(r);
    }
    return state_.isEmpty() || QString::fromStdString(r.state) == state_;
}
