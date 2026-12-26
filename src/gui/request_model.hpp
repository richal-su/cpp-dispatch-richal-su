#pragma once
#include <QAbstractTableModel>
#include <QSortFilterProxyModel>
#include <vector>

#include "dispatch/calendar.hpp"
#include "dispatch/registry.hpp"

class RequestModel : public QAbstractTableModel {
public:
    explicit RequestModel(QObject* parent = nullptr);
    void set_registry(const dispatch::Registry& registry);
    void set_calendar(const dispatch::WorkCalendar& calendar);
    void set_clock(const QString& now);
    void refresh_deadlines();
    int rowCount(const QModelIndex& parent = {}) const override;
    int columnCount(const QModelIndex& parent = {}) const override;
    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;
    QVariant headerData(int section, Qt::Orientation orientation, int role) const override;
    const dispatch::Request& request(int row) const;

private:
    std::vector<const dispatch::Request*> rows_;
    dispatch::WorkCalendar calendar_ = dispatch::WorkCalendar::russia_2026();
    QString now_;
};

class RequestFilter : public QSortFilterProxyModel {
public:
    explicit RequestFilter(QObject* parent = nullptr);
    void set_kind(const QString& kind);
    void set_state(const QString& state);
    void set_search(const QString& text);

protected:
    bool filterAcceptsRow(int row, const QModelIndex& parent) const override;

private:
    QString kind_;
    QString state_;
    QString search_;
};
