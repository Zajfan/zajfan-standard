# Changelog
All notable changes to the Zajfan Standard Hub (`zajfan-standard`) are documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.0.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [1.2.0] - 2026-10-30

### Added
- **§2.3 Domain Vocabulary Exception:** Formal list of audio/systems terms exempt from the `*Manager`/`*Helper` ban (`Transport`, `Timeline`, `Mixer`, `VoiceScheduler`, `Scheduler`, `Registry`, `Dispatcher`); test criterion for domain vocabulary approval.
- **§2.4 Namespace Hierarchy Convention:** Documented `project::engine::` / `project::app::` / `project::app::subsystem::` layering rule; C++17 nested namespace syntax required; depth limit and SoC enforcement.
- **§6.3 Real-Time Audio Discipline:** Hard real-time callback contract (no alloc, no mutex, no I/O, no UI, bounded execution); `std::span<float>` and `alignas(32)` buffer patterns; lock-free SPSC transport command queue; deterministic unit-test requirement for DSP code.
- **§6.1 C++26 update:** Upgraded from C++20/C++23 to C++26 as the canonical standard; mandated `std::expected<T,E>`, `std::span<T>`, `std::optional<T>`; `[[nodiscard]]` on all `Result`-returning functions.
- **§8 Sanitizer Gate:** Added `-fsanitize=thread` (TSan) requirement for real-time audio debug builds.

### Changed
- C++ audit sheet updated: C++26 target, five new audit checks (span, nodiscard, SIMD alignment, TSan, real-time callback section).

## [1.1.0] - 2026-10-04

### Added
- Root uniform repository anatomy (`.editorconfig`, `.gitignore`, `LICENSE`, `CHANGELOG.md`, `scripts/`).
- Multi-crate Rust blueprint reference (`blueprints/rust/crates/{core,cli}`).
- Contract-first Service blueprint reference (`blueprints/service/`) with OpenAPI 3.1 specification, pure domain layer, and transport shell.
- TypeScript blueprint (`blueprints/typescript/`) with strict typing, branded IDs, Zod perimeter validation, and test suite.
- Python blueprint (`blueprints/python/`) with modern Python 3.11+ type annotations, frozen dataclasses, Result pattern, and pytest invariants.
- C# / .NET 8 blueprint (`blueprints/csharp/`) with `ReadOnlySpan<byte>` zero-allocation parsing, file-scoped namespaces, and nullable reference types.
- Modern target-based CMake configuration (`CMakeLists.txt`), `.clang-format`, and `.clang-tidy` for `blueprints/cpp/`.
- Architectural documentation and ADR 0001 in `docs/`.

## [1.0.0] - 2026-06-10

### Added
- Master Architectural Constitution (`ZAJFAN_ENGINEERING_STANDARD.md`) codifying the 11 Pillars.
- Hand-audit rubrics (`rubrics/universal_rubric.md`, `cpp_audit_sheet.md`, `rust_audit_sheet.md`, `language_security_audit.md`, `typescript_audit_sheet.md`, `python_audit_sheet.md`, `csharp_dotnet_audit_sheet.md`, `shell_devops_audit_sheet.md`).
- Living ecosystem ledger (`project_ledger.md`).
- Baseline C++ and Rust reference blueprints.
