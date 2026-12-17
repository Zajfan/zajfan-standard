# Universal Hand-Audit Rubric
**Version:** 2.0.0
**Reference:** Zajfan Engineering Standard §1–§12 (all pillars)
**Methodology:** Hand-inspection by the architect. No blind auto-fixing scripts.
**Scope:** Applies to every language and codebase. For language-specific depth, follow the cross-references to the per-language audit sheets after completing this rubric.

---

## Pre-Inspection Setup

Before opening the first file, run the following commands to understand the shape of the codebase:

```bash
# 1. Check working tree state — no uncommitted changes should be on the branch under review
git status

# 2. Survey file sizes — files over 500 lines need a split review
find src -name "*.rs" -o -name "*.cpp" -o -name "*.ts" -o -name "*.py" -o -name "*.cs" \
  | xargs wc -l 2>/dev/null | sort -rn | head -20

# 3. Run the mechanical gate first — if linting fails, the review ends here
# Rust:       cargo clippy --workspace -- -D warnings && cargo test --workspace -- --quiet
# TypeScript: pnpm tsc --noEmit && npx biome check src/
# Python:     ruff check src/ && mypy --strict src/
# C++:        cmake --build build --target all && ctest --test-dir build
# C#:         dotnet build && dotnet test

# 4. Check for security vulnerabilities
# Rust:   cargo audit
# JS/TS:  pnpm audit --audit-level=high
# Python: pip-audit
# C#:     dotnet list package --vulnerable
```

**Stop the review if the mechanical gate fails.** A codebase that does not compile cleanly or has CVEs is not ready for architectural review.

---

## Part 1: Universal Inspection Checklist (All Languages)

Work through this checklist file-by-file, top-to-bottom in each file.

### 1. Repository Topology & Root Hygiene (§1)

| Check | Pass Condition | Fail Signal |
| :--- | :--- | :--- |
| Root anatomy matches the standard layout | `docs/`, `src/`, `tests/`, `scripts/` present; no loose files | Scratch `.py`/`.sh`/`.md` files at root; `temp_*`, `test_fix_*`, `old_*` directories |
| `docs/adr/` exists with at least one ADR | Architecture decisions are recorded in numbered ADRs | No ADRs; major technical decisions undocumented |
| `CHANGELOG.md` follows Keep-a-Changelog | Versions are dated, entries are categorized (Added/Changed/Fixed/Removed) | Changelog is empty, missing, or uses freeform prose |
| No ambient scripts at repository root | Only `README.md`, `LICENSE`, lockfiles, and config files | `run.sh`, `deploy_v2_FINAL.sh`, `scratch.py` at root |

---

### 2. Boundary Validation (§6.4, §10)

| Check | Pass Condition | Fail Signal |
| :--- | :--- | :--- |
| All HTTP request bodies are schema-validated before reaching domain logic | Zod `.safeParse()` / Pydantic `model_validate()` / Serde `#[deny_unknown_fields)]` at the handler layer | `JSON.parse(body) as MyType` / `body as dict` passed directly to business functions |
| File inputs have size ceilings before reading | `if size > MAX: return Err(...)` before any `.read()` or buffer allocation | Unbounded `f.read()` / `payload.to_vec()` on external input |
| All environment variable reads validate at startup, not use-time | Required variables validated once in a startup check; program refuses to start if missing | `std::env::var("API_KEY").unwrap_or_default()` scattered throughout |
| External numeric inputs are range-checked before arithmetic | Explicit min/max bounds checked; overflow impossible by construction | `let total = count * size_of::<T>()` where `count` comes from an external source |

---

### 3. Guard Clauses & Control Flow (§3)

| Check | Pass Condition | Fail Signal |
| :--- | :--- | :--- |
| Functions fail fast with early returns | Preconditions, null checks, and validation guards appear at the top of every function | Happy path buried 3+ indentation levels inside nested `if-else` |
| Maximum indentation depth is 2 levels | No nested `if` inside `if` inside `for` in production code | The eye has to scan horizontally to find the return statement |
| `switch`/`match` over enums has no silent default | Exhaustive match; `default` arm either `throw`s or is explicitly documented | `default: break` swallowing new variants silently |
| No guard bypasses with early success flags | No `bool ok = false; if (cond) ok = true; if (!ok) ...` | A boolean flag used to simulate an early return |

---

### 4. Semantic Naming (§2)

