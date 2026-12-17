# C++ Hand-Audit & Refactoring Sheet
**Version:** 2.0.0
**Reference:** Zajfan Engineering Standard §6.1 (C++26 Systems Discipline), §6.3 (Real-Time Audio)
**Target Systems:** Native engines, geometry kernels, audio engines, CLI tools, multi-translation-unit libraries

Each check item lists what to grep for or observe, the failure signal, and the corrective action.
Pass = no instances violate the rule. Fail = at least one instance must be fixed before merge.

---

## 1. Memory Ownership & RAII (§6.1)

- [ ] **No raw `new` / `delete` for owned objects**
  *Grep:* `new ` and `delete ` (excluding placement new and `operator delete` overloads).
  *Fail:* `Mesh* mesh = new Mesh();` with manual `delete mesh;` somewhere in the codebase.
  *Fix:* `auto mesh = std::make_unique<Mesh>();` — RAII owns the lifetime, destructor fires deterministically.

- [ ] **No raw owning pointers in struct/class fields**
  *Grep:* Member declarations of the form `T* m_` or `T* name;` in class bodies.
  *Fail:* `private: AudioBuffer* m_buffer;` in a class with a hand-rolled destructor.
  *Fix:* `std::unique_ptr<AudioBuffer> m_buffer;` — Rule of Zero becomes automatic.

- [ ] **Buffer parameters use `std::span<T>`, not raw pointer + size pairs**
  *Grep:* Function parameters matching `T\* \w+, (int|size_t|uint\w+) \w+`.
  *Fail:* `void process(float* data, int count)` — bounds are not enforced by the type.
  *Fix:* `void process(std::span<float> data)` — bounds are part of the type, range-for works.

- [ ] **Non-owning string parameters use `std::string_view`, not `const std::string&`**
  *Grep:* `const std::string&` in function parameters where the callee only reads.
  *Fail:* `void log(const std::string& msg)` — forces heap allocation at call sites with string literals.
  *Fix:* `void log(std::string_view msg)` — zero allocation, works with literals, `std::string`, and `char[]`.

- [ ] **`std::shared_ptr` usage is justified**
  *Grep:* `shared_ptr<` — verify each is not a `unique_ptr` that grew shared semantics by habit.
  *Fail:* `shared_ptr<Shader>` passed into a single owner with no other holders.
  *Fix:* Use `unique_ptr` for single ownership. Add a `// SHARED: owned by both X and Y` comment when shared is correct.

---

## 2. Value Semantics & The Rule of Zero/Five

- [ ] **Value types follow the Rule of Zero**
  *Inspect:* Every class with RAII members (`unique_ptr`, `string`, `vector`) — verify no manual destructor, copy ctor, move ctor, or assignment operators are declared.
  *Fail:* A class with `~MyClass() {}` and `unique_ptr` members — the compiler generates correct defaults; the manual destructor suppresses move.
  *Fix:* Delete the manual destructor. If a custom destructor is needed, declare all five (destructor, copy ctor, copy assign, move ctor, move assign) explicitly or `= delete`/`= default` each.

- [ ] **Move constructors and move assignment are `noexcept`**
  *Grep:* `operator=(` and move constructor declarations — verify `noexcept` is present.
  *Fail:* `MyType(MyType&&)` without `noexcept` — STL containers fall back to copy instead of move on reallocation.
  *Fix:* `MyType(MyType&&) noexcept = default;` or `MyType(MyType&&) noexcept { ... }`.

- [ ] **`const` is applied to all member functions that do not mutate**
  *Grep:* Member function definitions — look for getters or query functions missing `const`.
  *Fail:* `std::string_view name() { return m_name; }` — prevents calling on `const` or `const&` instances.
  *Fix:* `[[nodiscard]] std::string_view name() const noexcept { return m_name; }`

- [ ] **Return values are not moved explicitly when NRVO applies**
  *Grep:* `return std::move(local_var);` where `local_var` is the unique return path.
  *Fail:* `return std::move(result);` — disables NRVO, forces a move constructor call that NRVO would have elided entirely.
  *Fix:* `return result;` — trust the compiler to elide. Only use `std::move` on return when returning a parameter or a different-typed subobject.

---

