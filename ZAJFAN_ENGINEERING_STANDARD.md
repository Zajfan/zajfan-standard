# The Zajfan Engineering Standard & Architectural Constitution
**Version:** 2.0.0
**Scope:** Universal Engineering Signature across Systems, Platforms, Services, and Tooling
**Author:** Zajfan (`zajferx`)

---

## Executive Summary: Beyond the "4 Bullet Points"

A collection of 500,000+ lines of code across multi-tiered platforms, game engines, C++ templates, Rust crates, and web systems cannot be reduced to a handful of textbook mantras like "KISS" or "no Manager classes." Those are beginner heuristics. 

An authentic senior engineering signature is an **interlocking architectural operating system**. It is the predictable, disciplined set of technical decisions, cognitive constraints, and structural patterns that makes any file—whether a 50-line C++ SIMD header, a 300-line Rust actor, or a TypeScript API boundary—instantly recognizable as being crafted by the same architect.

This constitution defines the **12 Pillars of the Zajfan Standard**.

---

## 1. Repository Topology & System Tiering

In a large ecosystem (such as the Nexus architecture), codebases naturally exist in different evolutionary stages. The Zajfan standard formalizes these into explicit tiers rather than letting them blur together.

```mermaid
flowchart TD
    subgraph System Tiers
        T0["Tier 0: Pure Contract Stubs<br/>(Interface definition, README, no runtime)"]
        T1["Tier 1: MVP Contract Shells<br/>(/health, mock endpoints, heartbeat, security headers)"]
        T2["Tier 2: Focused Domain Services<br/>(1K–10K LOC, real domain logic, unit tests)"]
        T3["Tier 3: Platform Foundations<br/>(50K+ LOC, core infrastructure, high throughput)"]
    end
    T0 -->|Contract Frozen| T1
    T1 -->|Domain Implemented| T2
    T2 -->|Extracted/Unified| T3
```

### 1.1 The Uniform Root Anatomy
Every repository regardless of language must adhere to the exact same top-level anatomy:

```text
<project-root>/
├── docs/                   # Architecture Decision Records (ADRs), system schemas, specs
│   ├── adr/                # Numbered ADRs (0001-init.md)
│   └── architecture.md     # High-level component topology
├── src/                    # Domain-first implementation (no generic buckets)
├── tests/                  # Integration, contract, and end-to-end tests
├── scripts/                # Deterministic automation (build, test, package)
│   ├── build.sh            # Canonical Linux entrypoint
│   ├── build.cmd           # Canonical Windows entrypoint
│   └── build.ps1           # Canonical PowerShell entrypoint
├── .editorconfig           # Universal whitespace and encoding rules
├── .gitignore              # Language-specific + OS-specific ignore rules
├── CHANGELOG.md            # Keep-a-Changelog standard
├── README.md               # 60-second orientation, build commands, prerequisites
└── LICENSE                 # Explicit licensing
```

### 1.2 The "No Ambient Files" Rule
- No loose scripts, exploratory `.py` files, or scratch tests dumped in the project root.
- If a script is a build/verification tool, it belongs in `scripts/`.
- If it is an architectural audit or spike, it belongs in `docs/research/` or `scratch/`.

---

## 2. Lexical & Syntactic Discipline

How code reads on a screen determines how much working memory it consumes in the reader's brain.

### 2.1 The Scope-Length Proportionality Rule
*The lifetime and scope of an identifier dictates its length.*
- **Loops / Lambdas (1–3 lines of scope):** Terse, standard math symbols or single letters (`i`, `n`, `p`, `buf`).
- **Function-local variables (5–20 lines):** Focused noun phrases (`user_id`, `payload`, `retry_count`).
- **Types, Interfaces, and Module-level Exports:** Rich, self-describing, domain-specific names (`TelemetryPayloadNormalizer`, `MemoryArenaAllocator`).

### 2.2 The Verb-Noun Grammar for Functions
Functions must start with an unambiguous, active verb that communicates side-effect expectations:

| Verb Family | Side Effect | Return Expectation | Example |
| :--- | :--- | :--- | :--- |
| `get_*` | Zero (Idempotent) | Immediate memory/field lookup | `get_user_id()` |
| `fetch_*` | High (Network/Disk) | Asynchronous / Result type | `fetch_account_balance()` |
| `calculate_*` | Zero (Pure Math) | Deterministic value | `calculate_bounding_box()` |
| `parse_*` | Zero | Parsed structure or Validation error | `parse_iso_timestamp()` |
| `ensure_*` | High (State change if missing) | Void or Resource handle | `ensure_cache_directory()` |
| `reconcile_*` | High (Sync / Orchestration) | Diff / Resolution summary | `reconcile_cluster_state()` |

