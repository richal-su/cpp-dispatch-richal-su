#include "dispatch/queue.hpp"

#include <algorithm>
#include <cstddef>

#include "validation.hpp"

namespace dispatch {

bool is_open(const Request& request) { return request.state == "новая" || request.state == "назначена"; }

bool is_open_emergency(const Request& request) { return is_open(request) && request.priority == "аварийная"; }

std::strong_ordering compare_urgency(const Request& a, const Request& b) {
    const auto priority_a = std::find(detail::kPriorities.begin(), detail::kPriorities.end(), a.priority);
    const auto priority_b = std::find(detail::kPriorities.begin(), detail::kPriorities.end(), b.priority);
    if (const auto order = priority_a <=> priority_b; !std::is_eq(order)) {
        return order;
    }
    if (const auto order = a.created <=> b.created; !std::is_eq(order)) {
        return order;
    }
    return a.id <=> b.id;
}

std::vector<Request> open_queue(const Registry& registry) {
    std::vector<Request> queue;
    for (const Request& request : registry.all()) {
        if (is_open(request)) {
            queue.push_back(request);
        }
    }
    std::sort(queue.begin(), queue.end(),
              [](const Request& a, const Request& b) { return std::is_lt(compare_urgency(a, b)); });
    return queue;
}

std::vector<Request> display_order(const Registry& registry) {
    auto requests = open_queue(registry);
    const auto closed_begin = static_cast<std::ptrdiff_t>(requests.size());
    for (const Request& request : registry.all()) {
        if (!is_open(request)) {
            requests.push_back(request);
        }
    }
    std::sort(requests.begin() + closed_begin, requests.end(),
              [](const Request& a, const Request& b) { return a.id < b.id; });
    return requests;
}

}  // namespace dispatch