## 3. Error Architecture (§6.1)

- [ ] **All fallible functions return `std::expected<T, E>`, not exceptions**
  *Grep:* `throw ` and `catch ` in production paths (non-test, non-main).
  *Fail:* `throw std::runtime_error("parse failed")` inside a domain function.
  *Fix:* Return `std::expected<ParsedResult, ParseError>` with a typed error enum. Exceptions are permitted only at the outermost `main()` boundary to catch truly unrecoverable failures.

- [ ] **`[[nodiscard]]` on every `std::expected`-returning function**
  *Grep:* Function declarations returning `std::expected` or `zajfan::Result` without `[[nodiscard]]`.
  *Fail:* `Result<Config, ConfigError> load_config(std::filesystem::path path);` — silent discard compiles.
  *Fix:* `[[nodiscard]] Result<Config, ConfigError> load_config(std::filesystem::path path) noexcept;`

- [ ] **Error enums use `enum class` with an explicit underlying type**
  *Grep:* `enum ` (non-class) in domain headers — also `enum class` without explicit type.
  *Fail:* `enum ValidationError { Empty, TooLarge, BadHeader };` — implicit `int`, leaks into outer scope.
  *Fix:* `enum class ValidationError : uint8_t { Empty, TooLarge, BadHeader };`

- [ ] **Error propagation uses monadic chaining, not nested `if (!result)`**
  *Grep:* Chains of `if (!result_a) return ...; if (!result_b) return ...;` that could be `.and_then()`.
  *Fail:* Five sequential `std::expected` checks with manual early-return unwrapping.
  *Fix:* `return load_file(path).and_then(parse_config).and_then(validate_config);`

---

## 4. Modern Type Modeling (§6.1)

- [ ] **Sum types use `std::variant`, not inheritance hierarchies for closed sets**
  *Inspect:* Abstract base classes with a fixed, known set of concrete subclasses.
  *Fail:* `class Shape { virtual float area() = 0; }; class Circle : Shape {}; class Rect : Shape {};` — virtual dispatch overhead, heap allocation, no exhaustiveness enforcement.
  *Fix:* `using Shape = std::variant<Circle, Rectangle, Triangle>;` with `std::visit` for exhaustive dispatch.

- [ ] **`std::visit` uses the overload pattern for exhaustive matching**
  *Grep:* `std::visit(` — verify all variants are handled.
  *Fail:* `std::visit([](auto& s) { ... }, shape)` with a single generic lambda that ignores type.
  *Fix:*
  ```cpp
  std::visit(overloaded{
      [](const Circle& c) { return std::numbers::pi * c.radius * c.radius; },
      [](const Rectangle& r) { return r.width * r.height; },
  }, shape);
  ```
  The `overloaded` helper forces compile-time exhaustiveness.

- [ ] **Nullable returns use `std::optional<T>`, never `nullptr` on value types**
  *Grep:* Functions returning `T*` or `const T*` for optional results (not iterators or views).
  *Fail:* `const Node* find_node(NodeId id) const;` — caller must null-check a pointer; ownership unclear.
  *Fix:* `[[nodiscard]] std::optional<std::reference_wrapper<const Node>> find_node(NodeId id) const noexcept;`

- [ ] **Structured bindings used for multi-return functions**
  *Grep:* `auto pair = fn(); pair.first; pair.second;` or manual `.first`/`.second` access patterns.
  *Fail:* `auto result = compute_range(); float min = result.first; float max = result.second;`
  *Fix:* `auto [min, max] = compute_range();` — structured binding, semantically obvious.

---

## 5. Templates & Concepts (C++20/26)

- [ ] **Template constraints use `concept` / `requires`, not `enable_if` or `void_t`**
  *Grep:* `enable_if`, `void_t`, `enable_if_t` in template parameters.
  *Fail:* `template<typename T, typename = std::enable_if_t<std::is_arithmetic_v<T>>>` — unreadable error messages.
  *Fix:*
  ```cpp
  template<std::floating_point T>
  [[nodiscard]] constexpr T lerp(T a, T b, T t) noexcept { return a + (b - a) * t; }
  ```

