# Testing

## Running

```sh
cmake -P scripts/check.cmake -- tests   # Catch2 tests under llvm-cov
cmake -P scripts/check.cmake            # every gate, as CI and the factory run it
```

## Test files

Tests live in `tests/`, linked into one Catch2 executable.

- `tests/text_test.cpp`: unit tests of the public API. It covers creation and `get`/`has` (including the acceptance example), slot reuse with new generations, `add`/`remove` keeping other components, typed errors for stale handles and bad arguments, `each` with and without `without<>`, `chunks` span shape, `StructuralChangeError` inside `each` and `Commands` ordering and limits, move-only components, each component destroyed exactly once (a type that counts its lives), a throwing constructor leaving the world unchanged (`ThrowOnCopy`), `Schedule` ordering, cycles and invalid input, error message capping, and a hidden `[.][benchmark]` case that prints timings without asserting any.
- `tests/text_properties_test.cpp`: a model-based property test that runs 10000 random create, destroy, add, remove and stale-handle operations, compared with a `std::map` model, for 100 fixed seeds, checking `size()`, `archetype_count()`, `alive()`, `get` and `query` counts.

The file names keep the template's `text` names; the content is the library tests described above.

## Policy

- Line coverage of the library (`include/` and `src/`, measured by llvm-cov) is checked by the gate against the threshold set in `scripts/check.cmake`.
- Tests exercise the public API and assert returned values, thrown exception types and error codes.
- Tests are deterministic: the property test uses fixed seeds, and the suite uses no network and no wall clock for assertions.

## Tiers

No test is currently tagged `[conformance]`; all tests run in the local tier.

## Layout

Tests live in `tests/`, one `*_test.cpp` file per area. Fixtures and golden files go in `tests/fixtures/` (none exist yet); tests open them relative to the repository root.
