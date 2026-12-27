#include <array>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators_range.hpp>
#include <cstddef>
#include <map>
#include <optional>
#include <random>
#include <set>
#include <vector>

#include "trysac/ecs_lite/world.hpp"

using namespace trysac::ecs_lite;

namespace {

struct A {
  int v;
  explicit A(int x) : v(x) {}
};
struct B {
  int v;
  explicit B(int x) : v(x) {}
};
struct C {
  int v;
  explicit C(int x) : v(x) {}
};

using Values = std::array<std::optional<int>, 3>;

Entity make(World& w, unsigned mask, const std::array<int, 3>& v) {
  const int a = std::get<0>(v);
  const int b = std::get<1>(v);
  const int c = std::get<2>(v);
  switch (mask) {
    case 0:
      return w.create();
    case 1:
      return w.create(A{a});
    case 2:
      return w.create(B{b});
    case 3:
      return w.create(A{a}, B{b});
    case 4:
      return w.create(C{c});
    case 5:
      return w.create(A{a}, C{c});
    case 6:
      return w.create(B{b}, C{c});
    default:
      return w.create(A{a}, B{b}, C{c});
  }
}

void set(World& w, Entity e, std::size_t k, int val) {
  switch (k) {
    case 0:
      w.add<A>(e, A{val});
      break;
    case 1:
      w.add<B>(e, B{val});
      break;
    default:
      w.add<C>(e, C{val});
      break;
  }
}

bool drop(World& w, Entity e, std::size_t k) {
  switch (k) {
    case 0:
      return w.remove<A>(e);
    case 1:
      return w.remove<B>(e);
    default:
      return w.remove<C>(e);
  }
}

std::optional<int> read(World& w, Entity e, std::size_t k) {
  switch (k) {
    case 0:
      if (const A* p = w.get<A>(e)) {
        return p->v;
      }
      break;
    case 1:
      if (const B* p = w.get<B>(e)) {
        return p->v;
      }
      break;
    default:
      if (const C* p = w.get<C>(e)) {
        return p->v;
      }
      break;
  }
  return std::nullopt;
}

unsigned mask_of(const Values& m) {
  unsigned mask = 0;
  for (std::size_t i = 0; i < 3; ++i) {
    if (m.at(i)) {
      mask |= 1U << i;
    }
  }
  return mask;
}

}  // namespace

TEST_CASE("world matches a std::map model after 10000 random operations", "[model]") {
  const int seed = GENERATE(Catch::Generators::range(0, 100));
  std::mt19937 rng(static_cast<std::mt19937::result_type>(seed));
  World world;
  std::map<Entity, Values> model;
  std::vector<Entity> live;
  std::vector<Entity> dead;
  std::set<unsigned> seen;
  bool ok = true;
  const auto pick = [&](std::size_t n) { return std::uniform_int_distribution<std::size_t>(0, n - 1)(rng); };
  const auto verify = [&] {
    CHECK(world.size() == model.size());
    CHECK(world.archetype_count() == seen.size());
    std::size_t with_a = 0;
    for (const auto& [e, vals] : model) {
      CHECK(world.alive(e));
      with_a += vals.at(0).has_value() ? 1 : 0;
      for (std::size_t k = 0; k < 3; ++k) {
        CHECK(read(world, e, k) == vals.at(k));
      }
    }
    CHECK(world.query<A>().count() == with_a);
  };
  for (int op = 0; op < 10000; ++op) {
    const std::size_t kind = pick(10);
    if (kind < 4 || live.empty()) {
      const auto mask = static_cast<unsigned>(pick(8));
      const std::array<int, 3> vals{
          static_cast<int>(pick(1000)),
          static_cast<int>(pick(1000)),
          static_cast<int>(pick(1000)),
      };
      const Entity e = make(world, mask, vals);
      Values m{};
      for (std::size_t i = 0; i < 3; ++i) {
        if (((mask >> i) & 1U) != 0) {
          m.at(i) = vals.at(i);
        }
      }
      model.insert_or_assign(e, m);
      live.push_back(e);
      seen.insert(mask);
    } else if (kind < 6) {
      const std::size_t idx = pick(live.size());
      const Entity e = live.at(idx);
      ok = ok && world.destroy(e);
      model.erase(e);
      live.at(idx) = live.back();
      live.pop_back();
      dead.push_back(e);
      if (dead.size() > 64) {
        dead.erase(dead.begin());
      }
    } else if (kind < 8) {
      const Entity e = live.at(pick(live.size()));
      const std::size_t k = pick(3);
      const int val = static_cast<int>(pick(1000));
      set(world, e, k, val);
      model.at(e).at(k) = val;
      seen.insert(mask_of(model.at(e)));
    } else if (kind == 8) {
      const Entity e = live.at(pick(live.size()));
      const std::size_t k = pick(3);
      const bool had = model.at(e).at(k).has_value();
      ok = ok && drop(world, e, k) == had;
      model.at(e).at(k).reset();
      seen.insert(mask_of(model.at(e)));
    } else if (!dead.empty()) {
      const Entity e = dead.at(pick(dead.size()));
      bool threw = false;
      try {
        world.add<A>(e, A{1});
      } catch (const StaleEntityError&) {
        threw = true;
      }
      ok = ok && threw && !world.alive(e) && !world.destroy(e) && read(world, e, 0) == std::nullopt;
    }
    if (op % 500 == 0) {
      verify();
    }
  }
  verify();
  CHECK(ok);
  CHECK(world.size() == model.size());
  CHECK(world.archetype_count() == seen.size());
}