- [ ] **Concepts are defined at the crate/module boundary, not inline in function signatures**
  *Inspect:* Complex `requires` clauses repeated across multiple functions.
  *Fail:* The same 4-line `requires (...)` clause copy-pasted into 6 function templates.
  *Fix:* Define a named concept once: `template<typename T> concept Numeric = std::is_arithmetic_v<T>;`

- [ ] **Perfect forwarding uses `std::forward`, not double-move**
  *Grep:* `std::move(` inside function templates accepting `T&&` parameters.
  *Fail:* `store(std::move(value))` inside `template<typename T> void register(T&& value)` — incorrectly moves lvalues.
  *Fix:* `store(std::forward<T>(value))` — preserves lvalue/rvalue category.

- [ ] **Variadic templates use fold expressions, not recursive specializations**
  *Grep:* Variadic template functions with recursive `Base` and `Recursive<Args...>` overloads.
  *Fail:* A recursive variadic `sum()` with a base case specialization — verbose, harder to debug.
  *Fix:* `template<typename... Ts> auto sum(Ts... vals) { return (vals + ...); }` — fold expression.

---

## 6. Constexpr & Compile-Time Computation

- [ ] **All pure, side-effect-free math functions are `constexpr`**
  *Grep:* Non-member math functions without `constexpr` — check if they access globals or perform I/O.
  *Fail:* `float deg_to_rad(float deg) { return deg * 3.14159f / 180.0f; }` — could be compile-time.
  *Fix:* `[[nodiscard]] constexpr float deg_to_rad(float deg) noexcept { return deg * std::numbers::pi_v<float> / 180.0f; }`

- [ ] **Compile-time-only computations use `consteval`**
  *Inspect:* `constexpr` functions that must never run at runtime (hash seed generation, protocol magic constants).
  *Fail:* A `constexpr` function that computes a compile-time lookup table, callable at runtime too.
  *Fix:* `consteval` — compiler rejects any attempt to call it at runtime.

- [ ] **Type invariants documented with `static_assert`**
  *Grep:* Struct/class definitions with layout assumptions — look for missing `static_assert`.
  *Fail:* `struct Vertex { float x, y, z, w; }` passed to a GPU without asserting its size and alignment.
  *Fix:* `static_assert(sizeof(Vertex) == 16); static_assert(alignof(Vertex) == 4);`

- [ ] **`if constexpr` replaces template specializations for simple branching**
  *Grep:* Pairs of template specializations that differ only in a type trait branch.
  *Fail:* Two full specializations of `serialize<float>` and `serialize<double>` with near-identical bodies.
  *Fix:* `if constexpr (std::is_same_v<T, float>) { ... } else { ... }` in a single template body.

---

## 7. Guard Clauses & Control Flow (§3.1)

- [ ] **No nested `if-else` pyramids (maximum 2 indentation levels)**
  *Inspect:* Function bodies — count brace nesting depth.
  *Fail:* A function where the happy path is indented 4+ levels inside nested conditions.
  *Fix:* Invert conditions into early-return guards at the function top. Happy path remains at base indentation.

- [ ] **Switch statements over `enum class` are exhaustive**
  *Grep:* `switch (` on `enum class` values — look for `default:` that masks missing cases.
  *Fail:* `switch (err) { case A: ...; default: break; }` — new enum variants are silently ignored.
  *Fix:* Remove `default:`. Compile with `-Wswitch` / `-Wswitch-enum` promoted to `-Werror`. Or use `std::visit` with the overloaded pattern.

---

## 8. Naming, Namespacing & Encapsulation (§2)

- [ ] **No `using namespace` in headers**
  *Grep:* `using namespace` in `.hpp`, `.h` files.
  *Fail:* `using namespace std;` in a shared header — pollutes every translation unit that includes it.
  *Fix:* Use fully qualified names in headers. `using namespace` is permissible only in `.cpp` function bodies.

- [ ] **Namespace hierarchy matches architectural tiers**
  *Inspect:* Namespace declarations — verify they mirror the `project::engine::subsystem` convention.
  *Fail:* Everything in a single flat `namespace app {}`.
  *Fix:* `namespace zajfan::kernel {}` for domain logic; `namespace zajfan::app {}` for UI/application code.

