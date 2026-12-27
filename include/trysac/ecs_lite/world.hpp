/// @file
/// @brief The World, entity handles and typed queries.
#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <tuple>
#include <type_traits>
#include <typeindex>
#include <typeinfo>
#include <unordered_map>
#include <utility>
#include <vector>

#include "trysac/ecs_lite/errors.hpp"

namespace trysac::ecs_lite {

/// @brief Stable handle of an entity: a slot index plus the generation of that slot.
struct Entity {
  /// @brief Slot index; reused after the entity is destroyed.
  std::uint32_t index{0};
  /// @brief Generation of the slot; changes every time the slot is reused.
  std::uint32_t generation{0};
  /// @brief Equality of both fields.
  friend bool operator==(const Entity&, const Entity&) = default;
  /// @brief Ordering by index, then generation.
  friend auto operator<=>(const Entity&, const Entity&) = default;
};

/// @brief Implementation details; not part of the public API.
namespace detail {

/// @brief Dense id of a component type inside one World.
using ComponentId = std::size_t;

/// @brief Type-erased column of one component type.
class IColumn {
 public:
  IColumn() = default;
  IColumn(const IColumn&) = delete;
  IColumn& operator=(const IColumn&) = delete;
  IColumn(IColumn&&) = delete;
  IColumn& operator=(IColumn&&) = delete;
  virtual ~IColumn() = default;
  /// @brief Creates an empty column of the same type.
  /// @return The new column.
  [[nodiscard]] virtual std::unique_ptr<IColumn> make_empty() const = 0;
  /// @brief Moves the value at `row` of `src` (same type) to the end of this column.
  /// @param src Source column.
  /// @param row Source row.
  virtual void move_back_from(IColumn& src, std::size_t row) = 0;
  /// @brief Removes `row` by moving the last value into it.
  /// @param row The row.
  virtual void swap_remove(std::size_t row) = 0;
  /// @brief Removes the last value.
  virtual void pop_back() = 0;
  /// @brief Number of values.
  /// @return The count.
  [[nodiscard]] virtual std::size_t size() const = 0;
};

/// @brief Contiguous storage of the values of component type T.
template <class T>
class Column final : public IColumn {
  static_assert(!std::is_same_v<T, bool>, "bool is not supported as a component; wrap it in a struct");
  static_assert(std::is_move_constructible_v<T> && std::is_move_assignable_v<T>,
                "components must be move constructible and move assignable");

 public:
  /// @brief The values.
  std::vector<T> data;
  /// @brief See IColumn.
  /// @return The new column.
  [[nodiscard]] std::unique_ptr<IColumn> make_empty() const override { return std::make_unique<Column<T>>(); }
  /// @brief See IColumn.
  /// @param src Source column.
  /// @param row Source row.
  void move_back_from(IColumn& src, std::size_t row) override {
    data.push_back(std::move(static_cast<Column<T>&>(src).data.at(row)));
  }
  /// @brief See IColumn.
  /// @param row The row.
  void swap_remove(std::size_t row) override {
    if (row + 1 != data.size()) {
      data.at(row) = std::move(data.back());
    }
    data.pop_back();
  }
  /// @brief See IColumn.
  void pop_back() override { data.pop_back(); }
  /// @brief See IColumn.
  /// @return The count.
  [[nodiscard]] std::size_t size() const override { return data.size(); }
};

/// @brief Columns of one archetype, keyed by component id.
using ColumnSet = std::vector<std::pair<ComponentId, std::unique_ptr<IColumn>>>;

/// @brief All entities that have exactly one set of component types.
struct Archetype {
  /// @brief Marker for a missing component.
  static constexpr std::size_t npos = static_cast<std::size_t>(-1);
  /// @brief Sorted component ids.
  std::vector<ComponentId> ids;
  /// @brief Columns parallel to `ids`.
  std::vector<std::unique_ptr<IColumn>> cols;
  /// @brief Entity of each row.
  std::vector<Entity> entities;

  /// @brief Builds an archetype from columns, sorting them by id.
  /// @param set The columns.
  /// @return The archetype.
  static std::unique_ptr<Archetype> make(ColumnSet set);
  /// @brief Position of a component id in `ids`, or npos.
  /// @param id The component id.
  /// @return The position.
  [[nodiscard]] std::size_t find(ComponentId id) const;
  /// @brief Typed access to a column; the component must exist.
  /// @param id The component id.
  /// @return The values.
  template <class T>
  std::vector<T>& column(ComponentId id) {
    return static_cast<Column<T>&>(*cols.at(find(id))).data;
  }
};

/// @brief Counts running iterations while it lives.
class IterationGuard {
 public:
  /// @brief Increments the counter.
  /// @param counter The counter.
  explicit IterationGuard(int& counter) noexcept;
  IterationGuard(const IterationGuard&) = delete;
  IterationGuard& operator=(const IterationGuard&) = delete;
  IterationGuard(IterationGuard&&) = delete;
  IterationGuard& operator=(IterationGuard&&) = delete;
  /// @brief Decrements the counter.
  ~IterationGuard();

