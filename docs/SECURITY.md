# Security notes

## Threat model

`ecs-lite` is a pure library without I/O. It takes component values and callbacks from the caller and keeps them in memory. It is not thread-safe: a `World` is used from one thread at a time.

Defended:

- **Stale handles**: a destroyed entity's handle is rejected by its generation; `add` and `remove` on it throw `StaleEntityError`, and `alive` returns false.
- **Structural corruption during iteration**: creating, destroying, adding or removing inside a running query throws `StructuralChangeError`, and `Commands::flush` refuses to run while a query iterates.
- **Failing constructors**: when a component constructor throws in `create`, `add` or `remove`, the columns are rolled back and the world keeps its previous state.
- **Resource exhaustion**: `World` stops at its entity limit (default 2^24) with `capacity_exceeded`, `Commands` stops at its limit (default 2^20) with `command_limit`, and `Schedule` rejects more than 4096 systems and names longer than 128 characters.
- **Oversized messages**: error messages are cut to 200 characters.

Not defended:

- **Throwing moves**: if a component move constructor throws partway through a structural change, the world state is not restored. Component moves should be `noexcept`.
- **Concurrent use**: the library has no locks; concurrent access to one `World`, or running systems in several threads, is unsupported.
- **Caller-supplied callbacks**: the library does not sandbox or validate what a query, command or system callback does.
- **Hostile component types**: the library trusts the component types it is given.

## Supply chain and tooling

- **Supply chain**: a compromised dependency, vcpkg port or CI action. Mitigation: standard library only, every vcpkg port pinned by `vcpkg.json`'s `builtin-baseline` and each direct dependency by an exact override, OSV advisories over the upstream release of every installed port and OSV-Scanner over the repository in the gates, Dependabot weekly updates, actions pinned by commit SHA, minimal workflow permissions.
- **Leaked secrets**: tokens committed by mistake. Mitigation: `gitleaks` runs in the local gates and in CI; `.env` files are git-ignored.
- **Memory and injection bugs**: buffer overflows, format strings, command injection. Mitigation: clang-tidy (bugprone, cert, clang-analyzer and cppcoreguidelines checks) and the compiler with warnings as errors, and the factory's Semgrep rules (`.semgrep/factory-rules.yml`, `nosemgrep` ignored): no `system`/`popen`, no unbounded `strcpy`/`sprintf`, no non-literal format strings.

## Publishing

Releases are git tags; publishing to a vcpkg registry or ConanCenter needs a maintainer account and a reviewed port, which are never stored in the repository.

To report a vulnerability, see [SECURITY.md](../SECURITY.md).
