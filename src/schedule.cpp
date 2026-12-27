#include "trysac/ecs_lite/schedule.hpp"

#include <algorithm>
#include <set>
#include <unordered_map>
#include <utility>

namespace trysac::ecs_lite {

std::size_t Schedule::size() const noexcept { return entries_.size(); }

Schedule& Schedule::add(std::string name, System fn, SystemOrder order) {
  if (name.empty() || name.size() > kMaxNameLength) {
    throw ScheduleError("a system name must have 1 to 128 characters");
  }
  if (entries_.size() >= kMaxSystems) {
    throw ScheduleError("too many systems");
  }
  if (!fn) {
    throw ScheduleError("system '" + name + "' has no function");
  }
  if (std::ranges::any_of(entries_, [&](const Entry& e) { return e.name == name; })) {
    throw ScheduleError("duplicate system name '" + name + "'");
  }
  entries_.push_back(Entry{.name = std::move(name), .fn = std::move(fn), .order = std::move(order)});
  return *this;
}

std::vector<std::size_t> Schedule::order_indices() const {
  const std::size_t n = entries_.size();
  std::unordered_map<std::string, std::size_t> index;
  for (std::size_t i = 0; i < n; ++i) {
    index.emplace(entries_.at(i).name, i);
  }
  const auto lookup = [&](const std::string& who, const std::string& other) {
    const auto it = index.find(other);
    if (it == index.end()) {
      throw ScheduleError("system '" + who + "' refers to unknown system '" + other + "'");
    }
    return it->second;
  };
  std::vector<std::set<std::size_t>> succ(n);
  for (std::size_t i = 0; i < n; ++i) {
    for (const auto& b : entries_.at(i).order.before) {
      succ.at(i).insert(lookup(entries_.at(i).name, b));
    }
    for (const auto& a : entries_.at(i).order.after) {
      succ.at(lookup(entries_.at(i).name, a)).insert(i);
    }
  }
  std::vector<std::size_t> indegree(n, 0);
  for (std::size_t i = 0; i < n; ++i) {
    for (const std::size_t j : succ.at(i)) {
      ++indegree.at(j);
    }
  }
  std::set<std::size_t> ready;
  for (std::size_t i = 0; i < n; ++i) {
    if (indegree.at(i) == 0) {
      ready.insert(i);
    }
  }
  std::vector<std::size_t> out;
  std::vector<bool> done(n, false);
  while (!ready.empty()) {
    const std::size_t i = *ready.begin();
    ready.erase(ready.begin());
    out.push_back(i);
    done.at(i) = true;
    for (const std::size_t j : succ.at(i)) {
      if (--indegree.at(j) == 0) {
        ready.insert(j);
      }
    }
  }
  if (out.size() == n) {
    return out;
  }
  // A system is on a cycle when it can be reached from itself. A system between two cycles is not.
  const auto on_cycle = [&](std::size_t start) {
    std::vector<bool> seen(n, false);
    std::vector<std::size_t> pending{start};
    while (!pending.empty()) {
      const std::size_t i = pending.back();
      pending.pop_back();
      for (const std::size_t j : succ.at(i)) {
        if (j == start) {
          return true;
        }
        if (!seen.at(j)) {
          seen.at(j) = true;
          pending.push_back(j);
        }
      }
    }
    return false;
  };
  std::string names;
  for (std::size_t i = 0; i < n; ++i) {
    if (!done.at(i) && on_cycle(i)) {
      names += names.empty() ? "" : ", ";
      names += entries_.at(i).name;
    }
  }
  throw ScheduleError("dependency cycle among systems: " + names);
}

std::vector<std::string> Schedule::order() const {
  std::vector<std::string> names;
  for (const std::size_t i : order_indices()) {
    names.push_back(entries_.at(i).name);
  }
  return names;
}

void Schedule::run(World& world) const {
  for (const std::size_t i : order_indices()) {
    entries_.at(i).fn(world);
  }
}

}  // namespace trysac::ecs_lite
