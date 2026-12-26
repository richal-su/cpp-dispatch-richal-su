#pragma once

#include "dispatch/request.hpp"

#include <cstddef>
#include <iosfwd>
#include <stdexcept>
#include <string>
#include <vector>

namespace dispatch {

class NotFound : public std::out_of_range {
  using std::out_of_range::out_of_range;
};

class TransitionError : public std::logic_error {
  using std::logic_error::logic_error;
};

class Registry {
public:
  Registry() = default;
  explicit Registry(std::vector<Request> requests);
  static Registry load(const std::string& path, std::ostream& errors);

  void save(const std::string& path) const;
  const std::vector<Request>& all() const;
  const Request* find(int id) const;
  std::size_t size() const;
  int add(Request draft, const std::string& now);

  void assign(int id, const std::string& master);
  void complete(int id, const std::string& when);
  void close(int id);
  void cancel(int id);

private:
  Request& get(int id);
  std::vector<Request> requests_;
};

}  // namespace dispatch
