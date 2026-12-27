#include "trysac/ecs_lite/world.hpp"

#include <algorithm>
#include <utility>

namespace trysac::ecs_lite {

namespace detail {

std::unique_ptr<Archetype> Archetype::make(ColumnSet set) {
  std::ranges::sort(set, [](const auto& l, const auto& r) { return l.first < r.first; });
  auto a = std::make_unique<Archetype>();
  for (auto& entry : set) {
    a->ids.push_back(entry.first);
    a->cols.push_back(std::move(entry.second));
  }
  return a;
}

std::size_t Archetype::find(ComponentId id) const {
  const auto it = std::ranges::lower_bound(ids, id);
  return (it != ids.end() && *it == id) ? static_cast<std::size_t>(it - ids.begin()) : npos;
}

IterationGuard::IterationGuard(int& counter) noexcept : counter_(counter) { ++counter_; }

IterationGuard::~IterationGuard() { --counter_; }

}  // namespace detail

World::World(std::size_t max_entities) : max_entities_(max_entities) {}

bool World::destroy(Entity e) {
  check_structure();
  if (!alive(e)) {
    return false;
  }
  free_.reserve(free_.size() + 1);
  Slot& s = slots_.at(e.index);
  remove_row(*s.arch, s.row);
  s.arch = nullptr;
  ++s.generation;
  free_.push_back(e.index);
  return true;
}

bool World::alive(Entity e) const noexcept {
  if (e.index >= slots_.size()) {
    return false;
  }
  const Slot& s = *std::next(slots_.begin(), static_cast<std::ptrdiff_t>(e.index));
  return s.arch != nullptr && s.generation == e.generation;
}

std::size_t World::size() const noexcept { return slots_.size() - free_.size(); }

std::size_t World::archetype_count() const noexcept { return archetypes_.size(); }

bool World::iterating() const noexcept { return iterating_ > 0; }

void World::check_structure() const {
  if (iterating_ > 0) {
    throw StructuralChangeError();
  }
}

World::Slot& World::live_slot(Entity e) {
  if (!alive(e)) {
    throw StaleEntityError();
  }
  return slots_.at(e.index);
}

void World::rollback(detail::Archetype& a, std::size_t n, bool created, const std::vector<detail::ComponentId>& key) {
  for (auto& c : a.cols) {
    if (c->size() > n) {
      c->pop_back();
    }
  }
  if (created) {
    archetypes_.erase(key);
  }
}

Entity World::allocate_slot(detail::Archetype& a, std::size_t row) {
  std::uint32_t index = 0;
  if (!free_.empty()) {
    index = free_.back();
    free_.pop_back();
  } else {
    slots_.emplace_back();
    index = static_cast<std::uint32_t>(slots_.size() - 1);
  }
  Slot& s = slots_.at(index);
  s.arch = &a;
  s.row = row;
  return Entity{.index = index, .generation = s.generation};
}

void World::remove_row(detail::Archetype& a, std::size_t row) {
  for (auto& c : a.cols) {
    c->swap_remove(row);
  }
  if (row + 1 != a.entities.size()) {
    a.entities.at(row) = a.entities.back();
    slots_.at(a.entities.at(row).index).row = row;
  }
  a.entities.pop_back();
}

void World::move_shared(detail::Archetype& src, detail::Archetype& dst, std::size_t row) {
  for (std::size_t i = 0; i < src.ids.size(); ++i) {
    const std::size_t pos = dst.find(src.ids.at(i));
    if (pos != detail::Archetype::npos) {
      dst.cols.at(pos)->move_back_from(*src.cols.at(i), row);
    }
  }
}

void World::commit_move(Slot& s, detail::Archetype& src, detail::Archetype& dst, std::size_t new_row) {
  const std::size_t old_row = s.row;
  s.arch = &dst;
  s.row = new_row;
  remove_row(src, old_row);
}

}  // namespace trysac::ecs_lite
