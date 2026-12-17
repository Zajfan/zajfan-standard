# Rust Hand-Audit & Refactoring Sheet
**Version:** 2.0.0
**Reference:** Zajfan Engineering Standard §12 — Rust Engineering Discipline
**Target Systems:** High-performance engines, CLI tools, geometry kernels, multi-crate workspaces

Each check item lists what to grep for or observe, the failure signal, and the corrective action.
Pass = no instances violate the rule. Fail = at least one instance must be fixed before merge.

---

## 1. Ownership & Borrowing (§12.1)

- [ ] **No gratuitous `.clone()` on heap types**
  *Grep:* `\.clone()` — flag every hit on `String`, `Vec`, `HashMap`, `Arc`, `Box`, structs with heap fields.
  *Fail:* Clone exists in a hot path (render loop, per-vertex loop, per-request handler) without a `// PERF:` comment.
  *Fix:* Restructure ownership so the callee borrows rather than clones. If clone is architecturally required, document why: `// PERF: clone here — owned by X, shared by Y`.

- [ ] **No `Rc<RefCell<T>>` in public APIs**
  *Grep:* `Rc<RefCell` in `pub` function signatures or public struct fields.
  *Fail:* Any public function or struct exposes `Rc<RefCell<T>>`.
  *Fix:* Wrap entirely in a private newtype. Expose an owned, borrow-checked interface.

- [ ] **`Arc<Mutex<T>>` has a documented read/write ratio**
  *Grep:* `Arc<Mutex` and `Arc<RwLock`.
  *Fail:* `Arc<Mutex<T>>` used where reads dominate, with no comment.
  *Fix:* Switch to `Arc<RwLock<T>>` for read-dominant shared state. Add a comment: `// read-heavy: RwLock chosen over Mutex (read:write ≈ N:1)`.

- [ ] **`Cell<T>` limited to `Copy` types in single-threaded code**
  *Grep:* `Cell<` — verify `T: Copy` for all usages.
  *Fail:* `Cell<String>` or `Cell<Vec<_>>` (non-Copy types).
  *Fix:* Use `RefCell<T>` for non-Copy interior mutability (single-threaded only).

---

## 2. Lifetime Annotation Discipline (§12.2)

- [ ] **No explicit lifetimes where elision suffices**
  *Grep:* Functions with `<'a>` generics — verify the compiler actually requires the annotation.
  *Fail:* `fn first<'a>(s: &'a [u32]) -> Option<&'a u32>` — elision covers this entirely.
  *Fix:* Remove the annotation. If the compiler rejects elision, the annotation is justified.

- [ ] **No `'static` bounds on function parameters without justification**
  *Grep:* `'static` in function signatures (not `const` / `static` items).
  *Fail:* `fn register<T: 'static>(val: T)` with no comment explaining why `'static` is architecturally required.
  *Fix:* Redesign to pass a lifetime parameter, or document the invariant: `// 'static required: stored in global registry that outlives all call sites`.

- [ ] **Named lifetimes are semantically meaningful**
  *Grep:* `'a`, `'b`, `'c` as lifetime parameter names on structs or long functions.
  *Fail:* A struct with `<'a>` where `'a` represents a document, arena, or frame lifetime.
  *Fix:* Rename: `<'doc>`, `<'arena>`, `<'frame>`.

- [ ] **Struct lifetime parameters do not bubble more than two levels**
  *Inspect:* Any struct with a lifetime parameter — trace how far it propagates through callers.
  *Fail:* Lifetime `'a` appears in three or more struct definitions in a call chain.
  *Fix:* Extract the borrowed data into an owned form (`String` instead of `&str`, `Vec<T>` instead of `&[T]`).

---

## 3. Type System Precision (§12.3)

- [ ] **All domain primitives are wrapped in newtypes**
  *Grep:* Function parameters of type `u32`, `u64`, `String`, `Uuid` that represent domain identities (IDs, keys, tokens).
  *Fail:* `fn transfer(from: u64, to: u64, amount: u64)` — three `u64` parameters with different meanings.
  *Fix:* `fn transfer(from: AccountId, to: AccountId, amount: Lamports)` — compiler enforces separation.

