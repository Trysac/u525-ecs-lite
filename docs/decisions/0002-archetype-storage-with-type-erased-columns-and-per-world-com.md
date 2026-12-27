# Archetype storage with type-erased columns and per-world component ids

Status: accepted (generated, pending human review)

## Context

The library must give fast loops over components, stable handles, typed queries and strong exception safety, in C++20 with no macros, no code generation and no dependency.

## Decision

Entities with the same component set share an archetype, which stores one std::vector<T> per component behind a small virtual column interface. Component ids come from std::type_index and are assigned inside each World, so there is no global registry. Structural changes throw while a query iterates, and Commands records closures that flush applies in order. Operations that add values build the new row first and roll it back on exceptions.

## Consequences

Queries touch contiguous memory and chunks can expose std::span. Moving an entity between archetypes costs one move per component. Virtual calls happen only on structural changes, not in query loops. Components must be move constructible and move assignable, and bool is rejected because of vector<bool>. Component moves must not throw, because a throwing move in the middle of add or remove is not rolled back. RTTI is required.
