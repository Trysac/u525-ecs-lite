# Project record

## Objective

Provide an archetype-based entity component system in C++20 with typed queries, deferred changes and stable entity handles, without macros, so that small simulations get fast loops over components without a large ECS library, code generation or a whole engine.

## Scope

- In scope: the public API documented in [README.md](../README.md): `World`, `Entity`, `Query`, `Commands`, `Schedule`, and the typed errors `StructuralChangeError`, `ScheduleError` and their base `EcsError`.
- Out of scope: running systems in several threads, saving the world, rendering and events; anything that needs dependencies or I/O without an accepted ADR.

## Timeline

| Date | Event                                                 |
| ---- | ----------------------------------------------------- |
| 2026 | Repository created from the factory utility template. |

## Effort metrics

Measured values only; a value that has not been measured stays "pending measurement".

| Metric                  | Value               |
| ----------------------- | ------------------- |
| Tokens (input / output) | 1037202 / 107838    |
| Hours (human)           | pending measurement |
| Cost (USD)              | 1.0146              |