- [ ] **Lifecycle correctness modeled as typestate, not runtime flags**
  *Grep:* `is_open: bool`, `is_initialized: bool`, `is_connected: bool` on structs that represent resources with phases.
  *Fail:* A struct with multiple mutually dependent boolean flags controlling valid method sets.
  *Fix:* Encode phases as generic type parameters with `PhantomData<State>` marker types.

- [ ] **`#[must_use]` on all Result-returning and resource-creating functions**
  *Grep:* `-> Result<` and `-> Option<` and `-> impl Future` in public functions — verify `#[must_use]` is present on the function or the return type definition.
  *Fail:* `pub fn connect(&self) -> Result<Connection, DbError>` with no `#[must_use]`.
  *Fix:* Add `#[must_use]` to the function. For types that are always `must_use`, annotate the type definition.

- [ ] **Sealed traits are used for versioned/stable APIs**
  *Inspect:* Public traits intended to be stable — verify non-implementability outside the crate.
  *Fail:* A `pub trait Plugin` in a library crate with no `private::Sealed` supertrait, allowing arbitrary downstream implementations that break internal invariants.
  *Fix:* Add `mod private { pub trait Sealed {} }` and `pub trait Plugin: private::Sealed`.

---

## 4. Trait Design Laws (§12.4)

- [ ] **Hot paths use generics, not `dyn Trait`**
  *Grep:* `dyn` in struct fields or function parameters used in render loops, physics loops, or per-request handlers.
  *Fail:* `fn update(widget: &dyn Widget)` called 60 times/second.
  *Fix:* `fn update<W: Widget>(widget: &W)` — static dispatch, zero vtable overhead.

- [ ] **`dyn Trait` in multithreaded contexts carries `Send + Sync`**
  *Grep:* `Box<dyn Trait>` and `Arc<dyn Trait>` without `+ Send + Sync`.
  *Fail:* `Arc<dyn EventHandler>` without bounds, used across threads.
  *Fix:* `Arc<dyn EventHandler + Send + Sync>`.

- [ ] **Blanket impls are only in crates that define the trait or the type**
  *Grep:* `impl<T: Foo> Bar for T` — verify this crate owns either `Foo` or `Bar`.
  *Fail:* A blanket impl over foreign types violating the orphan rule by working around it with newtype wrappers for the wrong reason.
  *Fix:* Implement specifically for each concrete type, or move the blanket impl to the defining crate.

- [ ] **Traits with > 5 methods have been reviewed for cohesion**
  *Grep:* `pub trait` definitions — count methods.
  *Fail:* A trait with 8+ methods that serves two distinct concerns (e.g., both serialization and rendering).
  *Fix:* Split at the cohesion boundary into two focused traits.

---

## 5. Error Architecture (§12.5)

- [ ] **Library crates use `thiserror`, not `anyhow` or `Box<dyn Error>`**
  *Grep:* `anyhow` and `Box<dyn.*Error` in `[dependencies]` of library crates (not `[[bin]]` crates).
  *Fail:* `pub fn load() -> Result<Config, Box<dyn Error>>` in a library.
  *Fix:* Define a typed `ConfigError` enum with `#[derive(thiserror::Error)]`.

- [ ] **All `?` propagations on foreign errors chain `.context()`**
  *Grep:* `?` operator — trace each `?` to verify it either maps the error type or chains `.context()` / `.with_context()`.
  *Fail:* `fs::read_to_string(path)?` propagated raw with no context about what was being attempted.
  *Fix:* `fs::read_to_string(path).map_err(|e| ConfigError::Io { path: path.to_owned(), source: e })?`

- [ ] **Error variants carry diagnostic data**
  *Inspect:* Each error variant — verify it carries enough to understand the failure without re-running.
  *Fail:* `#[error("parse failed")]` with no path, offset, or offending value.
  *Fix:* `#[error("invalid TOML at {path} line {line}: {source}")]` — path, location, and source error.

