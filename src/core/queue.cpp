#include "dispatch/queue.hpp"
#include "validation.hpp"

#include <algorithm>

namespace dispatch {

std::strong_ordering compare_urgency(const Request& a, const Request& b) {
  const auto priority_a = std::find(detail::kPriorities.begin(), detail::kPriorities.end(), a.priority);
  const auto priority_b = std::find(detail::kPriorities.begin(), detail::kPriorities.end(), b.priority);
  if (const auto order = priority_a <=> priority_b; order != 0) {
    return order;
  }
  if (const auto order = a.created <=> b.created; order != 0) {
    return order;
  }
  return a.id <=> b.id;
}

std::vector<Request> open_queue(const Registry& registry) {
  std::vector<Request> queue;
  for (const Request& request : registry.all()) {
    if (request.state == "новая" || request.state == "назначена") {
      queue.push_back(request);
    }
  }
  std::sort(queue.begin(), queue.end(),
            [](const Request& a, const Request& b) { return compare_urgency(a, b) < 0; });
  return queue;
}

}  // namespace dispatch
