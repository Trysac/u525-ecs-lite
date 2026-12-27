# Architecture

`ecs-lite` is a small archetype-based entity component system in C++20 (namespace `trysac::ecs_lite`). It uses no macros, no code generation and no dependency outside the standard library.

## Data layout

- An **archetype** holds all entities that have exactly the same set of component types. Each component type has one contiguous column (a typed column behind a small virtual interface), plus a vector with the entity of each row. Component ids are sorted within an archetype and looked up by binary search.
- A **World** keeps archetypes in a `std::map` keyed by the sorted component ids, a slot table (generation, archetype pointer, row) and a free list of slot indices. Component ids are assigned per world from `std::type_index`, so there is no global state.
- An **Entity** is `{index, generation}`. Destroying an entity clears its slot's archetype and bumps the slot's generation, so old handles are no longer alive. Freed slots are reused from the free list.
- `add` and `remove` move the entity to another archetype: shared components are moved into the destination columns, then the source row is removed. Removing a row swaps the last row in and patches the moved entity's slot.

## Safety rules

- `create`, `add` and `remove` build the new row first and roll the columns back when a component constructor throws; a freshly created archetype is dropped in that case, so the world keeps its previous state. This guarantee assumes component moves do not throw. If a move throws partway through a structural change, the world state is not restored.
- Every running query holds an iteration guard. Structural changes (`create`, `destroy`, `add`, `remove`) then throw `StructuralChangeError`. `Commands` records closures and `flush` applies them in recorded order. `flush` refuses to run while a query iterates and keeps the commands.
- Limits: `World(max_entities)` (default 2^24), `Commands(max_commands)` (default 2^20), at most 4096 systems of at most 128 characters in a `Schedule`. Error messages are cut to 200 characters.

## Queries

`Query<Ts...>` matches archetypes that contain every listed component and none of the excluded ones (`without<...>()`). `each` calls the callback per entity, optionally with the `Entity` first. `chunks` calls the callback once per matching archetype with one `std::span` per component; the spans have equal length. `const T` marks read-only access.

## Schedule

`Schedule` orders systems with Kahn's algorithm over the `before` and `after` relations. Ties keep registration order. A reference to an unknown system or a cycle throws `ScheduleError`; a cycle error lists only the systems on the cycle. Systems run on one thread.

## Errors

Every error derives from `EcsError` with a stable `code()`: `structural_change`, `stale_entity`, `schedule`, `capacity_exceeded`, `command_limit`.

## Out of scope

Running systems in several threads, saving a world, rendering and events.
