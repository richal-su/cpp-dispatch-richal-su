#include "workspace.hpp"

#include <QCryptographicHash>
#include <QDateTime>
#include <QFile>
#include <QJsonDocument>
#include <QLockFile>
#include <QPasswordDigestor>
#include <QRandomGenerator>
#include <QSaveFile>
#include <QTemporaryDir>
#include <sstream>
#include <stdexcept>

#include "dispatch/sla.hpp"
#include "dispatch/store.hpp"
namespace {
void fail(const QString& message) { throw std::runtime_error(message.toStdString()); }
QByteArray read(const QString& path) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        fail(QStringLiteral("Не открыть файл: ") + path);
    }
    return file.readAll();
}
void write(const QString& path, const QByteArray& data) {
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(data) != data.size() || !file.commit()) {
        fail(QStringLiteral("Не сохранить файл: ") + path);
    }
}
QString digest(const QByteArray& data) {
    return QString::fromLatin1(QCryptographicHash::hash(data, QCryptographicHash::Sha256).toHex());
}
QByteArray password_hash(const QString& password, const QByteArray& salt) {
    return QPasswordDigestor::deriveKeyPbkdf2(QCryptographicHash::Sha256, password.toUtf8(), salt, 120000,
                                              32);
}
QJsonObject object_file(const QString& path) {
    QJsonParseError error;
    const auto doc = QJsonDocument::fromJson(read(path), &error);
    if (error.error != QJsonParseError::NoError || !doc.isObject()) {
        fail(QStringLiteral("Повреждён файл: ") + path);
    }
    return doc.object();
}
}  // namespace
bool Workspace::open(const QString& path) {
    path_ = path;
    logout();
    accounts_ = {};
    events_ = {};
    journal_ = {};
    calendar_ = dispatch::WorkCalendar::russia_2026();
    if (QFile::exists(path_ + QStringLiteral(".users.json"))) {
        accounts_ = object_file(path_ + QStringLiteral(".users.json")).value("users").toArray();
    }
    if (QFile::exists(path_ + QStringLiteral(".calendar.json"))) {
        const auto config = object_file(path_ + QStringLiteral(".calendar.json"));
        calendar_.holidays.clear();
        for (const auto& date : config.value("holidays").toArray()) {
            calendar_.holidays.insert(date.toString().toStdString());
        }
        for (const auto& date : config.value("working_days").toArray()) {
            calendar_.working_days.insert(date.toString().toStdString());
        }
    }
    if (QFile::exists(path_ + QStringLiteral(".audit.json"))) {
        journal_ = object_file(path_ + QStringLiteral(".audit.json"));
        events_ = journal_.value("events").toArray();
        const auto actual = digest(read(path_));
        if (actual != journal_.value("sha256").toString()) {
            if (actual != journal_.value("previous_sha256").toString()) {
                fail(QStringLiteral(
                    "Файл заявок изменён вне программы. Откройте резервную копию вместе с журналом."));
            }
            const auto snapshot = QByteArray::fromBase64(journal_.value("snapshot").toString().toLatin1());
            if (digest(snapshot) != journal_.value("sha256").toString()) {
                fail(QStringLiteral("Повреждён журнал операций"));
            }
            write(path_, snapshot);
        }
    }
    std::ostringstream errors;
    auto loaded = dispatch::Registry::load(path_.toStdString(), errors);
    if (!errors.str().empty()) {
        fail(QString::fromStdString(errors.str()));
    }
    registry_ = std::move(loaded);
    return true;
}
void Workspace::require_dispatcher() const {
    if (!is_dispatcher()) {
        fail(QStringLiteral("Операция доступна только диспетчеру. Выполните вход."));
    }
}
void Workspace::create_account(const QString& login_name, const QString& password, const QString& name,
                               bool dispatcher) {
    if (path_.isEmpty()) {
        fail(QStringLiteral("Сначала откройте файл заявок"));
    }
    if (!accounts_.isEmpty()) {
        require_dispatcher();
    }
    if (login_name.trimmed().isEmpty() || name.trimmed().isEmpty() || password.size() < 8) {
        fail(QStringLiteral("Нужны логин, имя и пароль не короче 8 символов"));
    }
    if (accounts_.isEmpty() && !dispatcher) {
        fail(QStringLiteral("Первая учётная запись — диспетчер"));
    }
    for (const auto& value : accounts_) {
        if (value.toObject().value("login").toString() == login_name.trimmed()) {
            fail(QStringLiteral("Логин уже занят"));
        }
    }
    QByteArray salt(32, '\0');
    for (auto& byte : salt) {
        byte = static_cast<char>(QRandomGenerator::system()->generate() & 0xFFU);
    }
    QJsonObject account{{"login", login_name.trimmed()},
                        {"name", name.trimmed()},
                        {"dispatcher", dispatcher},
                        {"salt", QString::fromLatin1(salt.toBase64())},
                        {"hash", QString::fromLatin1(password_hash(password, salt).toBase64())}};
    auto next = accounts_;
    next.append(account);
    write(path_ + QStringLiteral(".users.json"), QJsonDocument(QJsonObject{{"users", next}}).toJson());
    if (journal_.isEmpty()) {
        const auto snapshot = read(path_);
        journal_ = QJsonObject{{"sha256", digest(snapshot)},
                               {"previous_sha256", digest(snapshot)},
                               {"snapshot", QString::fromLatin1(snapshot.toBase64())},
                               {"events", events_}};
        write(path_ + QStringLiteral(".audit.json"), QJsonDocument(journal_).toJson());
    }
    accounts_ = next;
}
bool Workspace::login(const QString& login_name, const QString& password) {
    logout();
    for (const auto& value : accounts_) {
        const auto account = value.toObject();
        if (account.value("login").toString() != login_name.trimmed()) {
            continue;
        }
        const auto salt = QByteArray::fromBase64(account.value("salt").toString().toLatin1());
        if (QString::fromLatin1(password_hash(password, salt).toBase64()) !=
            account.value("hash").toString()) {
            return false;
        }
        user_ = account;
        return true;
    }
    return false;
}
void Workspace::logout() { user_ = {}; }
bool Workspace::has_accounts() const { return !accounts_.isEmpty(); }
bool Workspace::is_dispatcher() const { return user_.value("dispatcher").toBool(); }
QString Workspace::actor() const { return user_.value("name").toString(); }
const dispatch::Registry& Workspace::registry() const { return registry_; }
const dispatch::WorkCalendar& Workspace::calendar() const { return calendar_; }
QString Workspace::path() const { return path_; }
void Workspace::set_calendar(const dispatch::WorkCalendar& calendar) {
    require_dispatcher();
    for (const auto& date : calendar.holidays) {
        static_cast<void>(calendar.is_working(date));
    }
    for (const auto& date : calendar.working_days) {
        static_cast<void>(calendar.is_working(date));
    }
    QJsonArray holidays;
    QJsonArray working;
    for (const auto& date : calendar.holidays) {
        holidays.append(QString::fromStdString(date));
    }
    for (const auto& date : calendar.working_days) {
        working.append(QString::fromStdString(date));
    }
    write(path_ + QStringLiteral(".calendar.json"),
          QJsonDocument(QJsonObject{{"holidays", holidays}, {"working_days", working}}).toJson());
    calendar_ = calendar;
}
void Workspace::commit(dispatch::Registry updated, int id, const QString& action, const QString& now,
                       const QString& detail) {
    require_dispatcher();
    const auto time = now.toStdString();
    static_cast<void>(dispatch::minutes_between(time, time));
    if (!events_.isEmpty() && now < events_.last().toObject().value("when").toString()) {
        fail(QStringLiteral("Нельзя записать действие задним числом"));
    }
    const auto* after = updated.find(id);
    if (!after || time < after->created) {
        fail(QStringLiteral("Дата действия раньше регистрации заявки"));
    }
    QLockFile lock(path_ + QStringLiteral(".lock"));
    if (!lock.tryLock(0)) {
        fail(QStringLiteral("Файл занят другим экземпляром программы"));
    }
    const auto previous = read(path_);
    if (!journal_.isEmpty() && digest(previous) != journal_.value("sha256").toString()) {
        fail(QStringLiteral("Файл изменился после открытия. Откройте его повторно."));
    }
    QTemporaryDir directory;
    if (!directory.isValid()) {
        fail(QStringLiteral("Нет временной папки для сохранения"));
    }
    const auto temporary = directory.filePath(QStringLiteral("requests.csv"));
    updated.save_excel(temporary.toStdString());
    const auto snapshot = read(temporary);
    auto events = events_;
    const auto* before = registry_.find(id);
    events.append(QJsonObject{{"id", id},
                              {"when", now},
                              {"who", actor()},
                              {"action", action},
                              {"detail", detail},
                              {"before", before ? QString::fromStdString(before->state) : QString()},
                              {"after", QString::fromStdString(after->state)},
                              {"master", QString::fromStdString(after->master)}});
    QJsonObject next{{"sha256", digest(snapshot)},
                     {"previous_sha256", digest(previous)},
                     {"snapshot", QString::fromLatin1(snapshot.toBase64())},
                     {"events", events}};
    // Сначала журнал с новой копией: после прерывания open завершит замену CSV.
    write(path_ + QStringLiteral(".audit.json"), QJsonDocument(next).toJson());
    try {
        write(path_, snapshot);
    } catch (const std::exception&) {
        // QSaveFile оставил прежний CSV: возвращаем согласованный прежний журнал.
        write(path_ + QStringLiteral(".audit.json"), QJsonDocument(journal_).toJson());
        throw;
    }
    journal_ = next;
    events_ = events;
    registry_ = std::move(updated);
}
int Workspace::add(const dispatch::Request& draft, const QString& now) {
    require_dispatcher();
    auto updated = registry_;
    const int id = updated.add(draft, now.toStdString());
    commit(std::move(updated), id, QStringLiteral("Регистрация"), now);
    return id;
}
void Workspace::assign(int id, const QString& master, const QString& now) {
    require_dispatcher();
    if (master.contains(';') || master.contains('\n') || master.contains('\r')) {
        fail(QStringLiteral("Недопустимое имя мастера"));
    }
    auto updated = registry_;
    updated.assign(id, master.toStdString());
    commit(std::move(updated), id, QStringLiteral("Назначение мастера"), now, master);
}
void Workspace::complete(int id, const QString& reporter, const QString& now) {
    require_dispatcher();
    if (reporter.trimmed().isEmpty()) {
        fail(QStringLiteral("Укажите мастера, сообщившего о выполнении"));
    }
    auto updated = registry_;
    updated.complete(id, now.toStdString());
    commit(std::move(updated), id, QStringLiteral("Выполнение со слов мастера"), now, reporter.trimmed());
}
void Workspace::close(int id, bool resident_confirmed, const QString& now) {
    require_dispatcher();
    const auto* request = registry_.find(id);
    if (!request) {
        throw dispatch::NotFound("заявка не найдена");
    }
    if (!resident_confirmed &&
        (request->done.empty() || dispatch::minutes_between(request->done, now.toStdString()) < 48 * 60)) {
        fail(QStringLiteral("Нужно подтверждение жильца либо двое суток после выполнения без жалоб"));
    }
    auto updated = registry_;
    updated.close(id);
    commit(std::move(updated), id, QStringLiteral("Закрытие"), now,
           resident_confirmed ? QStringLiteral("Жилец подтвердил") : QStringLiteral("Двое суток без жалоб"));
}
void Workspace::cancel(int id, const QString& now) {
    require_dispatcher();
    auto updated = registry_;
    updated.cancel(id);
    commit(std::move(updated), id, QStringLiteral("Отмена"), now);
}
QJsonArray Workspace::history(int id) const {
    QJsonArray result;
    for (const auto& value : events_) {
        if (value.toObject().value("id").toInt() == id) {
            result.append(value);
        }
    }
    return result;
}