- [ ] **No `*Manager`, `*Helper`, or `*Utils` class names**
  *Grep:* `class.*Manager`, `class.*Helper`, `class.*Utils`, `class.*Common`.
  *Fail:* `class MeshManager` — unclear responsibility.
  *Fix:* Rename to the concrete mechanism: `MeshRegistry`, `MeshNormalizer`, `MeshLodSelector`.

- [ ] **Member variables use `m_` prefix**
  *Grep:* Private/protected member variable declarations — verify `m_` prefix.
  *Fail:* `private: float radius;` mixed with `float m_mass;` in the same class.
  *Fix:* Establish `m_` prefix consistently. Single style across the codebase.

- [ ] **Internal implementation details are in an `impl` or `detail` sub-namespace**
  *Inspect:* Public headers — look for helpers that callers should never use.
  *Fail:* `zajfan::hash_combine_internal()` visible in the public header.
  *Fix:* Move to `zajfan::detail::hash_combine()` — signals "not public API" by convention.

---

## 9. Concurrency & Atomics

- [ ] **`std::atomic` operations specify memory order explicitly**
  *Grep:* `.load()`, `.store()`, `.exchange()`, `compare_exchange_*` without a `memory_order` argument.
  *Fail:* `m_flag.load()` — defaults to `memory_order_seq_cst`, the strongest and most expensive ordering.
  *Fix:* Use the weakest correct ordering: `m_flag.load(std::memory_order_acquire)` for producer/consumer patterns. Document the ordering choice with a comment.

- [ ] **Lock-free SPSC queues are used for audio-thread / worker-thread communication**
  *Inspect:* Cross-thread data transfer paths in audio or render engines.
  *Fail:* `std::mutex` locked in a callback that runs on a real-time thread.
  *Fix:* Use a wait-free SPSC ring buffer. The producer writes; the consumer reads without synchronization beyond atomic index updates.

- [ ] **`std::jthread` used instead of `std::thread` for RAII thread management**
  *Grep:* `std::thread ` in class members or function-local variables.
  *Fail:* `std::thread m_worker;` with a hand-rolled `join()` in the destructor.
  *Fix:* `std::jthread m_worker;` — automatically joins on destruction and supports `std::stop_token` cancellation.

- [ ] **Shared mutable state protected by `std::shared_mutex` when reads dominate**
  *Grep:* `std::mutex` guarding data read by many threads and written rarely.
  *Fail:* A `std::mutex` protecting a configuration map read 10,000×/sec and written once at startup.
  *Fix:* `std::shared_mutex` with `std::shared_lock` for reads, `std::unique_lock` for writes.

---

## 10. Build System & Compiler Flags (§8)

- [ ] **CMake uses modern target-based commands only**
  *Grep:* `include_directories(`, `link_libraries(`, `add_definitions(` at the directory level.
  *Fail:* `include_directories(${PROJECT_SOURCE_DIR}/include)` — sets include paths globally, polluting all targets.
  *Fix:* `target_include_directories(my_lib PUBLIC include)` — scoped to the target, propagates correctly through linking.

- [ ] **Warning flags are set via `target_compile_options` and promoted to errors in CI**
  *Check:* CMakeLists or preset files — verify `-Wall -Wextra -Wpedantic -Wconversion -Wshadow -Werror` on all targets.
  *Fail:* Default CMake build with no warning flags — warnings accumulate silently.
  *Fix:* Add a `CompilerWarnings.cmake` module applied to all targets. Set `CMAKE_COMPILE_WARNING_AS_ERROR ON` in CI presets.

- [ ] **ASan + UBSan are enabled in a `Debug` or `Sanitize` preset**
  *Check:* CMakePresets.json or CMakeLists — verify `-fsanitize=address,undefined` is available in a non-Release config.
  *Fail:* No sanitizer preset; memory bugs and UB only manifest as sporadic crashes in production.
  *Fix:* Add a `CMakePresets.json` sanitize preset: `"cacheVariables": { "CMAKE_CXX_FLAGS": "-fsanitize=address,undefined,leak" }`.