| Check | Pass Condition | Fail Signal |
| :--- | :--- | :--- |
| No `*Manager`, `*Helper`, `*Utils`, `*Common`, `*Data`, `*Info` | All types named by concrete mechanism | `AuthManager`, `StringHelper`, `ConfigData` |
| Functions start with active verbs (§2.2) | `get_*` / `fetch_*` / `compute_*` / `parse_*` / `validate_*` / `generate_*` | `userData()`, `config()`, `handling()` |
| Identifier length is proportional to scope (§2.1) | Loop vars: `i`, `n`; local vars: `user_id`; exports: `TelemetryBatchNormalizer` | Single-letter variables in multi-page functions; 40-character loop counters |
| No dead code or commented-out blocks | All code is live and active | `// old implementation`, `/* TODO: remove */`, `let _unused_thing = ...` |

---

### 5. Type Invariants & Make Illegal States Unrepresentable (§4)

| Check | Pass Condition | Fail Signal |
| :--- | :--- | :--- |
| Boolean soup replaced with enums | `enum Status { Active, Inactive, Suspended }` | `is_active: bool, is_suspended: bool` that can conflict |
| Primitives crossing domain boundaries are wrapped | `AccountId(Uuid)`, `Lamports(u64)` | Bare `u64` / `string` passed where a typed ID is expected |
| Typestate or sealed types protect lifecycle sequences | Compile-time enforcement of valid method call order | `is_initialized: bool` checked at the start of every method |
| Shared mutable state is impossible without synchronization | `Mutex<T>`, `Arc<RwLock<T>>`, `Channel`, `Atomic` on every shared value | Public mutable field on a struct shared across threads |

---

### 6. Error Architecture (§5)

| Check | Pass Condition | Fail Signal |
| :--- | :--- | :--- |
| Domain errors returned as values | `Result<T, E>` / `Ok\|Err` / `OneOf<S, F>` / discriminated union | `throw new Error(...)` for a predictable business rule |
| Error types carry diagnostic fields | `ConfigError::Io { path, source }` — enough to diagnose without re-running | `Err("failed")` — opaque string; callers cannot match or log intelligently |
| No empty catch / bare `except:` | Every error handler logs, re-raises, or returns a typed error value | `catch (e) {}` / `except: pass` swallowing failures |
| `unwrap()` / `.Value!` / `!` absent from library code | Expect messages read as programmer invariants in binary code only | `map.get("key").unwrap()` without explanation in a library |

---

### 7. Layer Air-Gap (§7)

| Check | Pass Condition | Fail Signal |
| :--- | :--- | :--- |
| Database column names absent from HTTP responses | DTO projection separates persistence schema from transport schema | `SELECT *` result serialized directly to JSON response |
| HTTP status codes absent from domain logic | Domain returns `InsufficientFundsError`; HTTP layer maps it to `402` | `if status_code == 404` inside a domain service |
| UI framework types absent from kernel/engine crates | `egui`, `winit`, `React`, `ImGui` only in app-tier crates | `import { useState } from "react"` in a pure calculation module |
| ORM/EF entities never cross the API transport layer | Controller returns DTOs projected in the query | EF entity with circular navigation properties serialized to JSON |

---

### 8. Resource Lifetimes & Allocation Discipline (§6.1, §6.4)

| Check | Pass Condition | Fail Signal |
| :--- | :--- | :--- |
| All resources bound to deterministic lifetimes | RAII / `using` / `with` / Rust ownership | Manual `resource.close()` or `free()` outside a scope guard |
| No heap allocation in per-frame or per-sample loops | Pre-allocated pools, arenas, or stack buffers used | `vec![]` or `new Vec<>()` or `[]` allocation inside a render loop or audio callback |
| Large temporary buffers use pool allocators | `ArrayPool<T>`, `Vec::with_capacity`, pre-allocated scratch | `new byte[65536]` per request in a hot path |
| Memory management strategy is documented for owned subsystems | Allocator choice explained in a comment or ADR | Mixed strategies in the same module with no explanation |

---

### 9. Tooling & Mechanical Gates (§8)

| Check | Pass Condition | Fail Signal |
| :--- | :--- | :--- |
| Zero warnings under strict flags | Rust: `clippy -D warnings`; C++: `-Werror`; TS: `--strict`; Python: `mypy --strict`; C#: `TreatWarningsAsErrors` | Any warning present |
| Formatter produces no diff | `rustfmt`, `clang-format`, `biome format`, `ruff format`, `dotnet format` | Formatting inconsistency visible in `git diff` |
| Lockfiles are committed and frozen in CI | `Cargo.lock`, `pnpm-lock.yaml`, `poetry.lock` committed; CI uses `--frozen-lockfile` | Missing or out-of-sync lockfile |
| Every `#[allow]` / `// SAFETY:` / `#[allow(clippy::*)]` suppression has a justification | Inline comment explaining the invariant or accepted trade-off | Bare suppression with no explanation |