- [ ] **No `unwrap()` in library code**
  *Grep:* `\.unwrap()` in `src/` of library crates.
  *Fail:* Any `unwrap()` call in a function reachable from the public API.
  *Fix:* Use `?`, `expect("invariant: ...")`, or restructure to make the None/Err case impossible through types.

- [ ] **`expect()` messages read as programmer invariants**
  *Grep:* `\.expect(` — read the message in each call.
  *Fail:* `map.get("key").expect("key not found")` — this is a user-facing message, not an invariant.
  *Fix:* `map.get("key").expect("invariant: 'key' is inserted in new() and never removed")`.

---

## 6. Async Discipline (§12.6)

- [ ] **`std::sync::MutexGuard` not held across `.await`**
  *Grep:* Blocks that acquire `std::sync::Mutex::lock()` and contain `.await` before the guard drops.
  *Fail:* `let guard = state.lock().unwrap(); do_thing().await; *guard = new_val;`
  *Fix:* Scope the guard so it drops before the `.await`, or replace with `tokio::sync::Mutex`.

- [ ] **`tokio::spawn` tasks are `Send + 'static`**
  *Grep:* `tokio::spawn(` — verify the closure or async block captures no non-`Send` or non-`'static` data.
  *Fail:* Spawning a task that borrows a local variable, causing a compiler error worked around with `Arc::clone`.
  *Fix:* Design the task to own its data from the start. Clone before spawning, not inside.

- [ ] **Blocking operations use `spawn_blocking`**
  *Grep:* `std::fs::`, `std::thread::sleep`, and CPU-heavy loops inside `async fn` bodies.
  *Fail:* `async fn load_file(path: &Path) { let data = std::fs::read(path).unwrap(); ... }` — blocks the async runtime thread.
  *Fix:* `tokio::task::spawn_blocking(move || std::fs::read(path)).await??`

- [ ] **`select!` branches are evaluated for cancel-safety**
  *Grep:* `tokio::select!` — inspect each branch for non-cancel-safe operations (holding locks, partially-written state).
  *Fail:* A branch that updates shared state with no rollback path if the future is dropped.
  *Fix:* Document cancel-unsafe branches: `// CANCEL-UNSAFE: holds write lock — do not use in select!`. Move to a separate `spawn`ed task with explicit abort handling.

- [ ] **Channel types match semantics**
  *Grep:* `tokio::sync::` channel usage — verify correct channel for the use case.
  *Fail:* `broadcast` channel used for point-to-point messaging (wastes clone overhead, messages can be missed).
  *Fix:* Use `mpsc` for fan-in, `broadcast` for pub-sub, `watch` for last-value-wins, `oneshot` for request-response.

---

## 7. Clippy Lint Profile (§12.7)

- [ ] **Workspace lint profile is declared at the workspace root**
  *Check:* `Cargo.toml` at workspace root contains `[workspace.lints.clippy]`.
  *Fail:* No workspace lints; individual crates run their own ad-hoc clippy flags.
  *Fix:* Add the standard Zajfan workspace lint profile (see §12.7 of the Engineering Standard).

- [ ] **`clippy::unwrap_used` is denied**
  *Check:* Workspace lints include `unwrap_used = "deny"`.
  *Fail:* `unwrap_used` not in the deny list; clippy passes silently over `unwrap()` calls.
  *Fix:* Add to workspace lints: `unwrap_used = "deny"`.

- [ ] **Every `#[allow(clippy::*)]` has a justification comment**
  *Grep:* `#[allow(clippy::` — read the line above each for a `// SAFETY:`, `// PERF:`, or `// DESIGN:` comment.
  *Fail:* Bare `#[allow(clippy::too_many_arguments)]` with no explanation.
  *Fix:* Add `// DESIGN: seven named geometric parameters; a builder would obscure the mathematical identity`.

- [ ] **`cargo clippy --workspace -- -D warnings` passes clean**
  *Command:* `cargo clippy --workspace -- -D warnings`
  *Fail:* Any warning output.
  *Fix:* Resolve every warning. Suppress only with justification comment.

