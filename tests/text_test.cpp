#include <algorithm>
#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>
#include <chrono>
#include <cstddef>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include "trysac/ecs_lite/commands.hpp"
#include "trysac/ecs_lite/schedule.hpp"
#include "trysac/ecs_lite/world.hpp"

using namespace trysac::ecs_lite;

namespace {

struct Position {
  float x;
  float y;
  Position(float px, float py) : x(px), y(py) {}
};
struct Velocity {
  float x;
  float y;
  Velocity(float vx, float vy) : x(vx), y(vy) {}
};
struct Frozen {};

struct Life {
  static inline int alive = 0;
  static inline int low = 0;
  int v;
  explicit Life(int x = 0) : v(x) { ++alive; }
  Life(const Life& o) : v(o.v) { ++alive; }
  Life(Life&& o) noexcept : v(o.v) { ++alive; }
  Life& operator=(const Life&) = default;
  Life& operator=(Life&&) noexcept = default;
  ~Life() {
    --alive;
    low = std::min(low, alive);
  }
};

struct ThrowOnCopy {
  int v = 0;
  ThrowOnCopy() = default;
  explicit ThrowOnCopy(int x) : v(x) {}
  ThrowOnCopy(const ThrowOnCopy& o) : v(o.v) { throw std::runtime_error("copy"); }
  ThrowOnCopy(ThrowOnCopy&&) noexcept = default;
  ThrowOnCopy& operator=(const ThrowOnCopy&) = default;
  ThrowOnCopy& operator=(ThrowOnCopy&&) noexcept = default;
  ~ThrowOnCopy() = default;
};

}  // namespace

TEST_CASE("the acceptance example stores both components", "[world]") {
  // World world; Entity e = world.create(Position{1, 2}, Velocity{3, 4});
  World world;
  const Entity e = world.create(Position{1, 2}, Velocity{3, 4});
  CHECK(world.get<Position>(e) != nullptr);
  CHECK(world.get<Velocity>(e) != nullptr);
}

TEST_CASE("create stores components and get returns pointers or nullptr", "[world]") {
  World world;
  const Entity e = world.create(Position{1, 2}, Velocity{3, 4});
  const Position* p = world.get<Position>(e);
  REQUIRE(p != nullptr);
  CHECK(p->x == 1.0F);
  CHECK(p->y == 2.0F);
  CHECK(world.get<Velocity>(e)->x == 3.0F);
  CHECK(world.get<Frozen>(e) == nullptr);
  const World& cw = world;
  CHECK(cw.get<Velocity>(e)->y == 4.0F);
  CHECK(world.has<Position>(e));
  CHECK_FALSE(world.has<Frozen>(e));
  CHECK(world.size() == 1);
  CHECK(world.archetype_count() == 1);
  const Entity bare = world.create();
  CHECK(world.get<Position>(bare) == nullptr);
  CHECK(world.archetype_count() == 2);
}

TEST_CASE("destroyed slots are reused with another generation", "[world]") {
  World world;
  const Entity first = world.create(Position{1, 2});
  CHECK(world.destroy(first));
  CHECK_FALSE(world.alive(first));
  CHECK_FALSE(world.destroy(first));
  const Entity second = world.create(Position{3, 4});
  CHECK(second.index == first.index);
  CHECK(second.generation != first.generation);
  CHECK(world.alive(second));
  CHECK_FALSE(world.alive(first));
  CHECK(world.get<Position>(first) == nullptr);
  CHECK(first != second);
  CHECK_FALSE(world.alive(Entity{999, 0}));
  CHECK(world.size() == 1);
}

TEST_CASE("adding and removing keeps the other components", "[world]") {
  World world;
  const Entity e = world.create(Position{1, 2}, Velocity{3, 4});
  const Entity other = world.create(Position{7, 8}, Velocity{9, 10});
  world.add<Frozen>(e, Frozen{});
  CHECK(world.has<Frozen>(e));
  CHECK(world.get<Position>(e)->y == 2.0F);
  CHECK(world.get<Velocity>(e)->x == 3.0F);
  CHECK(world.remove<Velocity>(e));
  CHECK(world.get<Velocity>(e) == nullptr);
  CHECK(world.get<Position>(e)->x == 1.0F);
  CHECK(world.has<Frozen>(e));
  CHECK_FALSE(world.remove<Velocity>(e));
  CHECK(world.get<Position>(other)->x == 7.0F);
  CHECK(world.get<Velocity>(other)->y == 10.0F);
  const std::size_t count = world.archetype_count();
  const Position replacement{5, 6};
  world.add<Position>(e, replacement);
  CHECK(world.get<Position>(e)->x == 5.0F);
  CHECK(world.archetype_count() == count);
}

