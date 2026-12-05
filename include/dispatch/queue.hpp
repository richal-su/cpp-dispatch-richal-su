#pragma once

#include "dispatch/registry.hpp"

#include <compare>
#include <vector>

namespace dispatch {

// Срочность, дата создания, затем номер заявки — в порядке возрастания.
std::strong_ordering compare_urgency(const Request& a, const Request& b);
std::vector<Request> open_queue(const Registry& registry);

}  // namespace dispatch
