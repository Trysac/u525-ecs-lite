/// @file
/// @brief Deferred structural changes.
#pragma once

#include <cstddef>
#include <memory>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

#include "trysac/ecs_lite/errors.hpp"
#include "trysac/ecs_lite/world.hpp"

namespace trysac::ecs_lite {

/// @brief Implementation details; not part of the public API.
namespace detail {

/// @brief One recorded command.
class Command {
 public:
  Command() = default;
  Command(const Command&) = delete;
  Command& operator=(const Command&) = delete;
  Command(Command&&) = delete;
  Command& operator=(Command&&) = delete;
  virtual ~Command() = default;
  /// @brief Applies the command to the world.
  /// @param world The world.
  virtual void apply(World& world) = 0;
};

/// @brief A command that wraps a callable.
template <class F>
class CommandOf final : public Command {
 public:
  /// @brief Stores the callable.
  /// @param f The callable.
  explicit CommandOf(F f) : f_(std::move(f)) {}
  /// @brief Runs the callable.
  /// @param world The world.
  void apply(World& world) override { f_(world); }

 private:
  F f_;
};

}  // namespace detail

/// @brief Records structural changes and applies them later, in the recorded order, with `flush`.
class Commands {
 public:
  /// @brief Default limit of recorded commands.
  static constexpr std::size_t kDefaultMaxCommands = 1048576;

  /// @brief Creates an empty buffer.
  /// @param max_commands Maximum number of pending commands; recording more throws EcsError (`command_limit`).
  explicit Commands(std::size_t max_commands = kDefaultMaxCommands) : max_(max_commands) {}

  /// @brief Records the creation of an entity (the handle is not reported back).
  /// @param values The component values.
  template <class... Ts>
  void create(Ts... values) {
    push([t = std::tuple<Ts...>(std::move(values)...)](World& w) mutable {
      std::apply([&w](auto&... xs) { static_cast<void>(w.create(std::move(xs)...)); }, t);
    });
  }

  /// @brief Records the destruction of an entity.
  /// @param e The entity.
  void destroy(Entity e) {
    push([e](World& w) { static_cast<void>(w.destroy(e)); });
  }

  /// @brief Records adding (or replacing) component T.
  /// @param e The entity.
  /// @param value The value, copied or moved now.
  template <class T>
  void add(Entity e, T value) {
    push([e, v = std::move(value)](World& w) mutable { w.add<T>(e, std::move(v)); });
  }

  /// @brief Records removing component T.
  /// @param e The entity.
  template <class T>
  void remove(Entity e) {
    push([e](World& w) { static_cast<void>(w.remove<T>(e)); });
  }

  /// @brief Applies every recorded command in order and empties the buffer.
  ///
  /// If a command throws, the commands after it are discarded and the error propagates.
  /// @param world The world to change.
  /// @throws StructuralChangeError (nothing is consumed) while a query of `world` iterates.
  void flush(World& world) {
    if (world.iterating()) {
      throw StructuralChangeError();
    }
    auto pending = std::move(cmds_);
    cmds_.clear();
    for (auto& c : pending) {
      c->apply(world);
    }
  }

  /// @brief Number of pending commands.
  /// @return The count.
  [[nodiscard]] std::size_t size() const noexcept { return cmds_.size(); }

  /// @brief Drops every pending command.
  void clear() noexcept { cmds_.clear(); }

 private:
  template <class F>
  void push(F&& f) {
    if (cmds_.size() >= max_) {
      throw EcsError("command_limit", "too many pending commands");
    }
    cmds_.push_back(std::make_unique<detail::CommandOf<std::decay_t<F>>>(std::forward<F>(f)));
  }

  std::size_t max_;
  std::vector<std::unique_ptr<detail::Command>> cmds_;
};

}  // namespace trysac::ecs_lite
