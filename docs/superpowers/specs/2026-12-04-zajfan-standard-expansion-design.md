# Zajfan Standard Expansion — Design Spec
**Date:** 2026-12-04  
**Author:** Zajfan (`zajferx`)  
**Status:** Approved — Ready for Implementation  
**Version target:** 2.0.0

---

## 1. Problem Statement

The Zajfan Engineering Standard v1.2.0 has three structural gaps:

1. **Rust coverage is critically thin.** The `rust_audit_sheet.md` is ~29 lines covering only 3 sections. It does not address async/concurrency, advanced type system patterns, performance/systems depth, FFI safety, `no_std`, or testing verification tooling. Any Rust audit conducted today against the current sheet is incomplete.

2. **No architecture-level standards exist.** The standard governs code quality within files and modules but has no authoritative document on distributed systems design, software architecture patterns (Hexagonal, CQRS, Event Sourcing, DDD), API contracts, CI/CD pipeline design, observability, or security architecture at the systems level.

3. **Language matrix is incomplete.** The ecosystem spans C#, Go, SQL, HTML/CSS, Kotlin/Java, Swift, Lua, Zig, C, WASM, shaders (GLSL/HLSL/WGSL), and COBOL. None of these have rubrics. C# has a blueprint but no audit sheet.

---

## 2. Goals

- Rebuild the Rust audit sheet to parity with the C++ sheet (~250+ lines, 12 sections).
- Create a `docs/architecture/` folder with 8 per-topic architecture documents and a corresponding rubric.
- Add rubrics and blueprints for all missing languages, staged by ecosystem priority.
- Keep every new artifact consistent with the existing 11-Pillar structure — new rubrics reference pillar numbers, new architecture docs extend (not contradict) existing pillars.

---

## 3. Non-Goals

