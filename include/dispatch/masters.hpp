#pragma once

#include "dispatch/registry.hpp"

#include <iosfwd>
#include <memory>
#include <string>
#include <vector>

namespace dispatch {

struct Master {
  std::string name;
  std::string specialty;
};

std::vector<Master> read_masters(std::istream& in);
std::vector<Master> load_masters(const std::string& path);

int workload(const Registry& registry, const std::string& master);

class AssignPolicy {
public:
  virtual ~AssignPolicy() = default;
  // Возвращает указатель на элемент masters или nullptr, если подходящего нет.
  virtual const Master* choose(const Request& request, const std::vector<Master>& masters,
                               const Registry& registry) const = 0;
};

class SpecialtyPolicy : public AssignPolicy {
public:
  const Master* choose(const Request& request, const std::vector<Master>& masters,
                       const Registry& registry) const override;
};

class LeastLoadedPolicy : public AssignPolicy {
public:
  const Master* choose(const Request& request, const std::vector<Master>& masters,
                       const Registry& registry) const override;
};

std::unique_ptr<AssignPolicy> make_policy(const std::string& name);

}  // namespace dispatch
