#pragma once
#include <QJsonArray>
#include <QJsonObject>
#include <QString>

#include "dispatch/calendar.hpp"
#include "dispatch/registry.hpp"
// Операции пользовательского приложения: аутентификация, права и журнал.
class Workspace {
public:
    bool open(const QString& path);
    void create_account(const QString& login, const QString& password, const QString& name, bool dispatcher);
    bool login(const QString& login, const QString& password);
    void logout();
    bool has_accounts() const;
    bool is_dispatcher() const;
    QString actor() const;
    const dispatch::Registry& registry() const;
    const dispatch::WorkCalendar& calendar() const;
    void set_calendar(const dispatch::WorkCalendar& calendar);
    int add(const dispatch::Request& draft, const QString& now);
    void assign(int id, const QString& master, const QString& now);
    void complete(int id, const QString& reporter, const QString& now);
    void close(int id, bool resident_confirmed, const QString& now);
    void cancel(int id, const QString& now);
    QJsonArray history(int id) const;
    QString path() const;

private:
    void require_dispatcher() const;
    void commit(dispatch::Registry updated, int id, const QString& action, const QString& now,
                const QString& detail = {});
    QString path_;
    dispatch::Registry registry_;
    dispatch::WorkCalendar calendar_ = dispatch::WorkCalendar::russia_2026();
    QJsonArray accounts_;
    QJsonArray events_;
    QJsonObject user_;
    QJsonObject journal_;
};
