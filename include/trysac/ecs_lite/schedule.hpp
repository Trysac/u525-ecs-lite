/// @file
/// @brief Ordered execution of systems.
#pragma once

#include <cstddef>
#include <functional>
#include <string>
#include <vector>

#include "trysac/ecs_lite/errors.hpp"
#include "trysac/ecs_lite/world.hpp"

namespace trysac::ecs_lite {

/// @brief Ordering constraints of one system, by the names of other systems.
struct SystemOrder {
  /// @brief Systems that must run after this one.
  std::vector<std::string> before;
  /// @brief Systems that must run before this one.
  std::vector<std::string> after;
};

/// @brief A list of named systems run in an order that respects `before` and `after` (single thread).
class Schedule {
 public:
  /// @brief A system is a function of the world.
  using System = std::function<void(World&)>;
  /// @brief Maximum number of systems.
  static constexpr std::size_t kMaxSystems = 4096;
  /// @brief Maximum length of a system name.
  static constexpr std::size_t kMaxNameLength = 128;

  /// @brief Registers a system.
  /// @param name Unique name, 1 to 128 characters.
  /// @param fn The function.
  /// @param order Constraints relative to other systems.
  /// @return This schedule.
  /// @throws ScheduleError on a bad or duplicate name, an empty function or too many systems.
  Schedule& add(std::string name, System fn, SystemOrder order = {});

  /// @brief Computes the run order; ties keep registration order.
  /// @return The system names in run order.
  /// @throws ScheduleError on an unknown name or a cycle; the message lists the systems of the cycle.
  [[nodiscard]] std::vector<std::string> order() const;

  /// @brief Runs every system once, in order.
  /// @param world The world passed to each system.
  /// @throws ScheduleError as `order`; errors of systems propagate.
  void run(World& world) const;

  /// @brief Number of systems.
  /// @return The count.
  [[nodiscard]] std::size_t size() const noexcept;

 private:
  struct Entry {
    std::string name;
    System fn;
    SystemOrder order;
  };
  [[nodiscard]] std::vector<std::size_t> order_indices() const;
  std::vector<Entry> entries_;
};

}  // namespace trysac::ecs_lite