---

### 10. Security & Sandboxing (§10)

| Check | Pass Condition | Fail Signal |
| :--- | :--- | :--- |
| All external inputs sanitized at the perimeter | Schema validation before data reaches domain logic | Cast-without-validation patterns (`as MyType`, `JSON.parse` without schema) |
| No secrets in source code or build artifacts | Secrets loaded from environment / vault at runtime | API keys, passwords, or tokens in `.ts`, `.py`, `.rs`, `.env` committed files |
| Dependency vulnerability scan passes | `cargo audit`, `pnpm audit`, `pip-audit`, `dotnet list --vulnerable` show zero high/critical CVEs | Unresolved CVE at high or critical severity |
| `unsafe` / `eval` / `shell=True` carry justification comments | `// SAFETY:` / `# nosec` with explanation | Bare unsafe block; `subprocess.run(..., shell=True)` with user data |

*For full security depth across all attack classes, run the [Language Security Audit](language_security_audit.md) in addition to this rubric.*

---

### 11. Tested Invariants (§9)

| Check | Pass Condition | Fail Signal |
| :--- | :--- | :--- |
| Test names include condition and expectation | `test_withdraw_when_insufficient_funds_should_return_error` | `test_withdraw`, `testUser`, `it("works")` |
| Tests are deterministic and self-contained | No network calls, no sleep, no shared mutable state between tests | Tests pass locally but fail in CI; test order affects results |
| Property-based tests cover math and parsers | `hypothesis` / `proptest` / `fast-check` for domain invariants | Only hand-crafted inputs for a geometry kernel or parser |
| Coverage gate is enforced in CI | `fail_under = 80` or equivalent set in tooling config | No coverage gate; coverage silently degrades |

---

## Part 2: Architecture & System Design (§1, §7)

These checks go beyond individual files to assess the codebase as a system.

- [ ] **Crate/module/package graph is a DAG — no cycles**
  *Command:* `cargo depgraph | dot -Tsvg` / `npx madge --circular src/` / `pydeps src/`
  *Fail:* Any circular dependency between modules.

- [ ] **Layer dependencies flow inward only**
  *Inspect:* Dependency declarations in `Cargo.toml`, `package.json`, or `pyproject.toml` per layer.
  *Fail:* A `kernel` / `core` crate importing from an `app` or `ui` crate.

- [ ] **No God modules — every module has a single, stated responsibility**
  *Grep:* Files > 500 lines; modules with > 20 exported symbols.
  *Fail:* `utils.rs` with 1,200 lines exporting 35 unrelated functions.

- [ ] **All cross-service or cross-crate APIs are versioned**
  *Inspect:* Public API definitions — verify semantic versioning is applied to breaking changes.
  *Fail:* A breaking rename in a library without a semver bump.

- [ ] **Architecture Decision Records exist for non-obvious choices**
  *Check:* `docs/adr/` — verify decisions about tech choices, data model design, and performance trade-offs are documented.
  *Fail:* A novel algorithm, an unusual data structure, or a significant framework choice with no written rationale.

---

## Part 3: Performance & Resource Checks (§6.1)

- [ ] **Hot paths identified and benchmarked**
  *Check:* `benches/` or equivalent — verify critical paths have criterion/JMH/BenchmarkDotNet benchmarks with baseline comparisons.
  *Fail:* No benchmarks for per-frame, per-request, or per-sample operations.

- [ ] **Allocations in hot paths are justified or eliminated**
  *Inspect:* Render loops, audio callbacks, per-request handlers — flag every heap allocation.
  *Fail:* `Vec::new()` / `new Object()` / `[]` allocated on every iteration of a hot loop.

- [ ] **Cache-hostile data structures identified and replaced**
  *Inspect:* `Vec<Box<T>>` / `Vec<Arc<T>>` / linked lists in hot paths.
  *Fail:* A per-frame loop iterating over a `Vec<Box<dyn Trait>>` with pointer-chasing on every element.