 private:
  int& counter_;
};

}  // namespace detail

template <class... Ts>
class Query;

/// @brief Owns entities and their components, grouped in archetypes.
///
/// Component types must be move constructible and move assignable (moves should be noexcept), and not `bool`.
class World {
 public:
  /// @brief Default limit of simultaneously alive entities.
  static constexpr std::size_t kDefaultMaxEntities = 16777216;

  /// @brief Creates an empty world.
  /// @param max_entities Maximum number of alive entities; `create` throws EcsError (`capacity_exceeded`) beyond it.
  explicit World(std::size_t max_entities = kDefaultMaxEntities);
  World(const World&) = delete;
  World& operator=(const World&) = delete;
  /// @brief Move constructor.
  World(World&&) noexcept = default;
  /// @brief Move assignment.
  /// @return This world.
  World& operator=(World&&) noexcept = default;
  ~World() = default;

  /// @brief Creates an entity with the given components (by copy or move).
  /// @param values The component values; each decayed type may appear once.
  /// @return The new entity handle.
  /// @throws StructuralChangeError while a query iterates.
  /// @throws EcsError on duplicate component types or when the capacity is reached.
  /// @note If a component constructor throws, the world keeps the state it had.
  template <class... Ts>
  Entity create(Ts&&... values) {
    check_structure();
    std::vector<detail::ComponentId> key{id_of<std::decay_t<Ts>>()...};
    std::ranges::sort(key);
    if (std::ranges::adjacent_find(key) != key.end()) {
      throw EcsError("duplicate_component", "a component type appears twice in create");
    }
    if (size() >= max_entities_) {
      throw EcsError("capacity_exceeded", "the world is at its entity capacity");
    }
    bool created = false;
    detail::Archetype& a = find_or_make(
        key,
        [&] {
          detail::ColumnSet cs;
          (cs.emplace_back(id_of<std::decay_t<Ts>>(), std::make_unique<detail::Column<std::decay_t<Ts>>>()), ...);
          return cs;
        },
        created);
    const std::size_t n = a.entities.size();
    try {
      a.entities.reserve(n + 1);
      (a.column<std::decay_t<Ts>>(id_of<std::decay_t<Ts>>()).push_back(std::forward<Ts>(values)), ...);
      slots_.reserve(slots_.size() + 1);
      const Entity e = allocate_slot(a, n);
      a.entities.push_back(e);
      return e;
    } catch (...) {
      rollback(a, n, created, key);
      throw;
    }
  }

  /// @brief Destroys an entity; its slot is reused later with another generation.
  /// @param e The entity.
  /// @return true if the entity was alive.
  /// @throws StructuralChangeError while a query iterates.
  bool destroy(Entity e);

  /// @brief Tells whether a handle refers to a living entity.
  /// @param e The handle.
  /// @return true if alive.
  [[nodiscard]] bool alive(Entity e) const noexcept;

  /// @brief Adds component T to an entity, or replaces its value when it already has T.
  /// @param e The entity.
  /// @param value The value.
  /// @throws StaleEntityError if `e` is not alive.
  /// @throws StructuralChangeError while a query iterates.
  template <class T, class U>
  void add(Entity e, U&& value) {
    static_assert(std::is_same_v<T, std::remove_cvref_t<T>>,
                  "the component type must not be cv or reference qualified");
    check_structure();
    Slot& s = live_slot(e);
    const detail::ComponentId id = id_of<T>();
    detail::Archetype& src = *s.arch;
    if (src.find(id) != detail::Archetype::npos) {
      T tmp(std::forward<U>(value));
      src.column<T>(id).at(s.row) = std::move(tmp);
      return;
    }
    std::vector<detail::ComponentId> key = src.ids;
    key.insert(std::ranges::upper_bound(key, id), id);
    bool created = false;
    detail::Archetype& dst = find_or_make(
        key,
        [&] {
          detail::ColumnSet cs;
          for (std::size_t i = 0; i < src.ids.size(); ++i) {
            cs.emplace_back(src.ids.at(i), src.cols.at(i)->make_empty());
          }
          cs.emplace_back(id, std::make_unique<detail::Column<T>>());
          return cs;
        },
        created);
    const std::size_t n = dst.entities.size();
    try {
      dst.entities.reserve(n + 1);
      dst.column<T>(id).push_back(std::forward<U>(value));
      move_shared(src, dst, s.row);
      dst.entities.push_back(e);
    } catch (...) {
      rollback(dst, n, created, key);
      throw;
    }
    commit_move(s, src, dst, n);
  }