---

## 8. Cargo Workspace Discipline (§12.8)

- [ ] **Version, edition, and rust-version are declared once at workspace root**
  *Check:* `[workspace.package]` contains `version`, `edition`, `rust-version`. Child crates use `.workspace = true`.
  *Fail:* `version = "1.2.0"` repeated in every crate's `Cargo.toml`.
  *Fix:* Move to `[workspace.package]`; child crates use `version.workspace = true`.

- [ ] **`Cargo.lock` is committed for binaries, absent for pure libraries**
  *Check:* `.gitignore` and repo state.
  *Fail:* Binary crate's `Cargo.lock` in `.gitignore`, preventing reproducible builds.
  *Fix:* Only add `Cargo.lock` to `.gitignore` for library crates.

- [ ] **Features are additive only**
  *Inspect:* Each `[features]` block — verify enabling a feature never removes or disables existing behavior.
  *Fail:* `default = ["std"]` where `no_std` removes standard allocator but the `std` feature silently disables a no-std compatibility layer.
  *Fix:* Document mutually exclusive features explicitly: `# This feature is mutually exclusive with no-std`.

- [ ] **Release profile has LTO and single codegen unit**
  *Check:* `[profile.release]` contains `lto = "fat"` and `codegen-units = 1`.
  *Fail:* Default release profile with `codegen-units = 16` (misses inter-crate optimizations).
  *Fix:* Set `lto = "fat"`, `codegen-units = 1`, `panic = "abort"`, `strip = "debuginfo"`.

- [ ] **`cargo deny check` passes in CI**
  *Command:* `cargo deny check`
  *Fail:* Duplicate dependencies or unresolved CVEs.
  *Fix:* Add `deny.toml` configuring license policy and vulnerability gates.

---

## 9. Memory Layout & Performance (§12.9)

- [ ] **FFI-exposed structs carry `#[repr(C)]`**
  *Grep:* Structs passed to or from `extern "C"` functions — verify `#[repr(C)]`.
  *Fail:* `struct Vertex { x: f32, y: f32, z: f32 }` passed to a C++ renderer without `#[repr(C)]`.
  *Fix:* Add `#[repr(C)]`. Rust's default layout is unspecified and can change between compiler versions.

- [ ] **Newtypes wrapping a single field carry `#[repr(transparent)]`**
  *Grep:* Single-field tuple structs used as ABI-compatible wrappers — verify `#[repr(transparent)]`.
  *Fail:* `struct NodeId(pub u32)` passed to FFI without `#[repr(transparent)]`.
  *Fix:* Add `#[repr(transparent)]` to guarantee identical memory layout to `u32`.

- [ ] **Hot-path leaf functions ≤ 5 lines carry `#[inline(always)]`**
  *Inspect:* Math utility functions called in per-vertex, per-sample, or per-pixel loops.
  *Fail:* `fn dot(a: Vec3, b: Vec3) -> f32` with no inline annotation — the compiler may not inline across crate boundaries.
  *Fix:* Add `#[inline(always)]`. Measure: if the function grows complex, revert to `#[inline]`.

- [ ] **Error / cold paths carry `#[cold]`**
  *Grep:* Functions that report fatal errors, panic, or handle rare exceptional conditions.
  *Fail:* A `fn report_corruption(msg: &str) -> !` without `#[cold]` — it pollutes the I-cache of hot paths.
  *Fix:* Add `#[cold]` to keep the CPU's instruction cache clean on the happy path.

- [ ] **No intermediate `collect()` in a pipeline that continues with another combinator**
  *Grep:* `.collect::<Vec<_>>()` followed immediately by `.iter()` or another combinator.
  *Fail:* `data.iter().map(f).collect::<Vec<_>>().iter().filter(g).collect()`
  *Fix:* `data.iter().map(f).filter(g).collect()` — lazy chain, no intermediate allocation.

---

## 10. `unsafe` Contract (§12.10)