### 2.3 The Ban on Semantic Black Holes
The following suffixes and prefixes are prohibited in all Zajfan codebases:
- ❌ `*Manager` (What does it manage? Memory? Lifecycle? Network?)
- ❌ `*Helper` (Indicates an author who didn't know where to put a function)
- ❌ `*Utils` or `*Common` (A junk drawer that rapidly becomes unmaintainable)
- ❌ `*Processor` (Unless implementing a formal pipeline processor interface)
- ❌ `*Data` or `*Info` (Redundant noise: `User` > `UserData`, `Config` > `ConfigInfo`)

**The Replacement Rule:** Name things by their concrete mechanism:
- Instead of `UserManager` $\rightarrow$ `UserSessionStore` or `CredentialValidator`.
- Instead of `StringHelper` $\rightarrow$ `TextFormatter` or `TokenTokenizer`.
- Instead of `DataProcessor` $\rightarrow$ `TelemetryBatchIngestor`.

**Domain Vocabulary Exception:** Audio, graphics, and real-time systems have established compound terms whose meaning is universally understood by domain practitioners. These are **exempt from the ban** when the name is precise in context:

| ✅ Acceptable domain term | Domain | Why |
| :--- | :--- | :--- |
| `Transport` | Audio / Video | Play/stop/seek control — universal DAW concept |
| `Timeline` | Audio / Video | Time-ordered event container |
| `Mixer` | Audio | Multi-channel routing and summing |
| `Scheduler` | Systems / Audio | Priority-ordered work dispatch |
| `VoiceScheduler` | Audio | Allocates and prioritizes synthesis voices |
| `Registry` | Any | Lookup table with stable identity semantics |
| `Dispatcher` | Systems | Routes typed messages to registered handlers |

**The test:** would a senior domain engineer immediately know what this class does, without reading its internals? If yes, the name is acceptable. If reasonable doubt remains, rename to the concrete mechanism.

### 2.4 Namespace Hierarchy Convention

Projects with multiple logical tiers use a two-to-three-level namespace that mirrors the architectural layers:

```
<project>::                     ← project root (e.g. dawg::)
<project>::engine::             ← core domain engine (no UI or framework deps)
<project>::app::                ← application / UI layer
<project>::app::<subsystem>::   ← e.g. dawg::app::audio::
```

Rules:
- The `engine` tier must have **zero dependency** on any UI framework (JUCE, Qt, ImGui).
- The `app` tier owns framework lifecycle (device init, window management, platform I/O).
- Cross-tier communication flows **inward only**: `app` calls `engine`; `engine` never calls back into `app`.
- Use C++17 nested namespace syntax: `namespace project::engine {`, never the old `namespace project { namespace engine {` nesting.
- Namespace depth beyond three levels is a signal that a subsystem should become a separate library.

---

## 3. Structural Mechanics: Flow & Indentation

### 3.1 The Guard Clause Standard (Maximum Indentation: 2 Levels)
Deeply nested `if-else` pyramids are strictly banned. All preconditions, validations, and boundary checks must fail fast at the top of the function.

```typescript
// ❌ WRONG: Arrow Anti-pattern
function processTransaction(account: Account, tx: Transaction) {
    if (account.isActive) {
        if (!account.isFrozen) {
            if (account.balance >= tx.amount) {
                // Happy path buried 4 levels deep
                account.balance -= tx.amount;
                return recordSuccess(tx);
            } else {
                return Error("Insufficient funds");
            }
        } else {
            return Error("Account frozen");
        }
    } else {
        return Error("Account inactive");
    }
}

// ✅ THE ZAJFAN WAY: Early guards, flat linear flow
function processTransaction(account: Account, tx: Transaction): Result<Receipt, TransactionError> {
    if (!account.isActive) return Err(TransactionError.AccountInactive);
    if (account.isFrozen) return Err(TransactionError.AccountFrozen);
    if (account.balance < tx.amount) return Err(TransactionError.InsufficientFunds);

    // Un-nested happy path at primary indentation
    account.balance -= tx.amount;
    return Ok(recordSuccess(tx));
}
```

### 3.2 Single Exit vs. Guard Exits
- Guards exit **early and immediately**.
- The main transformation flows down in a clean, linear pipeline.

---

## 4. Type Modeling: "Make Illegal States Unrepresentable"

The type system is not for documentation; it is a mathematical proof engine. If a state cannot exist in the real world, the compiler should refuse to build it.

### 4.1 Eliminating "Boolean Soup"
Never model state with multiple independent booleans that can conflict:

```rust
// ❌ WRONG: Can be loading AND error at the same time
struct RequestState {
    is_loading: bool,
    is_success: bool,
    is_error: bool,
    error_message: Option<String>,
    data: Option<Data>,
}

// ✅ THE ZAJFAN WAY: Exhaustive Algebraic Data Types (Tagged Unions / Enums)
enum RequestState {
    Idle,
    Loading { progress_pct: f32 },
    Success(Data),
    Failed(AppError),
}
```

### 4.2 Branded Types & The Newtype Pattern
Primitives (`string`, `u64`, `int`) should not cross domain boundaries naked. Passing an `AccountId` into a parameter expecting an `OrderId` must be a compile-time failure.

- In **Rust/C++**: `struct AccountId(pub Uuid);`
- In **TypeScript**: `type AccountId = string & { readonly __brand: unique symbol };`

---

## 5. The Two-Tier Error Architecture

A codebase’s maturity is measured by how it treats failure.

```mermaid
flowchart TD
    E[Error Detected] --> C{Nature of Error}
    C -->|Expected Domain Friction| D[Tier 1: Domain Value]
    C -->|Infrastructure / System Fault| I[Tier 2: Infrastructure Fault]
    C -->|Programmer Invariant Breach| P[Tier 3: Panic / Assertion]
    
    D --> R["Result<T, DomainError> (Explicit, Must Handle)"]
    I --> F["FaultContext with Trace/Correlation ID"]
    P --> A["Crash Immediately (Fail-Fast, Don't Corrupt State)"]
```

1. **Domain Errors (Expected Business Friction):**
   - Examples: `CardExpired`, `UsernameTaken`, `ItemOutOfStock`.
   - **Rule:** Never thrown as exceptions. Always modeled as values (`Result<T, E>` in Rust/C++, typed discriminated unions in TS/Go).
2. **Infrastructure Faults (Environment Failures):**
   - Examples: Database socket drop, disk full, DNS timeout.
   - **Rule:** Captured with contextual telemetry (Correlation ID, subsystem, duration), wrapped with actionable context, and handled at the outer orchestration boundary.
3. **Programmer Invariants (Bugs):**
   - Examples: Index out of bounds, dereferencing a verified non-null pointer, reaching an unreachable switch branch.
   - **Rule:** Fail immediately (`panic!`, `assert`, `std::terminate`). Do not attempt to catch and continue in a corrupt memory/state space.

---

## 6. Systems vs. Application Programming Signatures

Because the Zajfan ecosystem spans low-level engines (C++, Rust, gamedev, memory allocators) and high-level platforms (TypeScript, Python, services), the standard establishes clear boundary idioms for both:

### 6.1 The Systems Discipline (C++26)
- **Zero Raw Pointers for Ownership:** Raw pointers denote non-owning references or hardware addresses only. Ownership is strictly governed by RAII, `std::unique_ptr`, or `std::shared_ptr`.
- **Mandated Modern Types:** Use `std::expected<T, E>` for fallible operations (never exceptions across boundaries), `std::span<T>` for all buffer parameters (never `T* ptr, int size` pairs), and `std::optional<T>` for nullable returns.
- **Allocation Discipline:** Never allocate heap memory inside a per-frame or high-throughput loop. Use arenas, scratch allocators, or pre-allocated buffers.
- **Deterministic Lifetime over Garbage Collection:** Every resource (file descriptor, GPU handle, mutex guard) is pinned to an explicit lifetime scope.
- **Explicit Alignment & Padding:** Data structures meant for cache-line optimization or SIMD are marked with explicit alignment (`alignas(64)`).
- **`[[nodiscard]]` on all `Result`-returning functions:** Any function returning `std::expected`, a handle, or an error code must be marked `[[nodiscard]]`. Silently discarding a failure is a bug.

**For Rust-specific systems discipline, see §12 (Rust Engineering Discipline).**

### 6.3 Real-Time Audio Discipline (C++26 / JUCE / Audio Engines)

Audio callback threads operate under **hard real-time constraints**. A single deadline miss causes an audible glitch (a xrun). These rules are **non-negotiable** in all Zajfan audio codebases and must be enforced with `ZAJFAN_AUDIO_ASSERT` in debug builds.

**The Audio Callback Contract — Zero Violations:**
- **No heap allocation or deallocation.** Pre-allocate all buffers in the device-start callback (`audioDeviceAboutToStart` / engine `initialize`).
- **No mutex locking or condition-variable waits.** Use `std::atomic` and lock-free SPSC ring buffers for cross-thread communication.
- **No file, network, or console I/O.** Recording writes and stream reads run on dedicated worker threads; samples transit via wait-free ring buffers.
- **No UI construction or destruction.** The audio thread must never touch framework components or OS windows.
- **Bounded, deterministic execution time.** No dynamic dispatch in the hot path; no unbounded loops; no `virtual` calls on the per-sample path.

**Buffer and State Patterns:**
- Audio buffers use `std::span<float>` / `std::span<const float>` — never raw `float*` + `int` pairs.
- SIMD-eligible buffers are allocated with `alignas(32)` (AVX2) or `alignas(16)` (SSE2/NEON).
- Engine parameter changes (volume, pan, tempo) are published as `std::atomic` values or immutable config snapshots — the callback reads them atomically without blocking.
- Transport commands (play, stop, seek) are enqueued in a lock-free SPSC queue and consumed at the start of the next block.

**Testing Audio Code:**
- Unit tests for DSP run with fixed sample rates and pre-computed reference output; they must be **bit-identical** on every run (no timing or thread dependencies).
- Integration tests verify the real-time constraint: a test harness calls the audio callback directly and asserts completion within one block period.

### 6.4 The Application Discipline (TypeScript / Python)

- **Functional Core, Imperative Shell:**
  - Business rules, calculations, and parsers must be pure, stateless functions.
  - Network I/O, database writes, and UI interactions live strictly in an outer shell.
- **Strict Boundary Validation:**
  - Never trust runtime data entering via HTTP, files, or message queues.
  - Parse at the perimeter using schema validators (e.g., Zod, Pydantic, Serde) so that within the core domain, data is guaranteed valid.

---

## 7. The Three Laws: SoC, DRY, and KISS

### 7.1 Separation of Concerns (SoC) as an Air Gap
The system must never allow concepts from one layer to leak into another:
- **Database schemas** (SQL column names, ORM annotations) must **never** leak into HTTP API responses.
- **HTTP status codes** or transport concepts must **never** exist inside domain logic.
- **UI frameworks** (React, Svelte, ImGui) must **never** dictate state calculation rules.

### 7.2 The DRY Threshold (Rule of Three)
> *"Duplication is far cheaper than the wrong abstraction."*

- **1st occurrence:** Write the implementation directly in the feature.
- **2nd occurrence:** Allow the duplication. Observe if the evolution diverges.
- **3rd occurrence:** Only if both shapes, semantics, and reasons to change are identical, extract a clean domain abstraction.
- **Rule:** Never unify code merely because two lines look similar if they change for different business reasons.

---

## 8. Tooling as Law (The Mechanical Guardrails)

A standard that relies on human willpower or memory is doomed to fail across 500,000 lines of code. **If a rule can be automated, a human should never review it.**

| Tooling Layer | C / C++ | Rust | TypeScript / JavaScript | Python |
| :--- | :--- | :--- | :--- | :--- |
| **Formatting** | `.clang-format` | `rustfmt` | `biome` / `prettier` | `ruff format` |
| **Linting** | `.clang-tidy` | `cargo clippy -- -D warnings` | `biome` / `eslint` | `ruff check` |
| **Types / Safety**| Address/UB Sanitizers | Strict borrow check | `tsc --strict` | `mypy --strict` |
| **Pre-commit** | `.pre-commit-config.yaml` | `.pre-commit-config.yaml` | `simple-git-hooks` | `pre-commit` |

**The Zero-Warning Policy:**
- Warnings are treated as compilation errors (`-Werror`, `clippy::all` deny).
- Suppressions must include a documented justification comment explaining why the suppression is mathematically or architecturally safe.

**Sanitizer Gate (C++26 audio and systems projects):**
- Debug builds must enable `-fsanitize=address,undefined` (ASan + UBSan).
- Real-time audio projects additionally enable `-fsanitize=thread` (TSan) to catch lock-free hazards and race conditions in the producer/consumer queue paths.

---

## 9. Testing & Verification Hierarchy

```text
▲ End-to-End Smoke Tests (Few, verify critical happy paths & heartbeats)
├── Integration / Contract Tests (Verify I/O boundaries, database migrations, RPC contracts)
└── Unit Tests (Many, isolated, testing pure domain invariants with zero network/disk access)
```

1. **Test Naming Standard:**
   Tests must be named according to condition and expectation:
   `test_<function>_when_<condition>_should_<expected_outcome>()`
   *Example:* `test_withdraw_when_insufficient_funds_should_return_error()`
2. **Deterministic & Self-Contained:**
   No test may depend on the execution order of other tests or on external internet connectivity.

---

## 10. Security Architecture, Sandboxing & Malicious Misuse Resistance

Code safety and security are not bolt-on features; they are foundational design constraints. A Zajfan codebase is built with zero-trust defensive architecture so that systems cannot be exploited, weaponized, or hijacked for malicious intent.

### 10.1 Sandboxing & Capability-Based Security (Language & Runtime Engines)
For interpreters, DSLs (such as custom languages and evaluation runtimes), and plugin engines:
- **The Capability-Based Security Model:** Components never possess ambient authority (e.g., global access to `fs`, `net`, `process`). Every subsystem must be explicitly passed a capability token authorizing access to a specific resource.
- **No Unsandboxed Dynamic Execution:** Never use raw `eval()`, unrestricted reflection, or unbounded shell execution. Parsers and AST evaluators must run in resource-constrained, isolated execution contexts with strict gas/step limits to prevent denial-of-service (ReDoS / infinite loops).

### 10.2 Memory Safety & Defeating Undefined Behavior (UB)
- **Zero Ambiguous Buffers:** Raw byte arrays must always be wrapped in bounded views (`std::span` in C++, slices `&[T]` in Rust) with explicit bounds-checking.
- **Continuous Sanitization:** All native builds must run under AddressSanitizer (ASan) and UndefinedBehaviorSanitizer (UBSan) in CI.
- **Zero-Cost Immutability:** Shared state across threads must be immutable by default; mutable state requires explicit synchronization (mutexes, channels, atomic operations).

### 10.3 Supply Chain Integrity & Hermetic Builds
- **Strict Lockfile Freezing:** Build systems must enforce frozen lockfiles (`Cargo.lock`, `pnpm-lock.yaml`, `vcpkg.json`). No build may dynamically pull floating external versions.
- **Automated Vulnerability Audits:** CI gates must run dependency vulnerability scanners (`cargo audit`, `pnpm audit`, `trivy`) and fail builds on unresolved CVEs.
- **No Rogue Scripts:** Build hooks (e.g. `npm postinstall`, CMake custom commands) must be audited and restricted from reaching the public internet during compilation.

### 10.4 Anti-Misuse & Abuse Prevention
- **Defensive API Limits:** All endpoints, parsers, and public methods must enforce strict payload ceilings, rate limits, and timeouts to prevent algorithmic exhaustion or weaponization.
- **Data Integrity & Confidentiality:** Secrets, API keys, and sensitive tokens must never be logged, committed to version control, or exposed in error traces.
- **Ethical Integrity Clause:** Systems must be architected with clear boundaries that prevent unauthorized surveillance, automated exploitation, or unauthorized data exfiltration.

---

## 12. Rust Engineering Discipline

The existing pillars establish universal principles. This section is the **binding Rust contract** — specific, non-negotiable, and graded at the level of a principal engineer. These rules extend §6.1 (Systems Discipline) for all Rust codebases and supersede any Rust-related guidance elsewhere in this document where they conflict.

---

### 12.1 Ownership Hierarchy & Borrowing Strategy

The borrow checker is not an obstacle; it is a design critic. If the borrow checker rejects a design, the design is wrong. Never reach for `clone()`, `Rc`, or `RefCell` before exhausting the structural solution.

**Decision hierarchy — stop at the first option that compiles:**

```
&T               → stateless read, zero cost, prefer everywhere
&mut T           → exclusive mutation, zero cost, compositionally safe
T (owned)        → when the caller must transfer or store the value
Cow<'a, T>       → when mutation is rare; clone only on write
Rc<T>            → single-threaded shared ownership; profile first
Arc<T>           → multi-threaded shared ownership; profile first
RefCell<T>       → single-threaded runtime borrow; last resort
Mutex<T>         → multi-threaded runtime mutation; prefer message-passing
```

**Rules:**
- `.clone()` on data types larger than a pointer-width tuple is **always suspect** in a hot path. Leave a `// PERF: clone here — owned by X, shared by Y` comment so the cost is explicit.
- Never use `Rc<RefCell<T>>` in public API surfaces. If a type needs it internally, wrap it completely and expose an owned interface.
- `Cell<T>` is acceptable for `Copy` types (counters, flags) in single-threaded code where interior mutability is structurally unavoidable.
- `Arc<Mutex<T>>` across thread boundaries: replace with channels or `Arc<RwLock<T>>` when reads dominate writes. Document the read/write ratio in a comment.

---

### 12.2 Lifetime Annotation Discipline

Rust's lifetime elision covers ~90% of cases. When explicit annotations appear, they carry contractual meaning.

**Rules:**
- Prefer elision. Add explicit lifetimes only when the compiler cannot infer the relationship, or when the relationship needs to be documented for the reader.
- `'static` bounds on function parameters are a design smell. They force heap allocation and prevent stack-local data. Justify every `'static` with a comment.
- Named lifetime parameters (`'arena`, `'doc`, `'frame`) must be semantically named when they represent a real domain concept, not just `'a`, `'b`.
- Struct lifetime parameters signal that the struct borrows from something outside itself — this constrains where the struct can live. If the lifetime bubbles up through three or more types, extract the data into an owned form.

```rust
// ❌ WRONG: 'a is meaningless noise
fn first<'a>(slice: &'a [u32]) -> Option<&'a u32> { slice.first() }

// ✅ ELIDE: compiler infers the same lifetime
fn first(slice: &[u32]) -> Option<&u32> { slice.first() }

// ✅ EXPLICIT + NAMED when the relationship is non-trivial and both inputs live
fn longest_in_arena<'arena>(a: &'arena str, b: &'arena str) -> &'arena str {
    if a.len() >= b.len() { a } else { b }
}
```

---

### 12.3 Type System Precision

#### 12.3.1 The Newtype Contract
Every primitive crossing a domain boundary must be wrapped:

```rust
// ❌ WRONG: a u64 can be passed where a UserId is expected
fn transfer_funds(from: u64, to: u64, amount: u64) { ... }

// ✅ CORRECT: compiler enforces domain separation
#[derive(Debug, Clone, Copy, PartialEq, Eq, Hash)]
pub struct UserId(pub u64);
#[derive(Debug, Clone, Copy, PartialEq, Eq, PartialOrd, Ord)]
pub struct Lamports(pub u64);

fn transfer_funds(from: UserId, to: UserId, amount: Lamports) { ... }
```

#### 12.3.2 Typestate Machines
Model lifecycle correctness in the type system, not in runtime flags:

```rust
// File handle lifecycle — illegal states are unrepresentable at compile time
struct File<State> { fd: RawFd, _state: PhantomData<State> }
struct Closed;
struct Open;

impl File<Closed> {
    pub fn open(path: &Path) -> io::Result<File<Open>> { ... }
}
impl File<Open> {
    pub fn read(&self, buf: &mut [u8]) -> io::Result<usize> { ... }
    pub fn close(self) -> File<Closed> { ... }
}
// File<Closed>::read does not exist — the compiler rejects the call
```

#### 12.3.3 `#[must_use]` Policy
- Every function returning `Result<T, E>` must be annotated `#[must_use]` or the return type itself must be `#[must_use]`.
- Builder `fn`s that return `Self` must be `#[must_use]`.
- Resource handles (database connections, GPU buffers, file descriptors) must be `#[must_use]`.
- `clippy::must_use_candidate` lint must be enabled (see §12.6).

#### 12.3.4 Sealed Traits
Public traits that must not be implemented outside the crate use the sealed pattern to enforce API stability:

```rust
mod private { pub trait Sealed {} }

pub trait DomainOperation: private::Sealed {
    fn execute(&self) -> Result<(), DomainError>;
}

// Only types in this crate can impl DomainOperation
impl private::Sealed for ConcreteOp {}
impl DomainOperation for ConcreteOp { ... }
```

---

### 12.4 Trait Design Laws

| Scenario | Rule |
| :--- | :--- |
| Hot path / zero-cost | Monomorphize: `fn process<T: Widget>(w: &T)` — static dispatch, inlined |
| Plugin or heterogeneous collection | `dyn Trait` with `Box<dyn Trait>` — virtual dispatch, heap allocated |
| Cross-thread trait objects | Always `dyn Trait + Send + Sync` — never omit bounds, the compiler will tell you once and cause pain later |
| Callback / closure argument | `impl Fn(T) -> U` over `Box<dyn Fn>` for single-call, `Box<dyn Fn>` for stored callbacks |
| Return type abstraction | `impl Trait` in return position for RPIT (Rust 1.75+); `Box<dyn Trait>` only when type erasure is a hard requirement |

**Laws:**
- A trait with more than 5 methods is likely two traits. Split by cohesion.
- Blanket impls (`impl<T: Foo> Bar for T`) belong **only** in the crate that defines either `Foo` or `Bar`. Orphan rule violations are always a design error, not a workaround opportunity.
- Never add `Clone + Debug` as supertrait bounds on library traits. This forces all implementors to derive them, breaking FFI types and resource handles.
- Object-safe traits: methods may not use `Self` as a non-receiver parameter, may not have generic type parameters, and may not use `impl Trait` in argument or return position.

---

### 12.5 Error Architecture (Rust)

**The two-library rule:**

| Crate type | Error library | Rationale |
| :--- | :--- | :--- |
| Library / kernel crate | `thiserror` | Typed, structured, stable API for callers |
| Binary / application | `anyhow` | Ergonomic context chaining; callers don't inspect |
| Shared workspace error types | `thiserror` | Shared types must be stable; `anyhow` is opaque |

**Rules:**
- Never use `Box<dyn std::error::Error>` at module or crate boundaries. It erases type information that callers need.
- Every `?` propagation on a foreign error type must have `.context("what was attempted")` or `.with_context(|| format!("…{}", val))` applied before propagation. A chain without context is a stack trace without line numbers.
- Error enum variants must carry **enough data to diagnose the problem without re-running the operation**: path, offending value, expected vs. actual.
- `unwrap()` and `expect()` in library code are never acceptable. In binary code, `expect("invariant: X must be Y at this point")` is acceptable only when the message reads as a **programmer invariant**, not a user-facing message.

```rust
// ❌ WRONG: opaque, callers can't match on variants
pub fn load(path: &Path) -> Result<Config, Box<dyn Error>> { ... }

// ✅ CORRECT: typed, structured, matchable
#[derive(Debug, thiserror::Error)]
pub enum ConfigError {
    #[error("cannot read config at {path}: {source}")]
    Io { path: PathBuf, #[source] source: io::Error },
    #[error("invalid TOML at {path}: {source}")]
    Parse { path: PathBuf, #[source] source: toml::de::Error },
    #[error("missing required key `{key}`")]
    MissingKey { key: &'static str },
}

pub fn load(path: &Path) -> Result<Config, ConfigError> {
    let text = fs::read_to_string(path)
        .map_err(|e| ConfigError::Io { path: path.to_owned(), source: e })?;
    toml::from_str(&text)
        .map_err(|e| ConfigError::Parse { path: path.to_owned(), source: e })
}
```

---

### 12.6 Async Discipline

Async Rust has unique failure modes that do not exist in synchronous code. These rules prevent the entire category.

**The async boundary contract:**
- `tokio::spawn` requires `Send + 'static`. Design spawnable tasks to own their data or use `Arc`-wrapped shared state from the start. Discovering this requirement after the fact leads to cascading refactors.
- Never hold a `std::sync::MutexGuard` across an `.await` point. The future may be scheduled on a different thread on resume. Use `tokio::sync::Mutex` for async contexts.
- Never hold a `RwLockReadGuard` or `RwLockWriteGuard` across `.await` for the same reason.

**Structured concurrency:**

```rust
// ❌ WRONG: fire-and-forget spawn with no lifecycle management
for task in tasks {
    tokio::spawn(process(task));  // No handle, no cancellation, no error propagation
}

// ✅ CORRECT: structured concurrency with JoinSet
let mut set = tokio::task::JoinSet::new();
for task in tasks {
    set.spawn(process(task));
}
while let Some(result) = set.join_next().await {
    result??;  // Propagates both join errors and task errors
}
```

**`select!` cancel-safety contract:**
- Every branch in a `tokio::select!` must be cancel-safe. When a future is dropped mid-execution by `select!`, it must not leave shared state in a half-updated condition.
- Document non-cancel-safe operations explicitly: `// CANCEL-UNSAFE: do not use in select! — holds lock across yield`.

**Async in hot paths:**
- Do not introduce `async` into a hot path (< 1ms budget) without first measuring. `tokio::spawn` has ~100ns overhead. `async fn` inlining (`#[inline(always)]`) may eliminate the cost; measure with `criterion`.
- Blocking operations (filesystem in `std::fs`, CPU-heavy computation, FFI calls > 100µs) must use `tokio::task::spawn_blocking`. Never call blocking code directly in an async context.

**Channel discipline:**
- `tokio::sync::mpsc` for fan-in (many senders, one receiver).
- `tokio::sync::broadcast` for fan-out with no guaranteed delivery.
- `tokio::sync::watch` for state replication (last-value-wins semantics).
- `tokio::sync::oneshot` for single request-response pairs.
- Never use `std::sync::mpsc` in async code — its blocking `recv()` will deadlock a tokio worker.

---

### 12.7 Clippy Lint Profile

The minimum enforced lint profile for all Zajfan Rust codebases. Add this to `lib.rs` / `main.rs` / workspace `Cargo.toml`:

```toml
# Cargo.toml (workspace-level)
[workspace.lints.rust]
unsafe_code = "forbid"          # Unsafe must be explicitly opt-in per crate
missing_docs = "warn"           # Public API must be documented
unused_must_use = "deny"

[workspace.lints.clippy]
# --- Correctness ---
all = { level = "deny", priority = -1 }
pedantic = { level = "warn", priority = -1 }

# Specific denies (zero tolerance)
unwrap_used = "deny"            # Use ? or expect() with invariant message
expect_used = "warn"            # Allowed with invariant message; forbidden in lib crates
clone_on_ref_ptr = "deny"       # Arc/Rc clones must be explicit intent
large_stack_frames = "warn"     # Flag functions with > 512 bytes of stack locals
large_futures = "warn"          # Flag futures > 1KB (move data to heap)
too_many_lines = "warn"         # > 100 lines per function triggers review
cognitive_complexity = "warn"   # Cyclomatic complexity > 15 triggers refactor

# Explicit allows (with rationale in-code)
# #[allow(clippy::too_many_arguments)]  — only on kernel math fns with named params
# #[allow(clippy::cast_precision_loss)] — only on f32/f64 conversions in geometry
```

**Every `#[allow(clippy::*)]` suppression in the codebase must include a comment:**

```rust
// ✅ CORRECT suppression — explains the invariant
#[allow(clippy::cast_precision_loss)]
// SAFETY: vertex_count is bounded by MAX_VERTICES (u32::MAX / 3), so u64 → f64 is exact.
let count_f = vertex_count as f64;

// ❌ WRONG — no justification
#[allow(clippy::unwrap_used)]
let val = map.get("key").unwrap();
```

---

### 12.8 Cargo Workspace Discipline

#### 12.8.1 Workspace Inheritance
Version, edition, and shared dependencies must be declared once at the workspace root:

```toml
# Cargo.toml (workspace root)
[workspace.package]
version = "1.0.0"
edition = "2021"
authors = ["Zajfan <zajferx@example.com>"]
license = "MIT OR Apache-2.0"
rust-version = "1.82"           # MSRV pinned; bumped consciously

[workspace.dependencies]
serde = { version = "1", features = ["derive"] }
tokio = { version = "1", features = ["full"] }
thiserror = "2"
```

```toml
# crates/my-crate/Cargo.toml
[package]
name = "my-crate"
version.workspace = true
edition.workspace = true

[dependencies]
serde.workspace = true
```

**Rules:**
- Every crate in the workspace inherits `version`, `edition`, and `rust-version` from the workspace root. Divergence requires a documented justification in the crate's `Cargo.toml`.
- `Cargo.lock` is committed for binaries; it is `.gitignore`d for pure libraries.
- Run `cargo deny check` in CI to gate on license violations, duplicate dependencies, and CVEs.

#### 12.8.2 Feature Flag Hygiene
- Features must be **additive only**. A feature may add functionality; it must never remove it. Non-additive features break downstream crates silently.
- Never use `default = ["std", "serde", "async"]` in a library targeting `no_std` environments. Ship `std` as a default only if `no_std` will never be a requirement.
- Mutually exclusive features (e.g., `backend-wgpu` vs `backend-vulkan`) must be documented explicitly with `# This feature is mutually exclusive with backend-vulkan.`
- Run `cargo check --no-default-features` in CI alongside `cargo check --all-features` to catch feature-gating regressions.

#### 12.8.3 Release Profile
```toml
[profile.release]
opt-level = 3
lto = "fat"               # Full link-time optimization across crates
codegen-units = 1         # Single codegen unit for maximum optimization
panic = "abort"           # Remove unwinding machinery (saves binary size ~15%)
strip = "debuginfo"       # Strip debug info from release; keep in debug

[profile.release-with-debug]
inherits = "release"
strip = false
debug = true
```

---

### 12.9 Memory Layout & Performance

#### 12.9.1 `repr` Discipline

| Attribute | Use case | Rule |
| :--- | :--- | :--- |
| `#[repr(C)]` | FFI-exposed structs, shared memory with C/C++ | Required on any type crossing an FFI boundary |
| `#[repr(transparent)]` | Newtypes wrapping a single field | Required when the newtype must be ABI-compatible with its inner type |
| `#[repr(u8)]` / `#[repr(i32)]` | C-compatible enums, wire protocols | Required for enums serialized to/from bytes or matched in C switch |
| `#[repr(packed)]` | Network packet headers, file format records | Use only when byte-exact layout is required; causes unaligned reads — always pair with `unsafe` read |
| `#[repr(align(N))]` | SIMD buffers, cache-line-padded atomics | Use `N = 64` for cache-line alignment, `N = 32` for AVX2, `N = 16` for SSE2/NEON |

#### 12.9.2 Inlining Strategy
```rust
// Hot path leaf functions — always inline
#[inline(always)]
fn dot(a: Vec3, b: Vec3) -> f32 { a.x * b.x + a.y * b.y + a.z * b.z }

// Error paths — never inline; keep I-cache clean
#[cold]
fn report_corruption(detail: &str) -> ! { panic!("mesh corruption: {detail}") }

// General: let the compiler decide (default, omit the attribute)
fn process_vertex(v: &Vertex) -> ProcessedVertex { ... }
```

#### 12.9.3 Iterator vs. Loop Policy
- Prefer iterator chains over `for` loops for data transformation pipelines. The optimizer can auto-vectorize iterator chains; hand-written loops often prevent it.
- Never call `.collect::<Vec<_>>()` mid-chain if the data is immediately consumed by the next combinator. Lazy chains allocate nothing.
- `.iter().map(...).collect()` that could be `.iter().for_each(...)` with an in-place mutation is a spurious allocation.
- Use `rayon::par_iter()` for CPU-bound data-parallel work on slices > 10K elements. Measure the crossover point; parallelism has overhead.

```rust
// ❌ WRONG: allocates an intermediate Vec
let total: u64 = data.iter()
    .map(|x| x.weight)
    .collect::<Vec<_>>()
    .iter()
    .sum();

// ✅ CORRECT: fully lazy, zero allocations
let total: u64 = data.iter().map(|x| x.weight).sum();
```

---

### 12.10 `unsafe` Contract

`unsafe` is a promise to the compiler that the programmer has verified invariants the type system cannot. Every use is a liability.

**The three non-negotiables:**

1. **Every `unsafe` block carries a `// SAFETY:` comment** that names the specific invariants being upheld, not just "this is safe":
   ```rust
   // ❌ WRONG
   unsafe { *ptr }

   // ✅ CORRECT
   // SAFETY: ptr is non-null and aligned to T, guaranteed by the allocation contract
   // of `Arena::alloc`, which returns pointers to initialized, properly-aligned slots.
   unsafe { *ptr }
   ```

2. **Minimize `unsafe` scope** to the single statement that requires it. Never wrap an entire function in `unsafe` when only one dereference needs it.

3. **Never use `unsafe` to escape the borrow checker.** If borrowing rules reject a design, the design has an aliasing or ownership bug. Fix the design. Transmutes, raw pointer casts, and `mem::forget` to work around borrow errors are deferred time bombs.

**`unsafe impl` rules:**
- `unsafe impl Send for T` / `unsafe impl Sync for T` requires documenting exactly why `T` is thread-safe (e.g., internal atomic operations, guaranteed non-aliasing, or single-thread-only use enforced by API).
- Never blanket `unsafe impl Send for *mut T` just because a `Mutex` protects the outer container. Prove it structurally.

---

### 12.11 Testing Discipline (Rust)

#### Structure
```
crates/my-crate/
├── src/
│   ├── lib.rs         # Inline unit tests: #[cfg(test)] mod tests { ... }
│   └── domain.rs      # Tests for domain logic live beside the code they test
└── tests/
    ├── integration.rs # Uses the crate's public API only
    └── snapshots/     # insta snapshot files (if using insta)
```

**Rules:**
- Unit tests live **in-module** (`#[cfg(test)]`), have access to `pub(crate)` internals, and test single functions in isolation.
- Integration tests in `tests/` treat the crate as a black box. They test the public API contract, not implementation details.
- Never use `std::time::Instant` or `std::thread::sleep` in tests to assert timing behavior. Use deterministic mocks.

#### Property-Based Testing (Mandatory for math & parsers)
Geometry kernels, numerical solvers, serialization codecs, and state machines must have property-based test coverage using `proptest`:

```rust
use proptest::prelude::*;

proptest! {
    #[test]
    fn mesh_weld_never_increases_vertex_count(
        threshold in 0.0001f32..0.1,
        seed in 0u64..u64::MAX,
    ) {
        let mesh = generate_test_mesh(seed);
        let before = mesh.vertices.len();
        let result = mesh.proximity_weld(&ProximityWeldSettings {
            threshold, ..Default::default()
        });
        prop_assert!(result.vertices_after <= before);
    }
}
```

#### Benchmark Discipline
- All performance-sensitive code paths must have criterion benchmarks in `benches/`.
- Benchmark names must identify the input size: `bench_bisect/1k_faces`, `bench_bisect/100k_faces`.
- Benchmark results must be committed to `docs/benchmarks/` as a baseline CSV. CI must fail if a PR regresses a benchmark by > 10%.

```toml
# Cargo.toml
[[bench]]
name = "mesh_ops"
harness = false           # Required for criterion
```

---

### 12.12 Module & Visibility Discipline

```rust
pub         // ← Stable public API — breaking changes require semver bump
pub(crate)  // ← Crate-internal interface — free to refactor, never expose
pub(super)  // ← Sibling-module interface — signals tight coupling; consider refactoring
pub(in path) // ← Explicit cross-module internal access — document the reason
```

**Rules:**
- Default visibility is `private`. Add `pub` only when a type or function is part of the deliberate public API.
- `pub use` re-exports in `lib.rs` define the crate's API surface. Everything not re-exported is considered private regardless of visibility marker.
- Module files must not exceed **500 lines** (Zajfan workspace standard). Split by cohesion when approaching the limit.
- Avoid `mod.rs` as a primary implementation file. Use named files (`mesh_warp.rs`, not `mesh_warp/mod.rs`) unless the module has sub-modules that justify the directory structure.

---

### 12.13 Serialization Boundary

Serialization is an I/O boundary. The same rules that apply to HTTP and database boundaries apply here.

```rust
// ❌ WRONG: internal types leaked to wire format; breaking internal refactors break the API
#[derive(Serialize, Deserialize)]
pub struct Mesh { pub half_edges: SlotMap<HalfEdgeKey, HalfEdge>, ... }

// ✅ CORRECT: separate wire type; internal type never serialized directly
#[derive(Serialize, Deserialize)]
pub struct MeshFile {
    pub version: u32,
    pub vertices: Vec<[f32; 3]>,
    pub faces: Vec<Vec<u32>>,
}
impl TryFrom<MeshFile> for Mesh { ... }
impl From<&Mesh> for MeshFile { ... }
```

**Serde attribute rules:**
- `#[serde(deny_unknown_fields)]` on all inbound deserialization structs. Unknown fields in untrusted data must be an error, not silently ignored.
- `#[serde(rename_all = "camelCase")]` or `#[serde(rename_all = "snake_case")]` must be declared at the struct level, never field-by-field, to ensure consistency.
- `#[serde(default)]` on fields that may be absent in older serialized versions; document the version at which the field was added.
- Never serialize cryptographic secrets, passwords, or session tokens. Mark such fields with `#[serde(skip)]`.

---

## 11. The Zajfan Code Rubric (The PR Scorecard)

Before any code is merged, published, or declared complete, it is evaluated against this checklist. Items marked **[Rust]** apply only to Rust codebases and reference §12.

- [ ] **1. Clean Root:** Are build/run scripts standardized and no loose files in the root?
- [ ] **2. Boundary Validation:** Is untrusted input parsed and validated at the perimeter?
- [ ] **3. Guard Clauses:** Is the happy path flat, un-nested, and preceded by clear guards?
- [ ] **4. Semantic Names:** Are all `Manager`, `Helper`, and `Data` black-hole names eradicated?
- [ ] **5. Typed Invariants:** Are illegal states unrepresentable via algebraic types / enums?
- [ ] **6. Explicit Errors:** Are expected failures returned as `Result` values rather than thrown?
- [ ] **7. Air-Gapped Layers:** Is domain logic free from database and transport leakage?
- [ ] **8. Resource Safety:** Are all allocations, descriptors, and connections tied to deterministic lifetimes?
- [ ] **9. Mechanical Pass:** Does the code compile with zero warnings across all linters?
- [ ] **10. Security & Sandboxing:** Is input validated, capabilities restricted, and vulnerabilities audited?
- [ ] **11. Tested Invariants:** Are edge cases tested with deterministic unit tests?
- [ ] **12. [Rust] Ownership Justified:** Are all `.clone()` calls on heap types > pointer-width accompanied by a `// PERF:` comment? Is every `Rc`/`Arc`/`RefCell` use the structurally necessary choice? (§12.1)
- [ ] **13. [Rust] Error Architecture:** Do library crates use `thiserror` with typed variants? Do all `?` propagations chain `.context()`? Is `unwrap()` absent from library code? (§12.5)
- [ ] **14. [Rust] Clippy Profile Enforced:** Does the crate compile with the workspace lint profile (`clippy::all = deny`, `unwrap_used = deny`)? Does every `#[allow]` carry a `// SAFETY:` or `// PERF:` justification? (§12.6)
- [ ] **15. [Rust] Async Contracts Met:** Are `std::sync::Mutex` guards absent across `.await` points? Is every `select!` branch evaluated for cancel-safety? Are blocking calls wrapped in `spawn_blocking`? (§12.6)
- [ ] **16. [Rust] Unsafe Justified:** Does every `unsafe` block have a `// SAFETY:` comment describing the upheld invariants? Is the scope minimized to the single unsafe statement? (§12.10)
- [ ] **17. [Rust] Serialization Boundary:** Are internal types kept off the wire? Do inbound `Deserialize` types carry `#[serde(deny_unknown_fields)]`? Are secrets marked `#[serde(skip)]`? (§12.13)

---
*Signed and ratified into the Zajfan ecosystem.*

