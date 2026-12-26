/** @file
 * @brief Публичный интерфейс модуля masters.
 */
#pragma once

#include <iosfwd>
#include <memory>
#include <string>
#include <vector>

#include "dispatch/registry.hpp"

namespace dispatch {

/** @brief Мастер и его специальность. */
struct Master {
    std::string name;       ///< Имя мастера.
    std::string specialty;  ///< Специальность мастера.
};

/** @brief Читает файл мастеров из потока.
 * @param in Входной поток.
 * @return Список мастеров.
 * @throws ParseError При неверном содержимом.
 */
std::vector<Master> read_masters(std::istream& in);
/** @brief Открывает и читает файл мастеров.
 * @param path Путь к файлу.
 * @return Список мастеров.
 * @throws FileError При ошибке открытия; ParseError При ошибке формата.
 */
std::vector<Master> load_masters(const std::string& path);

/** @brief Подсчитывает назначенные мастеру заявки.
 * @param master Имя мастера.
 * @param registry Реестр заявок.
 * @return Количество заявок.
 */
int workload(const Registry& registry, const std::string& master);

/** @brief Интерфейс правила выбора мастера. */
class AssignPolicy {
public:
    virtual ~AssignPolicy() = default;
    // Возвращает указатель на элемент masters или nullptr, если подходящего нет.
    /** @brief Выбирает мастера по правилу.
     * @param request Заявка.
     * @param masters Список мастеров.
     * @param registry Реестр заявок.
     * @return Указатель на элемент masters или nullptr.
     */
    virtual const Master* choose(const Request& request, const std::vector<Master>& masters,
                                 const Registry& registry) const = 0;
};

/** @brief Выбор по специальности и загрузке. */
class SpecialtyPolicy : public AssignPolicy {
public:
    /** @brief Выбирает мастера по правилу.
     * @param request Заявка.
     * @param masters Список мастеров.
     * @param registry Реестр заявок.
     * @return Указатель на элемент masters или nullptr.
     */
    const Master* choose(const Request& request, const std::vector<Master>& masters,
                         const Registry& registry) const override;
};

/** @brief Выбор по наименьшей загрузке. */
class LeastLoadedPolicy : public AssignPolicy {
public:
    /** @brief Выбирает мастера по правилу.
     * @param request Заявка.
     * @param masters Список мастеров.
     * @param registry Реестр заявок.
     * @return Указатель на элемент masters или nullptr.
     */
    const Master* choose(const Request& request, const std::vector<Master>& masters,
                         const Registry& registry) const override;
};

/** @brief Назначение по ФТ-03 с резервным выбором среди всех мастеров. */
class DispatcherPolicy : public AssignPolicy {
public:
    /** @brief Выбирает свободного специалиста, универсала или наименее загруженного мастера.
     * @param request Заявка.
     * @param masters Справочник мастеров.
     * @param registry Реестр для расчёта загрузки.
     * @return Выбранный мастер либо nullptr для пустого справочника.
     */
    const Master* choose(const Request& request, const std::vector<Master>& masters,
                         const Registry& registry) const override;
};

/** @brief Создаёт правило назначения.
 * @param name Название правила.
 * @return Правило выбора мастера.
 * @throws std::invalid_argument При неизвестном названии.
 */
std::unique_ptr<AssignPolicy> make_policy(const std::string& name);

}  // namespace dispatch