- [ ] **Every `unsafe` block has a `// SAFETY:` comment**
  *Grep:* `unsafe {` — verify the line immediately preceding each block starts with `// SAFETY:`.
  *Fail:* `unsafe { *ptr }` with no comment.
  *Fix:* Add a comment naming the exact invariants upheld: `// SAFETY: ptr is non-null and aligned to T, guaranteed by Arena::alloc contract`.

- [ ] **`unsafe` scope is minimized to the single unsafe statement**
  *Inspect:* Every `unsafe { ... }` block — verify only the irreducibly unsafe operation is inside.
  *Fail:* An entire function body wrapped in `unsafe { }` when only one dereference needed it.
  *Fix:* Extract the unsafe statement to the smallest possible `unsafe { single_statement }`.

- [ ] **`unsafe` is never used to escape the borrow checker**
  *Inspect:* Every `unsafe` block — determine if the unsafe is required by hardware/FFI reality or by borrow checker frustration.
  *Fail:* `unsafe { &mut *(self as *const Self as *mut Self) }` used to get two mutable references to different fields.
  *Fix:* Use `split_at_mut`, or restructure the struct so the fields can be borrowed independently through the type system.

- [ ] **`unsafe impl Send`/`Sync` has documented invariants**
  *Grep:* `unsafe impl Send` and `unsafe impl Sync`.
  *Fail:* `unsafe impl Send for MyHandle {}` with no comment explaining thread-safety proof.
  *Fix:* Add `// SAFETY: MyHandle wraps an Arc<Mutex<T>>; all interior mutation is guarded`.

---

## 11. Testing Discipline (§12.11)

- [ ] **Unit tests are in-module, not in a separate `tests/` file**
  *Inspect:* `src/*.rs` files — verify domain logic has `#[cfg(test)] mod tests { ... }` inline.
  *Fail:* `tests/unit_mesh.rs` testing internal `Mesh` struct methods that are `pub(crate)`.
  *Fix:* Move to in-module `#[cfg(test)]` blocks which have access to `pub(crate)` internals.

- [ ] **Integration tests in `tests/` treat the crate as a black box**
  *Inspect:* `tests/*.rs` files — verify they only import from the crate's public API.
  *Fail:* `use my_crate::internal_module::private_fn` in a file under `tests/`.
  *Fix:* Expose only what belongs in the public API. Move internal coverage to in-module tests.

- [ ] **Math primitives and parsers have property-based tests with `proptest`**
  *Check:* `Cargo.toml` dev-dependencies include `proptest`. Geometry kernels, numerical solvers, and serialization codecs have `proptest!` blocks.
  *Fail:* Mesh weld, CSG operations, or parser functions tested only with hand-crafted inputs.
  *Fix:* Add `proptest! { #[test] fn round_trip(input in ...) { ... } }` covering identity, commutativity, or size invariants.

- [ ] **Performance-critical paths have criterion benchmarks**
  *Check:* `benches/` directory exists and `Cargo.toml` has `[[bench]]` entries with `harness = false`.
  *Fail:* No benchmarks for per-frame mesh operations, brush queries, or render-loop paths.
  *Fix:* Add `benches/mesh_ops.rs` with criterion groups covering 1K and 100K face inputs.

- [ ] **No `std::time::Instant` or `thread::sleep` in tests for timing assertions**
  *Grep:* `Instant::now()` and `thread::sleep` in `#[test]` and `#[cfg(test)]` blocks.
  *Fail:* `assert!(elapsed < Duration::from_millis(10))` in a unit test — flaky on loaded CI machines.
  *Fix:* Use criterion for performance assertions. Test correctness only in unit tests.

---

## 12. Module & Visibility Discipline (§12.12)

- [ ] **Public API surface is explicitly defined via `pub use` re-exports in `lib.rs`**
  *Check:* `lib.rs` or `main.rs` — verify `pub use` statements define the external API surface.
  *Fail:* Deep internal modules with `pub` items reachable via undocumented paths.
  *Fix:* In `lib.rs`: `pub use domain::types::{TaskId, TaskStatus};` — only what is intentional public API.