TEST_CASE("stale handles and bad arguments throw typed errors", "[world]") {
  World world(1);
  const Entity e = world.create(Position{1, 2});
  CHECK_THROWS_AS(world.create(Position{1, 2}), EcsError);
  try {
    static_cast<void>(world.create(Position{1, 2}));
  } catch (const EcsError& err) {
    CHECK(err.code() == "capacity_exceeded");
  }
  World big;
  CHECK_THROWS_AS(big.create(Position{1, 2}, Position{3, 4}), EcsError);
  const auto duplicate_query = [&big] { return big.query<Position, const Position>(); };
  CHECK_THROWS_AS(duplicate_query(), EcsError);
  world.destroy(e);
  CHECK_THROWS_AS(world.add<Frozen>(e, Frozen{}), StaleEntityError);
  CHECK_THROWS_AS(world.remove<Frozen>(e), StaleEntityError);
  try {
    world.add<Frozen>(e, Frozen{});
  } catch (const EcsError& err) {
    CHECK(err.code() == "stale_entity");
  }
}

TEST_CASE("each visits every matching entity once", "[query]") {
  World world;
  for (int i = 0; i < 100; ++i) {
    const auto x = static_cast<float>(i);
    if (i % 3 == 0) {
      world.create(Position{x, 0}, Velocity{1, 1});
    } else if (i % 3 == 1) {
      world.create(Position{x, 0}, Velocity{1, 1}, Frozen{});
    } else {
      world.create(Position{x, 0});
    }
  }
  std::vector<int> seen(100, 0);
  std::size_t visited = 0;
  world.query<Position, const Velocity>().each([&](Position& p, const Velocity& v) {
    ++seen.at(static_cast<std::size_t>(p.x));
    p.y += v.y;
    ++visited;
  });
  CHECK(visited == 67);
  CHECK(std::ranges::all_of(seen, [](int c) { return c <= 1; }));
  std::size_t not_frozen = 0;
  world.query<Position, const Velocity>().without<Frozen>().each([&](Entity e, Position&, const Velocity&) {
    CHECK(world.alive(e));
    ++not_frozen;
  });
  CHECK(not_frozen == 34);
  CHECK(world.query<Position>().count() == 100);
  CHECK(world.query<Position>().without<Frozen, Velocity>().count() == 33);
  CHECK(world.query<Frozen>().count() == 33);
  CHECK(world.query<Life>().count() == 0);
}

TEST_CASE("chunks gives contiguous spans of equal length", "[query]") {
  World world;
  for (int i = 0; i < 5; ++i) {
    world.create(Position{1, 1}, Velocity{2, 2});
  }
  for (int i = 0; i < 3; ++i) {
    world.create(Position{1, 1}, Velocity{2, 2}, Frozen{});
  }
  world.create(Position{1, 1});
  std::size_t total = 0;
  std::size_t calls = 0;
  world.query<Position, const Velocity>().chunks([&](std::span<Position> ps, std::span<const Velocity> vs) {
    CHECK(ps.size() == vs.size());
    auto vit = vs.begin();
    for (Position& p : ps) {
      p.x += vit->x;
      ++vit;
    }
    total += ps.size();
    ++calls;
  });
  CHECK(total == 8);
  CHECK(calls == 2);
}

TEST_CASE("structural changes inside each throw and Commands apply them in order", "[commands]") {
  World world;
  Commands cmds;
  const Entity e = world.create(Position{1, 2});
  CHECK_THROWS_AS(world.query<Position>().each([&](Position&) { world.create(Position{0, 0}); }),
                  StructuralChangeError);
  CHECK_THROWS_AS(world.query<Position>().each([&](Position&) { world.destroy(e); }), StructuralChangeError);
  CHECK_THROWS_AS(world.query<Position>().each([&](Position&) { world.add<Frozen>(e, Frozen{}); }),
                  StructuralChangeError);
  CHECK_THROWS_AS(world.query<Position>().each([&](Position&) { world.remove<Position>(e); }), StructuralChangeError);
  CHECK_FALSE(world.iterating());
  CHECK(world.size() == 1);
  world.query<Position>().each([&](Entity en, Position&) { cmds.destroy(en); });
  CHECK(cmds.size() == 1);
  CHECK_THROWS_AS(world.query<Position>().each([&](Position&) { cmds.flush(world); }), StructuralChangeError);
  CHECK(cmds.size() == 1);
  cmds.create(Position{7, 7});
  cmds.flush(world);
  CHECK(cmds.size() == 0);
  REQUIRE(world.size() == 1);
  const Entity fresh{.index = e.index, .generation = e.generation + 1};
  CHECK(world.alive(fresh));
  CHECK(world.get<Position>(fresh)->x == 7.0F);
  cmds.add<Frozen>(fresh, Frozen{});
  cmds.remove<Frozen>(fresh);
  cmds.add<Velocity>(fresh, Velocity{1, 2});
  cmds.flush(world);
  CHECK_FALSE(world.has<Frozen>(fresh));
  CHECK(world.get<Velocity>(fresh)->y == 2.0F);
  cmds.destroy(fresh);
  cmds.add<Frozen>(fresh, Frozen{});
  CHECK_THROWS_AS(cmds.flush(world), StaleEntityError);
  CHECK(cmds.size() == 0);
  cmds.destroy(fresh);
  cmds.clear();
  CHECK(cmds.size() == 0);
}

