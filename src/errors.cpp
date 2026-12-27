#include "trysac/ecs_lite/errors.hpp"

#include <string>
#include <utility>

namespace trysac::ecs_lite {

namespace {

constexpr std::size_t kMaxMessage = 200;

std::string cap(const std::string& message) {
  if (message.size() <= kMaxMessage) {
    return message;
  }
  return message.substr(0, kMaxMessage - 3) + "...";
}

}  // namespace

EcsError::EcsError(std::string code, const std::string& message)
    : std::runtime_error(cap(message)), code_(std::move(code)) {}

const std::string& EcsError::code() const noexcept { return code_; }

StructuralChangeError::StructuralChangeError()
    : EcsError("structural_change", "the world structure cannot change while a query is iterating; use Commands") {}

StaleEntityError::StaleEntityError() : EcsError("stale_entity", "the entity handle is not alive") {}

ScheduleError::ScheduleError(const std::string& message) : EcsError("schedule", message) {}

}  // namespace trysac::ecs_lite
