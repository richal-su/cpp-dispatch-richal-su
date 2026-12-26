/** @file
 * @brief Публичный интерфейс модуля registry.
 */
#pragma once

#include <cstddef>
#include <iosfwd>
#include <stdexcept>
#include <string>
#include <vector>

#include "dispatch/request.hpp"

namespace dispatch {

/** @brief Заявка не найдена. */
class NotFound : public std::out_of_range {
    using std::out_of_range::out_of_range;
};

/** @brief Недопустимый переход состояния. */
class TransitionError : public std::logic_error {
    using std::logic_error::logic_error;
};

/** @brief Реестр заявок и допустимые операции. */
class Registry {
public:
    Registry() = default;
    /** @brief Создаёт реестр и проверяет уникальность номеров.
     * @param requests Заявки реестра.
     * @throws std::invalid_argument При повторном номере.
     */
    explicit Registry(std::vector<Request> requests);
    /** @brief Загружает реестр из файла.
     * @param errors Поток ошибок строк.
     * @param path Путь к файлу.
     * @return Загруженный реестр.
     * @throws FileError При ошибке файла.
     */
    static Registry load(const std::string& path, std::ostream& errors);

    /** @brief Атомарно сохраняет заявки в CSV.
     * @param path Путь к файлу.
     * @throws FileError При ошибке записи или замены.
     */
    void save(const std::string& path) const;
    /** @brief Сохраняет CSV для Excel, экранируя описание с разделителями и кавычками.
     * @param path Путь к файлу.
     * @throws FileError При ошибке записи.
     */
    void save_excel(const std::string& path) const;
    /** @brief Возвращает заявки для чтения.
     * @return Ссылка на список заявок.
     */
    const std::vector<Request>& all() const;
    /** @brief Ищет заявку по номеру.
     * @param id Номер заявки.
     * @return Указатель на заявку или nullptr.
     */
    const Request* find(int id) const;
    /** @brief Возвращает количество заявок.
     * @return Количество заявок.
     */
    std::size_t size() const;
    /** @brief Проверяет и добавляет новую заявку.
     * @param draft Поля новой заявки.
     * @param now Дата и время регистрации.
     * @return Присвоенный номер.
     * @throws ParseError При неверных полях.
     */
    int add(Request draft, const std::string& now);

    /** @brief Назначает мастера открытой заявке.
     * @param id Номер заявки.
     * @param master Имя мастера.
     * @throws NotFound, TransitionError, std::invalid_argument При ошибке.
     */
    void assign(int id, const std::string& master);
    /** @brief Отмечает назначенную заявку выполненной.
     * @param id Номер заявки.
     * @param when Дата и время выполнения.
     * @throws NotFound, TransitionError, std::invalid_argument При ошибке.
     */
    void complete(int id, const std::string& when);
    /** @brief Закрывает выполненную заявку.
     * @param id Номер заявки.
     * @throws NotFound, TransitionError При ошибке.
     */
    void close(int id);
    /** @brief Отменяет открытую заявку.
     * @param id Номер заявки.
     * @throws NotFound, TransitionError При ошибке.
     */
    void cancel(int id);

private:
    void save_impl(const std::string& path, bool excel) const;
    Request& get(int id);
    std::vector<Request> requests_;
};

}  // namespace dispatch