  /// @brief Removes component T from an entity; the other components keep their values.
  /// @param e The entity.
  /// @return true if the entity had T.
  /// @throws StaleEntityError if `e` is not alive.
  /// @throws StructuralChangeError while a query iterates.
  template <class T>
  bool remove(Entity e) {
    check_structure();
    Slot& s = live_slot(e);
    const detail::ComponentId id = id_of<T>();
    detail::Archetype& src = *s.arch;
    if (src.find(id) == detail::Archetype::npos) {
      return false;
    }
    std::vector<detail::ComponentId> key = src.ids;
    key.erase(std::ranges::lower_bound(key, id));
    bool created = false;
    detail::Archetype& dst = find_or_make(
        key,
        [&] {
          detail::ColumnSet cs;
          for (std::size_t i = 0; i < src.ids.size(); ++i) {
            if (src.ids.at(i) != id) {
              cs.emplace_back(src.ids.at(i), src.cols.at(i)->make_empty());
            }
          }
          return cs;
        },
        created);
    const std::size_t n = dst.entities.size();
    try {
      dst.entities.reserve(n + 1);
      move_shared(src, dst, s.row);
      dst.entities.push_back(e);
    } catch (...) {
      rollback(dst, n, created, key);
      throw;
    }
    commit_move(s, src, dst, n);
    return true;
  }

  /// @brief Returns a pointer to component T of an entity.
  /// @param e The entity.
  /// @return The pointer, or nullptr if the entity is dead or lacks T.
  template <class T>
  [[nodiscard]] T* get(Entity e) {
    return const_cast<T*>(std::as_const(*this).template get<T>(e));
  }

  /// @brief Const version of get.
  /// @param e The entity.
  /// @return The pointer, or nullptr.
  template <class T>
  [[nodiscard]] const T* get(Entity e) const {
    if (!alive(e)) {
      return nullptr;
    }
    const std::optional<detail::ComponentId> id = find_id<T>();
    if (!id) {
      return nullptr;
    }
    const Slot& s = slots_.at(e.index);
    const std::size_t pos = s.arch->find(*id);
    if (pos == detail::Archetype::npos) {
      return nullptr;
    }
    return &static_cast<const detail::Column<T>&>(*s.arch->cols.at(pos)).data.at(s.row);
  }

  /// @brief Tells whether a living entity has component T.
  /// @param e The entity.
  /// @return true if it has T.
  template <class T>
  [[nodiscard]] bool has(Entity e) const {
    return get<T>(e) != nullptr;
  }

  /// @brief Number of living entities.
  /// @return The count.
  [[nodiscard]] std::size_t size() const noexcept;

  /// @brief Number of archetypes created so far (empty ones stay).
  /// @return The count.
  [[nodiscard]] std::size_t archetype_count() const noexcept;

  /// @brief Tells whether a query is iterating now.
  /// @return true while iterating.
  [[nodiscard]] bool iterating() const noexcept;

  /// @brief Creates a query over components; `const T` marks read-only access.
  /// @return The query.
  /// @throws EcsError (`duplicate_component`) if a type appears twice.
  template <class... Ts>
  [[nodiscard]] Query<Ts...> query();

 private:
  template <class...>
  friend class Query;

  struct Slot {
    std::uint32_t generation{0};
    detail::Archetype* arch{nullptr};
    std::size_t row{0};
  };

  void check_structure() const;

  Slot& live_slot(Entity e);

  template <class T>
  detail::ComponentId id_of() {
    return ids_.try_emplace(std::type_index(typeid(T)), ids_.size()).first->second;
  }

  template <class T>
  void push_id_if_known(std::vector<detail::ComponentId>& out) const {
    const auto it = ids_.find(std::type_index(typeid(T)));
    if (it != ids_.end()) {
      out.push_back(it->second);
    }
  }

  template <class T>
  [[nodiscard]] std::optional<detail::ComponentId> find_id() const {
    const auto it = ids_.find(std::type_index(typeid(T)));
    if (it == ids_.end()) {
      return std::nullopt;
    }
    return it->second;
  }

  template <class Build>
  detail::Archetype& find_or_make(const std::vector<detail::ComponentId>& key, Build&& build, bool& created) {
    static_assert(std::is_invocable_v<Build>);
    const auto it = archetypes_.find(key);
    if (it != archetypes_.end()) {
      created = false;
      return *it->second;
    }
    auto fresh = detail::Archetype::make(std::forward<Build>(build)());
    detail::Archetype& ref = *fresh;
    archetypes_.emplace(key, std::move(fresh));
    created = true;
    return ref;
  }

