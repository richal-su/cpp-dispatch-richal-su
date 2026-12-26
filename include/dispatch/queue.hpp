/** @file
 * @brief Публичный интерфейс модуля queue.
 */
#pragma once

#include <compare>
#include <vector>

#include "dispatch/registry.hpp"

namespace dispatch {

/** @brief Проверяет, открыта ли заявка.
 * @param request Заявка.
 * @return true для новой или назначенной заявки.
 */
bool is_open(const Request& request);
/** @brief Проверяет, открыта ли аварийная заявка.
 * @param request Заявка.
 * @return true для открытой аварийной заявки.
 */
bool is_open_emergency(const Request& request);

// Срочность, дата создания, затем номер заявки — в порядке возрастания.
/** @brief Сравнивает заявки по срочности, дате и номеру.
 * @param a Первая заявка.
 * @param b Вторая заявка.
 * @return Порядок заявок.
 */
std::strong_ordering compare_urgency(const Request& a, const Request& b);
/** @brief Строит очередь открытых заявок.
 * @param registry Реестр заявок.
 * @return Заявки в порядке очереди.
 */
std::vector<Request> open_queue(const Registry& registry);

// Открытые в порядке очереди, затем остальные по номеру.
/** @brief Упорядочивает открытые и остальные заявки.
 * @param registry Реестр заявок.
 * @return Заявки для отображения.
 */
std::vector<Request> display_order(const Registry& registry);

}  // namespace dispatch
