/// @file
/// @brief Error types of this library.
#pragma once

#include <stdexcept>
#include <string>

namespace trysac::ecs_lite {

/// @brief Base class of every error of this library; `code()` is a stable machine-readable identifier.
class EcsError : public std::runtime_error {
 public:
  /// @brief Creates the error; the message is cut to 200 characters.
  /// @param code Stable identifier such as `structural_change`.
  /// @param message Human-readable text.
  EcsError(std::string code, const std::string& message);
  /// @brief Returns the stable machine-readable code.
  /// @return The code.
  [[nodiscard]] const std::string& code() const noexcept;

 private:
  std::string code_;
};

/// @brief The structure of the world was changed while a query was iterating; code `structural_change`.
class StructuralChangeError final : public EcsError {
 public:
  /// @brief Creates the error.
  StructuralChangeError();
};

/// @brief An entity handle is not alive any more; code `stale_entity`.
class StaleEntityError final : public EcsError {
 public:
  /// @brief Creates the error.
  StaleEntityError();
};

/// @brief A schedule is invalid (cycle, unknown or duplicate name, limits); code `schedule`.
class ScheduleError final : public EcsError {
 public:
  /// @brief Creates the error.
  /// @param message Description, including the system names involved.
  explicit ScheduleError(const std::string& message);
};

}  // namespace trysac::ecs_lite