  void rollback(detail::Archetype& a, std::size_t n, bool created, const std::vector<detail::ComponentId>& key);

  Entity allocate_slot(detail::Archetype& a, std::size_t row);

  void remove_row(detail::Archetype& a, std::size_t row);

  static void move_shared(detail::Archetype& src, detail::Archetype& dst, std::size_t row);

  void commit_move(Slot& s, detail::Archetype& src, detail::Archetype& dst, std::size_t new_row);

  std::size_t max_entities_;
  std::vector<Slot> slots_;
  std::vector<std::uint32_t> free_;
  std::map<std::vector<detail::ComponentId>, std::unique_ptr<detail::Archetype>> archetypes_;
  std::unordered_map<std::type_index, detail::ComponentId> ids_;
  int iterating_{0};
};

/// @brief A typed view over the entities that have all components `Ts` (`const T` for read-only access).
///
/// The world must outlive the query. While `each` or `chunks` runs, structural changes throw StructuralChangeError.
template <class... Ts>
class Query {
 public:
  /// @brief Returns a copy of this query that skips entities having any of `Ex`.
  /// @return The narrowed query.
  template <class... Ex>
  [[nodiscard]] Query without() const {
    Query q(*this);
    (world_->template push_id_if_known<Ex>(q.excluded_), ...);
    return q;
  }

  /// @brief Calls `f(Ts&...)` or, when `f` accepts it, `f(Entity, Ts&...)` once for each matching entity.
  /// @param f The callback.
  template <class F>
  void each(F f) const {
    visit([&](detail::Archetype& a) {
      auto spans = spans_of(a);
      std::apply(
          [&](auto... sp) {
            const std::size_t n = a.entities.size();
            for (std::size_t r = 0; r < n; ++r) {
              if constexpr (std::is_invocable_v<F&, Entity, Ts&...>) {
                f(a.entities.at(r), *std::next(sp.begin(), static_cast<std::ptrdiff_t>(r))...);
              } else {
                f(*std::next(sp.begin(), static_cast<std::ptrdiff_t>(r))...);
              }
            }
          },
          spans);
    });
  }

  /// @brief Calls `f(std::span<Ts>...)` once per matching archetype; the spans are contiguous and equally long.
  /// @param f The callback.
  template <class F>
  void chunks(F f) const {
    visit([&](detail::Archetype& a) { std::apply(f, spans_of(a)); });
  }

  /// @brief Counts the matching entities.
  /// @return The count.
  [[nodiscard]] std::size_t count() const {
    std::size_t total = 0;
    visit([&](detail::Archetype& a) { total += a.entities.size(); });
    return total;
  }

 private:
  friend class World;
  explicit Query(World& world) : world_(&world) {}

  std::tuple<std::span<Ts>...> spans_of(detail::Archetype& a) const {
    return std::tuple<std::span<Ts>...>{std::span<Ts>(
        a.column<std::remove_const_t<Ts>>(world_->template find_id<std::remove_const_t<Ts>>().value_or(0)))...};
  }

  template <class G>
  void visit(const G& g) const {
    const std::array<std::optional<detail::ComponentId>, sizeof...(Ts)> found{
        world_->template find_id<std::remove_const_t<Ts>>()...};
    if (!std::ranges::all_of(found, [](const auto& o) { return o.has_value(); })) {
      return;
    }
    std::array<detail::ComponentId, sizeof...(Ts)> req{};
    for (std::size_t i = 0; i < req.size(); ++i) {
      req.at(i) = found.at(i).value_or(0);
    }
    const detail::IterationGuard guard(world_->iterating_);
    for (auto& entry : world_->archetypes_) {
      detail::Archetype& a = *entry.second;
      if (a.entities.empty()) {
        continue;
      }
      const bool has_all =
          std::ranges::all_of(req, [&](detail::ComponentId id) { return a.find(id) != detail::Archetype::npos; });
      const bool has_none = std::ranges::none_of(
          excluded_, [&](detail::ComponentId id) { return a.find(id) != detail::Archetype::npos; });
      if (has_all && has_none) {
        g(a);
      }
    }
  }

  World* world_;
  std::vector<detail::ComponentId> excluded_;
};

template <class... Ts>
Query<Ts...> World::query() {
  std::array<std::type_index, sizeof...(Ts)> ids{std::type_index(typeid(std::remove_const_t<Ts>))...};
  std::ranges::sort(ids);
  if (std::ranges::adjacent_find(ids) != ids.end()) {
    throw EcsError("duplicate_component", "a component type appears twice in a query");
  }
  return Query<Ts...>(*this);
}

}  // namespace trysac::ecs_lite
