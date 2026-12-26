/** @file
 * @brief Публичный интерфейс модуля stats.
 */
#pragma once
#include <string>
#include <utility>
#include <vector>

#include "dispatch/registry.hpp"
namespace dispatch {
/** @brief Подсчитывает заявки по дням создания, включая пустые дни.
 * @param registry Реестр заявок.
 * @return Пары даты и количества.
 */
std::vector<std::pair<std::string, int>> per_day(const Registry& registry);
}  // namespace dispatch
