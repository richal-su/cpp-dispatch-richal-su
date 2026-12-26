#pragma once
#include "dispatch/registry.hpp"
#include <string>
#include <utility>
#include <vector>
namespace dispatch {
std::vector<std::pair<std::string, int>> per_day(const Registry& registry);
}