TEST_CASE("commands are limited", "[commands]") {
  Commands cmds(2);
  cmds.destroy(Entity{});
  cmds.destroy(Entity{});
  CHECK_THROWS_AS(cmds.destroy(Entity{}), EcsError);
  try {
    cmds.create(Position{1, 1});
  } catch (const EcsError& err) {
    CHECK(err.code() == "command_limit");
  }
  CHECK(cmds.size() == 2);
}

TEST_CASE("move-only components work", "[world]") {
  World world;
  const Entity e = world.create(std::make_unique<int>(5), Position{1, 1});
  REQUIRE(world.get<std::unique_ptr<int>>(e) != nullptr);
  CHECK(**world.get<std::unique_ptr<int>>(e) == 5);
  world.add<Frozen>(e, Frozen{});
  world.remove<Position>(e);
  CHECK(**world.get<std::unique_ptr<int>>(e) == 5);
  const Entity f = world.create();
  world.add<std::unique_ptr<int>>(f, std::make_unique<int>(9));
  world.add<std::unique_ptr<int>>(f, std::make_unique<int>(10));
  CHECK(**world.get<std::unique_ptr<int>>(f) == 10);
  Commands cmds;
  cmds.create(std::make_unique<int>(3));
  cmds.flush(world);
  CHECK(world.size() == 3);
}

TEST_CASE("each component is destroyed exactly once", "[world]") {
  Life::alive = 0;
  Life::low = 0;
  {
    World world;
    const Entity a = world.create(Life{1}, Position{0, 0});
    const Entity b = world.create(Life{2});
    world.add<Position>(b, Position{1, 1});
    world.remove<Life>(a);
    CHECK(Life::alive == 1);
    world.destroy(b);
    CHECK(Life::alive == 0);
    for (int i = 0; i < 50; ++i) {
      world.create(Life{i});
    }
    CHECK(Life::alive == 50);
    const Life replacement{99};
    const Entity c = world.create(Life{7});
    world.add<Life>(c, replacement);
    CHECK(world.get<Life>(c)->v == 99);
  }
  CHECK(Life::alive == 0);
  CHECK(Life::low == 0);
}

TEST_CASE("a throwing component constructor leaves the world unchanged", "[world]") {
  World world;
  const Entity e = world.create(Position{1, 2});
  const ThrowOnCopy bad{1};
  CHECK_THROWS_AS(world.create(Position{3, 4}, bad), std::runtime_error);
  CHECK(world.size() == 1);
  CHECK(world.archetype_count() == 1);
  CHECK(world.query<Position>().count() == 1);
  CHECK_THROWS_AS(world.add<ThrowOnCopy>(e, bad), std::runtime_error);
  CHECK(world.archetype_count() == 1);
  CHECK(world.get<ThrowOnCopy>(e) == nullptr);
  CHECK(world.get<Position>(e)->x == 1.0F);
  Life::alive = 0;
  CHECK_THROWS_AS(world.create(Life{5}, bad), std::runtime_error);
  CHECK(Life::alive == 0);
  CHECK(world.archetype_count() == 1);
  const Entity next = world.create(Position{5, 5});
  CHECK(next.index == 1);
  CHECK(world.size() == 2);
}

