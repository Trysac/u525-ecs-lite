# ecs-lite

Archetype-based entity component system in C++20 with typed queries, deferred changes and stable entity handles, without macros.

Small simulations need fast loops over components, but the large ECS libraries bring macros, code generation or a whole engine. ecs-lite is a header-and-source library in namespace `trysac::ecs_lite` that depends only on the C++ standard library.

## Installation

The package is not published. Use it from the repository with CMake:

```cmake
add_subdirectory(u525-ecs-lite)
target_link_libraries(my_app PRIVATE trysac::ecs_lite)
```

## Usage

```cpp
#include <trysac/ecs_lite/world.hpp>
using namespace trysac::ecs_lite;
struct Position { float x, y; };
struct Velocity { float x, y; };
int main() {
  World world;
  world.create(Position{1, 2}, Velocity{3, 4});
  world.query<Position, const Velocity>().each([](Position& p, const Velocity& v) { p.x += v.x; p.y += v.y; });
}
```

## API summary

- `World`: `create(...)`, `destroy(e)` (returns bool), `add<T>(e, value)`, `remove<T>(e)` (returns bool), `get<T>(e)` (pointer or `nullptr`), `has<T>(e)`, `alive(e)`, `size()`, `archetype_count()`, `iterating()`.
- `Entity`: `{index, generation}`. A destroyed slot is reused with a new generation, so an old handle is no longer alive.
- `Query`: `world.query<A, const B>().without<C>()` with `each(f)` (`f` may take `Entity` first), `chunks(f)` (one `std::span` per component, per archetype) and `count()`.
- `Commands`: `create`, `destroy`, `add<T>`, `remove<T>` record changes; `flush(world)` applies them in the recorded order and `clear()` drops them.
- `Schedule`: `add(name, fn, SystemOrder{.before = {...}, .after = {...}})`, `order()`, `run(world)`.

## Errors

All errors derive from `EcsError`, which has a stable `code()`:

- `StructuralChangeError` (`structural_change`): a structural change was attempted while a query is iterating. Record the change with `Commands` instead.
- `StaleEntityError` (`stale_entity`): the entity handle is not alive.
- `ScheduleError` (`schedule`): duplicate or empty system name, missing function, unknown reference, or a dependency cycle. The message lists the systems on the cycle.
- `capacity_exceeded`: `World` reached its entity limit.
- `command_limit`: `Commands` reached its limit.

## Limits and options

- `World(max_entities)`: default 2^24 entities.
- `Commands(max_commands)`: default 2^20 recorded commands.
- `Schedule`: at most 4096 systems (`Schedule::kMaxSystems`), each name 1 to 128 characters.
- Error messages are cut to 200 characters.
- Components must be move constructible and move assignable; move constructors should be `noexcept`.
- Systems run on one thread.

## How to verify

```
cmake -P scripts/configure.cmake
cmake -P scripts/check.cmake
```

The second command runs every gate: format, build with warnings as errors, clang-tidy, tests with coverage, documentation and secret scans. A timing comparison between a query loop and a plain vector loop prints its numbers, asserts nothing, and is hidden by default; run `build/unit_tests "[benchmark]"` after a build to see it (the build directory depends on the preset). No timing number is quoted here.

## Security

See [docs/SECURITY.md](docs/SECURITY.md) for the threat model and its limits.

## Documentation

See `docs/ARCHITECTURE.md`, `docs/TESTING.md` and `docs/STACK.md`.

## License

MIT.