- Rewriting the main `ZAJFAN_ENGINEERING_STANDARD.md` from scratch (only targeted expansion of Pillar 6.1).
- Automated tooling or CI integrations (the standard remains a hand-audit document).
- Project-specific configuration files (rubrics describe what to check, not how to configure each project's toolchain).

---

## 4. Phased Delivery Plan

### Phase 1 — Rust Rebuild *(fixes the stated pain point first)*

**Files changed:**
- `rubrics/rust_audit_sheet.md` — full rebuild
- `ZAJFAN_ENGINEERING_STANDARD.md` — Pillar 6.1 gains `§ Rust-Specific Discipline` subsection
- `blueprints/rust/` — expanded with three-crate workspace (`domain`, `adapters`, `cli`)

**Rust audit sheet — 12 sections:**

| # | Section | Scope |
|---|---|---|
| 1 | Workspace & Crate Topology | Focused crates; domain crate has zero async runtime deps; `Cargo.toml` workspace inheritance; feature flag discipline |
| 2 | State & Type Modeling | Exhaustive enums; newtype/branded types; GATs; `impl Trait` vs `dyn Trait` decision rule; associated type patterns |
| 3 | Ownership & Lifetime Discipline | Lifetime param naming (`'src`, `'arena`); avoiding `'static` overuse; self-referential struct prohibition; `Pin<T>` only when truly needed |
| 4 | Async & Concurrency Patterns | Domain logic stays sync; Tokio only in adapters layer; `Arc<Mutex<T>>` vs `Arc<RwLock<T>>` vs channels decision matrix; `tokio::spawn` task naming; `select!` cancellation safety |
| 5 | Trait Design | Single verb-family cohesion per trait; `#[must_use]` on all fallible returns; sealed traits for public API stability; blanket impl discipline |
| 6 | Error Hierarchy | `thiserror` in lib crates; `anyhow`/`miette` only at binary boundary; error enum variants carry minimum context; `#[from]` annotation rules |
| 7 | `unsafe` Block Discipline | Every `unsafe` block has a `// SAFETY:` proof comment; smallest possible scope; `#[deny(unsafe_code)]` in domain crates |
| 8 | FFI Safety Contracts | `#[repr(C)]` on all extern types; `CStr`/`CString` discipline; panic-across-FFI boundary prohibition; `extern "C"` naming |
| 9 | Performance & Systems | `no_std` checklist; SIMD via `std::arch` behind feature flags; custom allocators annotated; `#[inline]` rules; `Cow<'_, T>` for zero-copy APIs |
| 10 | Testing & Verification | Unit test naming standard; `proptest` for invariant properties; `cargo-fuzz` for parser entry points; `criterion` for regression benchmarks; `miri` for `unsafe` validation |
| 11 | Documentation & Rustdoc | Every `pub` item has a one-line summary; `# Errors` and `# Panics` sections mandatory; `# Examples` for entry-point functions |
| 12 | Supply Chain & Tooling | `cargo clippy --workspace -- -D warnings`; `cargo audit`; `cargo deny` for license policy; `rustfmt.toml`; `cargo msrv` pin |

**Main standard expansion (Pillar 6.1 `§ Rust-Specific Discipline`):**
- Sync-domain / async-adapters split as a first-class rule
- Three-crate workspace pattern as the canonical structure
- The `unsafe` proof-comment contract
- Error tier mapping to `thiserror` / `anyhow` / `miette`

**Blueprint expansion (`blueprints/rust/crates/`):**
- `domain/` — pure sync logic, no Tokio dep
- `adapters/` — Tokio, DB, HTTP, `thiserror` errors
- `cli/` — binary entrypoint, `anyhow` at boundary
- Existing `src/lib.rs` preserved

---

### Phase 2 — Architecture Docs *(language-agnostic, highest conceptual value)*

**New directory:** `docs/architecture/`

**Files created:**

#### `docs/architecture/README.md`
Index and navigation for all architecture topics. Cross-references relevant Pillars in the main standard.

#### `docs/architecture/system-architecture.md`
- Service boundary rules: bounded context = one deployable unit
- Synchronous vs async communication decision matrix (latency budget, failure isolation)
- CAP theorem as a *design input*, not a post-hoc label — pick CP or AP before writing code
- Event-driven topology: pub/sub, event sourcing, outbox pattern
- Back-pressure and circuit-breaker placement rules
- Sidecar/proxy patterns — when justified vs over-engineering

#### `docs/architecture/software-patterns.md`
- **Hexagonal Architecture:** port = interface owned by domain; adapter = implementation owned by infra; domain never imports adapters
- **Clean/Onion Architecture:** dependency arrow rule — always points inward
- **CQRS:** when to split read/write models; projection discipline; eventual consistency contracts
- **Event Sourcing:** event schema versioning; snapshot strategy; event store as append-only log
- **DDD Tactical Patterns:** Aggregate root rules; value object vs entity; domain event publication discipline
- **Anti-pattern catalogue:** anemic domain model; god service; shared database across services

#### `docs/architecture/api-design.md`
- REST: resource naming, HTTP verb semantics, status code contract, versioning strategy (`/v1/` prefix, never header-based)
- gRPC: proto file ownership, breaking vs non-breaking change rules, streaming decision matrix
- GraphQL: schema-first mandate, N+1 prohibition (DataLoader required), mutation error modeling
- OpenAPI: spec-first mandate — contract stored in `docs/api/`, never generated from implementation
- Pagination: cursor-based mandatory for >1K result sets; offset limited to internal tooling
- Idempotency keys on all mutating endpoints

#### `docs/architecture/database-architecture.md`
- Schema naming conventions (snake_case, no reserved words, explicit FK/index naming)
- Migration discipline: forward-only, numbered, never destructive without rollback migration
- Indexing rules: index every FK; composite index order (highest-cardinality first)
- Soft-delete prohibition — use event log or status enum
- CQRS read model design: denormalized projection tables owned by writing service
- Connection pool sizing formula + timeout/retry contract

#### `docs/architecture/cicd-pipeline.md`
- Pipeline stage contract: `lint → test → build → package → scan → deploy`
- Artifact immutability: a built artifact is never rebuilt for a different environment
- GitOps mandate: environment state is a git commit, never a manual apply
- Feature flag architecture: short-lived, tied to a ticket, removed with the ticket
- Deployment strategies: blue/green for stateless; rolling for stateful; canary for high-risk
- Rollback SLA: any deploy reversible within 5 minutes

#### `docs/architecture/observability.md`
- Structured logging: JSON only in production; `tracing` (Rust) / `structlog` (Python) / `pino` (TS)
- Three mandatory log fields on every line: `correlation_id`, `service`, `severity`
- Metrics: RED method (Rate, Errors, Duration) for every service entry point
- Distributed tracing: W3C TraceContext propagation; span naming convention
- Alerting: alert on symptoms (latency, error rate), not causes (CPU%) — SLO-driven
- No PII in logs, metrics labels, or trace attributes

#### `docs/architecture/security-architecture.md`
- Threat modeling: STRIDE per service boundary before implementation
- Zero-trust: every service-to-service call authenticated (mTLS or signed JWT); no internal trust zones
- Secrets management: nothing in env vars directly — secrets injected via vault at runtime
- OWASP Top 10 as a pre-ship checklist (extends Pillar 10)
- SBOM generated per release; CVE gate in CI
- Audit log: every mutation of privileged data writes an immutable audit event

#### `docs/architecture/repository-topology.md`
*Extends Pillar 1 — does not replace it.*
- Monorepo vs polyrepo decision matrix: shared tooling/library code → monorepo; independent deployment cadence → polyrepo
- Dependency graph rules: no circular deps; enforced by `cargo deny` / `nx` / `turborepo`
- Versioning strategy per tier: Tier 0–1 = semver locked; Tier 2–3 = independent semver
- Changelogs: Keep-a-Changelog from conventional commits; one per deployable unit

**New rubric:** `rubrics/architecture_audit_sheet.md`  
8 sections (one per architecture doc), each with 4–6 binary pass/fail questions. Same format as `cpp_audit_sheet.md`.

---

### Phase 3 — Tier 1 Language Rubrics *(highest frequency in Nexus ecosystem)*

**Files created/expanded:**

#### `rubrics/csharp_dotnet_audit_sheet.md` *(expanded)*
9 sections: Nullable & Type Safety; Async Discipline; Memory & Allocation; DI & Configuration; EF Core Discipline; API Design; Source Generation & Reflection; Testing; Tooling.

Key rules: `#nullable enable` project-wide; `CancellationToken` on every async call; no `.Result`/`.Wait()`; `Span<T>`/`Memory<T>` for buffer APIs; `IOptions<T>` for config; no lazy loading in EF Core; `ProblemDetails` RFC 7807 for errors; `System.Text.Json` over Newtonsoft; `TreatWarningsAsErrors`.

#### `rubrics/go_audit_sheet.md` *(new)*
9 sections: Package & Module Discipline; Error Handling; Interface Design; Goroutine Lifecycle; Channel Discipline; Context Propagation; Struct & Embedding; Testing; Tooling.

Key rules: interfaces defined at consumer; `context.Context` always first param; `errors.Is`/`errors.As` over string matching; `errgroup` for fan-out; `t.Parallel()` on all unit tests; `go test -race` in CI.

#### `rubrics/sql_database_audit_sheet.md` *(new)*
8 sections: Schema Naming; Primary Keys; Null Discipline; Timestamps; Migrations; Index Strategy; Query Safety; Soft-Delete Prohibition.

Key rules: UUIDv7 or `BIGSERIAL` PKs; `TIMESTAMPTZ NOT NULL DEFAULT now()`; forward-only numbered migrations; `EXPLAIN ANALYZE` required for new queries on tables >100K rows; `statement_timeout` on every query.

#### `rubrics/html_css_audit_sheet.md` *(new)*
8 sections: Semantic HTML; Accessibility (WCAG 2.1 AA); Forms; Design Tokens; Layout & Responsiveness; CSS Hygiene; Performance; Color Contrast.

Key rules: one `<h1>` per page; every `<input>` has a `<label>`; all colors/spacing via CSS custom properties; mobile-first `min-width` breakpoints; 4.5:1 contrast for normal text; no `!important` except documented utilities.

**New blueprint:** `blueprints/go/`
- `cmd/service/main.go` — entrypoint only (wire deps, start server)
- `internal/domain/` — pure business logic, zero framework imports
- `internal/adapters/` — HTTP handlers, DB repositories
- `internal/ports/` — interface definitions (owned by domain)
- `docs_adr/0001-template.md`

---

### Phase 4 — Tier 2–3 Language Rubrics *(completing the matrix)*

**Files created:**

#### `rubrics/kotlin_java_audit_sheet.md`
8 sections covering Kotlin null safety, value modeling with sealed classes, coroutine scope discipline, extension function rules, Java 17+ idioms (records, sealed interfaces), Gradle Kotlin DSL, testing with JUnit 5 + AssertJ.

#### `rubrics/swift_audit_sheet.md`
8 sections covering value vs reference type decision, optional discipline (no `!` in production), Swift 5.5+ concurrency (`actor`, `async/await`, `@MainActor`), protocol-oriented design, memory management (`[weak self]`), error handling (`throws` vs `Result`), SwiftUI/UIKit boundary rules.

#### `rubrics/lua_audit_sheet.md`
8 sections covering module return-table pattern, global state prohibition, `pcall`/`xpcall` error handling, metatable discipline, coroutine lifecycle, game engine per-frame allocation rules, LuaJIT compatibility, `busted` testing.

#### `rubrics/zig_audit_sheet.md`
8 sections covering allocator threading, error unions and `errdefer`, comptime discipline, defer/cleanup patterns, no hidden control flow, C interop isolation (`c.zig` shim), `build.zig` as sole build entry point, `std.testing` + fuzz targets.

#### `rubrics/c_audit_sheet.md`
8 sections covering C11 compliance, header discipline, const correctness, `size_t`/`ptrdiff_t`/`uintN_t` type discipline, memory ownership rules, static analysis (`-Wall -Wextra -Wpedantic -Wconversion -Werror`), UB prohibition, build reproducibility.

#### `rubrics/wasm_audit_sheet.md`
7 sections covering linear memory sizing, host–guest interface via WIT, WASI capability discipline, `wasm-pack` rules for Rust→WASM, security boundary (no raw host pointers), `wasm-opt` size optimization, `wasmtime`/`wasmer` headless testing.

#### `rubrics/shader_audit_sheet.md` *(GLSL / HLSL / WGSL unified)*
8 sections covering precision/type discipline per API, branching prohibition on hot paths (use `mix`/`select`), central binding layout file, coordinate convention documentation, texture sampling rules, `glslangValidator`/`dxc`/`naga` validation in CI, push-constant vs UBO vs SSBO decision, cross-API portability via `naga`/`spirv-cross`.

#### `rubrics/cobol_audit_sheet.md`
9 sections covering division structure, naming discipline, PIC clause rules, `WORKING-STORAGE` vs `LOCAL-STORAGE`, file I/O with `FILE STATUS` checks, control flow (`EVALUATE` over nested `IF`, no `GO TO` except error exits), error handling (centralised `9000-ERROR-HANDLER`), modernisation via JSON `GENERATE`/`PARSE`, GnuCOBOL tooling.

---

## 5. Consistency Rules for All New Artifacts

Every new rubric and architecture doc must comply with:

1. **Pillar cross-references:** Each checklist item cites the Pillar(s) it enforces (e.g., `*(Pillars 4 & 5)*`).
2. **Format parity:** Rubric sections use the same `- [ ] **Question?** *Fix/Check: action.*` format as `cpp_audit_sheet.md`.
3. **No duplication of Pillar content:** Language rubrics enforce pillar rules; they do not restate them. If a rule is universal (naming, guard clauses, error modeling), the rubric item references the Pillar rather than re-explaining it.
4. **Architecture docs are prescriptive, not descriptive:** Each doc states the rule and the rationale, not a survey of options.
5. **Version bump:** Completion of all four phases advances the standard from v1.2.0 → v2.0.0 in `ZAJFAN_ENGINEERING_STANDARD.md` and `CHANGELOG.md`.

---

## 6. File Delivery Summary

| Phase | New Files | Modified Files |
|---|---|---|
| 1 | `blueprints/rust/crates/` (3 crates) | `rubrics/rust_audit_sheet.md`, `ZAJFAN_ENGINEERING_STANDARD.md` |
| 2 | `docs/architecture/` (9 files), `rubrics/architecture_audit_sheet.md` | — |
| 3 | `rubrics/go_audit_sheet.md`, `rubrics/sql_database_audit_sheet.md`, `rubrics/html_css_audit_sheet.md`, `blueprints/go/` | `rubrics/csharp_dotnet_audit_sheet.md` |
| 4 | `rubrics/kotlin_java_audit_sheet.md`, `rubrics/swift_audit_sheet.md`, `rubrics/lua_audit_sheet.md`, `rubrics/zig_audit_sheet.md`, `rubrics/c_audit_sheet.md`, `rubrics/wasm_audit_sheet.md`, `rubrics/shader_audit_sheet.md`, `rubrics/cobol_audit_sheet.md` | — |
| All | `CHANGELOG.md`, `README.md` (updated directory layout) | `ZAJFAN_ENGINEERING_STANDARD.md` (version bump to 2.0.0) |

**Total:** ~32 files created or modified across 4 phases.

---

*Spec written and ratified. Implementation proceeds via the writing-plans skill.*
