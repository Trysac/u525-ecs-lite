# Changelog

All notable changes to this project are documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/), and this project
adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [Unreleased]

### Added

- Add the archetype-based ECS `ecs-lite`: `World`, `Entity`, `Query` (`each`, `chunks`, `without`), `Commands`, `Schedule` and typed errors.
- Initial project structure from the factory utility template.

### Fixed

- A cycle error no longer names a system that only sits between two cycles.