- [ ] **Large data structures documented with their measured size**
  *Grep:* Structs that are frequently allocated or placed in collections — check `size_of!()` / `std::mem::size_of` assertions or comments.
  *Fail:* A `Vertex` struct growing with new fields, with no size assertion or note about cache impact.

---

## Part 4: Observability & Operational Readiness

- [ ] **Structured logging used throughout (no `println!` / `print()` in production)**
  *Grep:* `println!`, `print!`, `console.log`, `print(` in production `src/` code.
  *Fail:* Debug print statements in production code paths.

- [ ] **Health endpoint exists for every networked service**
  *Check:* `/health` or `/healthz` route returns `200 OK` with service status.
  *Fail:* No health endpoint; orchestrators cannot distinguish a started-but-broken service.

- [ ] **Correlation IDs propagated through async call chains**
  *Inspect:* Logging output — verify a request ID or trace ID appears in every log line for a given request.
  *Fail:* Logs from concurrent requests interleaved with no trace ID; impossible to reconstruct a single request's journey.

- [ ] **Graceful shutdown handles in-flight requests**
  *Inspect:* Service shutdown handler — verify it waits for active requests before exiting.
  *Fail:* `SIGTERM` causes immediate process exit, dropping in-flight database writes.

---

## Part 5: API & Contract Design

- [ ] **Public APIs are versioned and backward-compatible**
  *Inspect:* Semver version increments — verify breaking changes bump the major version.
  *Fail:* A `1.0.0 → 1.1.0` bump that removes a public function or changes a type signature.

- [ ] **API surface is minimal — only what callers need is public**
  *Grep:* `pub fn` / `export function` / `public` count in library crates.
  *Fail:* 80% of functions are public when only 10 are needed by callers; internal helpers leaked to external consumers.

- [ ] **Idempotent operations are documented as such**
  *Inspect:* Write operations — verify which are idempotent and what the retry contract is.
  *Fail:* A `save()` function that creates duplicates on retry with no idempotency key.

- [ ] **Error responses carry machine-readable codes, not only human-readable strings**
  *Inspect:* Error types — verify structured error codes exist alongside messages.
  *Fail:* `Err("the file was not found")` returned by a library — callers cannot match on the string reliably.

---

## Scoring & Decision Matrix

Tally the results across **Parts 1–5**. Each Part 1 section is worth 1 point (11 points total). Parts 2–5 add up to 4 bonus points for a maximum of 15.

| Score | Grade | Decision |
| :--- | :--- | :--- |
| **13–15** | **Fully Zajfan-ified** | Merge. Ratified, clean, defensive, and maintainable. |
| **10–12** | **Transitioning** | Merge with blocking issues resolved. Create tickets for the remaining gaps. |
| **7–9** | **Technical Debt** | Do not merge until Part 1 items 3–9 pass. Naming and type debt may be deferred. |
| **0–6** | **Legacy / Unaudited** | Full line-by-line refactor required before the next feature can be added safely. |

---

## Release Gate Checklist

This is a strict pre-release gate. All items must pass before tagging a release.

- [ ] **All Part 1 checklist items pass with zero failures**
- [ ] **Language-specific audit sheet passes** (link to the relevant sheet from `rubrics/`)
- [ ] **Language Security Audit passes** (`rubrics/language_security_audit.md`)
- [ ] **`cargo audit` / `pnpm audit` / `pip-audit` show zero high/critical CVEs**
- [ ] **Changelog entry added for this release version**
- [ ] **Semver version bumped correctly** (patch for fixes, minor for features, major for breaking changes)
- [ ] **GitHub Release created with tag** (`gh release create vX.Y.Z --title "..." --notes "..."`)
- [ ] **All CI checks pass on the release commit** (no skipped steps, no warnings-as-allowed)

---

## Cross-References

| Language / Domain | Detailed Audit Sheet |
| :--- | :--- |
| **Rust** | `rubrics/rust_audit_sheet.md` (§12.1–12.13) |
| **C++26** | `rubrics/cpp_audit_sheet.md` (§6.1, §6.3) |
| **TypeScript** | `rubrics/typescript_audit_sheet.md` (§6.4) |
| **Python** | `rubrics/python_audit_sheet.md` (§6.4) |
| **C# / .NET** | `rubrics/csharp_dotnet_audit_sheet.md` (§6.4) |
| **Shell & DevOps** | `rubrics/shell_devops_audit_sheet.md` (§1, §8, §10) |
| **Security (all languages)** | `rubrics/language_security_audit.md` (§10) |

---

*Signed: Zajfan Engineering Standard v2.0.0*