- [ ] **TSan is enabled in a separate `ThreadSanitize` preset for concurrent code**
  *Check:* Presets or CMakeLists — verify `-fsanitize=thread` is available.
  *Fail:* Lock-free queues and atomic patterns never tested under TSan.
  *Fix:* Separate preset (TSan + ASan are mutually exclusive): `CMAKE_CXX_FLAGS: "-fsanitize=thread,undefined"`.

- [ ] **SIMD buffers carry explicit alignment**
  *Grep:* Float buffers used in audio DSP or vector math — check for `alignas`.
  *Fail:* `std::vector<float> m_samples` passed to AVX2 intrinsics — alignment is not guaranteed.
  *Fix:* `alignas(32) std::array<float, BLOCK_SIZE> m_samples;` or a custom `AlignedBuffer<float, 32>` allocator wrapper.

---

## 11. Real-Time Audio Constraints (§6.3)

- [ ] **Audio callback performs zero heap allocations or deallocations**
  *Grep:* `new`, `delete`, `malloc`, `free`, `std::vector::push_back` (may reallocate) in the audio callback path.
  *Fail:* `m_active_voices.push_back(new_voice);` inside `processBlock()`.
  *Fix:* Pre-allocate all buffers and voice slots in `audioDeviceAboutToStart`. Use an object pool from pre-allocated storage.

- [ ] **Audio callback acquires no mutexes or condition variables**
  *Grep:* `lock_guard`, `unique_lock`, `mutex::lock`, `condition_variable` reachable from the audio callback.
  *Fail:* `std::lock_guard lock(m_params_mutex);` inside the audio thread.
  *Fix:* Use `std::atomic` for single-value parameters. For command sequences, use a lock-free SPSC ring buffer.

- [ ] **Audio callback performs no I/O**
  *Grep:* `std::cout`, `std::cerr`, `printf`, file operations, `socket` calls reachable from the audio callback.
  *Fail:* `std::cout << "Voice triggered\n";` inside the audio callback — console I/O acquires a mutex internally.
  *Fix:* Write events to a lock-free log ring buffer. A separate worker thread drains and flushes to disk/console.

- [ ] **No `virtual` dispatch on the per-sample hot path**
  *Grep:* `virtual` member functions called inside innermost DSP loops.
  *Fail:* `m_processor->process_sample(input)` via a base-class pointer inside a per-sample loop.
  *Fix:* Use CRTP for static dispatch: `template<typename Derived> class Processor`; or inline the loop body with `std::visit` on a `std::variant<SynthA, SynthB>`.

---

## 12. Undefined Behavior & Performance Gates (§10)

- [ ] **`[[likely]]` / `[[unlikely]]` annotate branch-prediction-critical paths**
  *Inspect:* Hot loops with error/boundary checks.
  *Fail:* `if (index >= count)` in a per-vertex loop without hint — the branch predictor guesses.
  *Fix:* `if (index >= count) [[unlikely]] { report_oob(index); return; }` — CPU branch predictor learns the pattern.

- [ ] **Integer arithmetic is checked for overflow in debug builds**
  *Grep:* Signed integer arithmetic without overflow checks or use of `__builtin_add_overflow` / `std::add_overflow`.
  *Fail:* `int total = count * sizeof(T);` — `count * sizeof(T)` can overflow `int` on large inputs, causing UB.
  *Fix:* Use `size_t` for size arithmetic, or add: `ZAJFAN_ASSERT(count <= SIZE_MAX / sizeof(T), "overflow");`

- [ ] **No signed integer used for sizes, counts, or buffer indices**
  *Grep:* `int` or `long` used as array indices or loop counters over collections.
  *Fail:* `for (int i = 0; i < mesh.face_count(); ++i)` — mixing signed and unsigned triggers `-Wsign-conversion`.
  *Fix:* `for (std::size_t i = 0; i < mesh.face_count(); ++i)` or use range-for.

- [ ] **`[[nodiscard]]` applied to all factory functions and handle-returning functions**
  *Grep:* Functions returning `unique_ptr`, `Result`, `optional`, or resource handles — check for `[[nodiscard]]`.
  *Fail:* `unique_ptr<Shader> compile_shader(std::string_view src);` — silent discard compiles.
  *Fix:* `[[nodiscard]] unique_ptr<Shader> compile_shader(std::string_view src);`

---

*Signed: Zajfan Engineering Standard v2.0.0*