TEST_CASE("schedule runs systems in before and after order", "[schedule]") {
  std::vector<std::string> log;
  World world;
  Schedule schedule;
  schedule.add(
      "render", [&log](World&) { log.emplace_back("render"); }, SystemOrder{.before = {}, .after = {"physics"}});
  schedule.add("input", [&log](World&) { log.emplace_back("input"); }, SystemOrder{.before = {"physics"}, .after = {}});
  schedule.add("physics", [&log](World&) { log.emplace_back("physics"); });
  CHECK(schedule.size() == 3);
  schedule.run(world);
  CHECK(log == std::vector<std::string>{"input", "physics", "render"});
  CHECK(schedule.order() == std::vector<std::string>{"input", "physics", "render"});
}

TEST_CASE("schedule cycles and bad input throw ScheduleError", "[schedule]") {
  World world;
  Schedule cycle;
  const auto noop = [](World&) {};
  cycle.add("alpha", noop, SystemOrder{.before = {"beta"}, .after = {}});
  cycle.add("beta", noop, SystemOrder{.before = {"alpha"}, .after = {"gamma"}});
  cycle.add("gamma", noop, SystemOrder{.before = {}, .after = {"beta"}});
  try {
    cycle.run(world);
    FAIL("expected a cycle");
  } catch (const ScheduleError& err) {
    const std::string what = err.what();
    CHECK(what.find("alpha") != std::string::npos);
    CHECK(what.find("beta") != std::string::npos);
    CHECK(what.find("gamma") != std::string::npos);
    CHECK(err.code() == "schedule");
  }
  Schedule linked;
  linked.add("a1", noop, SystemOrder{.before = {"a2"}, .after = {}});
  linked.add("a2", noop, SystemOrder{.before = {"a1", "between"}, .after = {}});
  linked.add("between", noop, SystemOrder{.before = {"b1"}, .after = {}});
  linked.add("b1", noop, SystemOrder{.before = {"b2"}, .after = {}});
  linked.add("b2", noop, SystemOrder{.before = {"b1"}, .after = {}});
  CHECK_THROWS_WITH(linked.order(), Catch::Matchers::EndsWith(": a1, a2, b1, b2"));
  Schedule self;
  self.add("loop", noop, SystemOrder{.before = {"loop"}, .after = {}});
  CHECK_THROWS_AS(self.order(), ScheduleError);
  Schedule unknown;
  unknown.add("a", noop, SystemOrder{.before = {"missing"}, .after = {}});
  CHECK_THROWS_AS(unknown.order(), ScheduleError);
  Schedule dup;
  dup.add("a", noop);
  CHECK_THROWS_AS(dup.add("a", noop), ScheduleError);
  CHECK_THROWS_AS(dup.add("", noop), ScheduleError);
  CHECK_THROWS_AS(dup.add(std::string(129, 'x'), noop), ScheduleError);
  CHECK_THROWS_AS(dup.add("b", nullptr), ScheduleError);
  Schedule many;
  for (std::size_t i = 0; i < Schedule::kMaxSystems; ++i) {
    many.add(std::to_string(i), noop);
  }
  CHECK_THROWS_AS(many.add("one-more", noop), ScheduleError);
}

TEST_CASE("error messages are capped", "[errors]") {
  const EcsError err("code", std::string(500, 'x'));
  CHECK(std::string(err.what()).size() == 200);
  CHECK(err.code() == "code");
  CHECK(StructuralChangeError().code() == "structural_change");
}

namespace {

/// Prints the time of a query loop and of a plain vector loop; it asserts nothing about time.
void print_timing_comparison() {
  constexpr int kEntities = 100000;
  constexpr int kRounds = 100;
  World world;
  std::vector<std::pair<Position, Velocity>> plain;
  for (int i = 0; i < kEntities; ++i) {
    world.create(Position{0, 0}, Velocity{1, 1});
    plain.emplace_back(Position{0, 0}, Velocity{1, 1});
  }
  const auto t0 = std::chrono::steady_clock::now();
  for (int r = 0; r < kRounds; ++r) {
    world.query<Position, const Velocity>().each([](Position& p, const Velocity& v) { p.x += v.x; });
  }
  const auto t1 = std::chrono::steady_clock::now();
  for (int r = 0; r < kRounds; ++r) {
    for (auto& item : plain) {
      item.first.x += item.second.x;
    }
  }
  const auto t2 = std::chrono::steady_clock::now();
  std::cout << "ecs each: " << std::chrono::duration<double, std::milli>(t1 - t0).count()
            << " ms, vector of structs: " << std::chrono::duration<double, std::milli>(t2 - t1).count()
            << " ms, checksum " << plain.front().first.x << "\n";
}

}  // namespace

TEST_CASE("timing comparison prints its numbers", "[.][benchmark]") { print_timing_comparison(); }
