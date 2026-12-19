#pragma once

#include "dispatch/registry.hpp"

#include <compare>
#include <vector>

namespace dispatch {

bool is_open(const Request& request);
bool is_open_emergency(const Request& request);

// Срочность, дата создания, затем номер заявки — в порядке возрастания.
std::strong_ordering compare_urgency(const Request& a, const Request& b);
std::vector<Request> open_queue(const Registry& registry);

// Открытые в порядке очереди, затем остальные по номеру.
std::vector<Request> display_order(const Registry& registry);

}  // namespace dispatch