- [ ] **No module file exceeds 500 lines**
  *Command:* `find src -name '*.rs' -exec wc -l {} \; | awk '$1 > 500'`
  *Fail:* Any file over 500 lines.
  *Fix:* Split at the natural cohesion boundary into a directory module with a `mod.rs` or named sub-files.

- [ ] **`pub(crate)` used for crate-internal interfaces, not `pub`**
  *Grep:* `pub fn` and `pub struct` in `src/` — verify items not part of the public API use `pub(crate)`.
  *Fail:* Internal helper structs marked `pub` because they're used across modules within the same crate.
  *Fix:* Change to `pub(crate)`. This prevents them from becoming accidental public API.

- [ ] **Named file modules preferred over `mod.rs` as primary implementation files**
  *Grep:* `src/*/mod.rs` files containing substantial implementation (> 50 lines of non-re-export code).
  *Fail:* `src/mesh/mod.rs` with 400 lines of mesh implementation instead of a directory declaration.
  *Fix:* Move implementation to `src/mesh/core.rs`; `mod.rs` becomes a thin re-export file.

---

## 13. Serialization Boundary (§12.13)

- [ ] **Internal types are never the primary `Serialize`/`Deserialize` types**
  *Grep:* `#[derive(Serialize, Deserialize)]` on internal domain types (those with `SlotMap`, `Arc`, `Mutex`, etc. as fields).
  *Fail:* `#[derive(Serialize, Deserialize)] pub struct Mesh { half_edges: SlotMap<...> }` — refactoring the internal representation breaks the wire format.
  *Fix:* Define a separate wire type (`MeshFile`) with stable layout. Implement `From<&Mesh> for MeshFile` and `TryFrom<MeshFile> for Mesh`.

- [ ] **Inbound deserialization types carry `#[serde(deny_unknown_fields)]`**
  *Grep:* `#[derive(Deserialize)]` structs — verify `#[serde(deny_unknown_fields)]` is present on all types receiving untrusted input.
  *Fail:* Config file or API response deserialized without `deny_unknown_fields` — attacker can inject fields silently.
  *Fix:* Add `#[serde(deny_unknown_fields)]` to all inbound types.

- [ ] **Secrets and credentials are excluded from serialization**
  *Grep:* Struct fields named `password`, `token`, `secret`, `key`, `credential` — verify `#[serde(skip)]`.
  *Fail:* `api_key: String` without `#[serde(skip)]` serialized to a log-friendly format or cached to disk.
  *Fix:* Add `#[serde(skip)]`. Store secrets separately in a secrets manager, never in serialized structs.

- [ ] **Versioned formats have `#[serde(default)]` on fields added after v1**
  *Inspect:* Serialization types with version history — verify fields added after initial release carry `#[serde(default)]`.
  *Fail:* A new required field breaks deserialization of previously-serialized data.
  *Fix:* Add `#[serde(default)]` with a comment: `// added in v2.3.0 — default preserves old behavior`.

---

## 14. Supply Chain & Tooling Gates (§8 & §10)

- [ ] **`cargo audit` passes with zero high/critical advisories**
  *Command:* `cargo audit`
  *Fail:* Any unresolved advisory at `high` or `critical` severity.
  *Fix:* Upgrade the affected dependency or add an `[advisories.ignore]` entry in `audit.toml` with a documented justification and review date.

- [ ] **`cargo deny check` passes**
  *Command:* `cargo deny check`
  *Fail:* Duplicate versions of a dependency, disallowed license, or known vulnerability.
  *Fix:* Unify dependency versions; replace disallowed-license crates; patch or replace vulnerable deps.

- [ ] **CI runs both `--no-default-features` and `--all-features`**
  *Check:* CI configuration (`.github/workflows/`) — verify both invocations are present.
  *Fail:* Only the default feature set tested; a broken `no-default-features` or `all-features` build ships undetected.
  *Fix:* Add `cargo check --no-default-features` and `cargo check --all-features` as CI steps.

---

*Signed: Zajfan Engineering Standard v2.0.0*
