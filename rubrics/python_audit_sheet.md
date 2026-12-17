# Python Hand-Audit & Refactoring Sheet
**Version:** 2.0.0
**Reference:** Zajfan Engineering Standard §6.4 (Application Discipline), §4 (Type Modeling), §5 (Error Architecture)
**Target Systems:** Data pipelines, geometry automation, AI/ML services, backend utilities (Python 3.11+)

Each check item lists what to grep for or observe, the failure signal, and the corrective action.
Pass = no instances violate the rule. Fail = at least one instance must be fixed before merge.

---

## 1. Type Annotation & Static Analysis Gate

- [ ] **All function signatures are fully annotated — parameters and return type**
  *Grep:* `def ` lines without `: <type>` on every parameter and `-> <type>` before the colon.
  *Fail:* `def parse_record(raw, offset):` — no type information; mypy/pyright cannot analyze callers.
  *Fix:* `def parse_record(raw: bytes, offset: int) -> ParsedRecord:` — every boundary is typed.

- [ ] **`mypy --strict` or `pyright --strict` passes with zero errors**
  *Command:* `mypy --strict src/` or `pyright src/`
  *Fail:* Any error from either tool, including `error: Cannot determine type of "x"`.
  *Fix:* Add annotations, replace `Any` with specific types, add `# type: ignore[code]` only with a comment explaining why.

- [ ] **`Any` is absent from production code**
  *Grep:* `Any` in `src/` (not `tests/`).
  *Fail:* `def process(data: Any) -> Any:` — erases all type safety for callers.
  *Fix:* Use `TypeVar`, `Generic[T]`, `Protocol`, or specific union types. If a truly heterogeneous type is needed, use `object` and narrow with `isinstance`.

- [ ] **`# type: ignore` suppressions carry an inline explanation**
  *Grep:* `# type: ignore` without a bracketed error code and comment.
  *Fail:* `result = external_lib.call()  # type: ignore` — reason unknown.
  *Fix:* `result = external_lib.call()  # type: ignore[no-untyped-call]  # library has no stubs`

- [ ] **`Protocol` used for structural typing at module boundaries**
  *Inspect:* Abstract base classes (`ABC`) with only abstract methods that describe a capability.
  *Fail:* `class Serializable(ABC): @abstractmethod def serialize(self) -> bytes: ...` — forces inheritance.
  *Fix:* `class Serializable(Protocol): def serialize(self) -> bytes: ...` — structural duck typing; any class with `serialize()` conforms without inheriting.

---

## 2. Data Modeling (§4)

- [ ] **Raw `dict` is never used as a domain type at module boundaries**
  *Grep:* `-> dict` and `dict[str, Any]` in function return types and dataclass fields.
  *Fail:* `def get_config() -> dict:` — callers have no type information about the shape.
  *Fix:* Use `@dataclass(frozen=True)`, Pydantic `BaseModel`, or `TypedDict` (for JSON interop only).

- [ ] **Frozen dataclasses used for value objects, Pydantic models for I/O boundaries**
  *Inspect:* All dataclasses — verify `frozen=True` for domain value types; mutable dataclasses only for accumulation.
  *Fail:* `@dataclass class IngestReceipt: bytes_processed: int` — mutable; can be accidentally modified post-creation.
  *Fix:* `@dataclass(frozen=True) class IngestReceipt: bytes_processed: int` — immutable value object.

- [ ] **Enums use `StrEnum` / `IntEnum` / `Enum` correctly by domain intent**
  *Inspect:* Every `Enum` subclass — verify the underlying type matches its usage.
  *Fail:* `class Status(Enum): ACTIVE = "active"` stored in a database column that expects a string — requires `.value` everywhere.
  *Fix:* `class Status(StrEnum): ACTIVE = "active"` — the enum IS a string; works directly in f-strings, DB drivers, and serializers.

- [ ] **`TypeAlias` or `type` statement used for domain type aliases**
  *Grep:* Bare `= ` assignments to complex type expressions at module level.
  *Fail:* `AccountId = str` — creates a plain alias with no IDE/type-checker visibility.
  *Fix:* `type AccountId = str` (Python 3.12) or `AccountId: TypeAlias = Annotated[str, "AccountId"]` — explicit alias visible to all tools.

- [ ] **`TypedDict` used only for JSON/external data interchange, not internal domain types**
  *Inspect:* `TypedDict` usages — verify they represent external wire formats, not internal domain state.
  *Fail:* A `TypedDict` used as the primary domain entity passed through 5 layers of business logic.
  *Fix:* Convert to `@dataclass(frozen=True)` or Pydantic `BaseModel` for internal use. `TypedDict` stays at the serialization boundary only.

---

## 3. Error Architecture (§5)

- [ ] **No bare `except:` or `except Exception:` without re-raise**
  *Grep:* `except:` and `except Exception:` in production `src/` code.
  *Fail:* `except Exception: pass` — silently swallows all failures including `KeyboardInterrupt` and `SystemExit`.
  *Fix:* Catch only the specific expected exception(s): `except (KeyError, ValueError) as err:`. If a broad catch is unavoidable, always re-raise or log and re-raise: `except Exception: logger.exception("unexpected"); raise`.

- [ ] **Domain validation failures are returned as values, not raised as exceptions**
  *Grep:* `raise ValueError(`, `raise TypeError(` inside domain calculation functions.
  *Fail:* `def calculate_discount(price: float, rate: float) -> float: if rate > 1: raise ValueError("rate")` — forces callers into try/catch for predictable business rules.
  *Fix:* Return a `Result[float, DiscountError]` type or `float | None` with documented semantics. Reserve `raise` for programmer invariants and infrastructure faults.

- [ ] **Custom exception hierarchy has a domain base class**
  *Grep:* `raise Exception(` and `raise RuntimeError(` in domain code.
  *Fail:* Raw `Exception` raised from business logic — callers cannot distinguish domain errors from infrastructure panics.
  *Fix:* Define `class DomainError(Exception): pass` and subclass it: `class InsufficientFundsError(DomainError): ...`

- [ ] **`ExceptionGroup` used for aggregating async task failures (Python 3.11+)**
  *Inspect:* `asyncio.gather()` calls with `return_exceptions=True` where individual errors are silently lost.
  *Fail:* `results = await asyncio.gather(*tasks, return_exceptions=True)` with no per-result error inspection.
  *Fix:* Use `async with asyncio.TaskGroup() as tg:` — raises `ExceptionGroup` on any task failure, with full per-task tracebacks.

- [ ] **Context variables (`contextlib.contextmanager`) used for resource lifecycles**
  *Grep:* `try: ... finally: resource.close()` patterns.
  *Fail:* Manual `try/finally` to close a database connection or file handle.
  *Fix:* Wrap in a `@contextmanager` or use `contextlib.closing()`. All resource acquisition and release is paired in one place.

---

## 4. Async Discipline (§6.4)

- [ ] **Blocking I/O is never called directly inside `async def` functions**
  *Grep:* `open(`, `requests.get(`, `time.sleep(`, `subprocess.run(` inside `async def` bodies.
  *Fail:* `async def load_data(): content = open(path).read()` — blocks the event loop thread.
  *Fix:* Use `aiofiles.open()`, `httpx.AsyncClient`, `asyncio.sleep()`, `asyncio.create_subprocess_exec()`.

- [ ] **`asyncio.TaskGroup` used for structured concurrency (Python 3.11+)**
  *Grep:* `asyncio.gather(` without `return_exceptions=True`.
  *Fail:* `await asyncio.gather(task_a(), task_b())` — if `task_a` fails, `task_b` is cancelled silently with no error.
  *Fix:*
  ```python
  async with asyncio.TaskGroup() as tg:
      a = tg.create_task(task_a())
      b = tg.create_task(task_b())
  # Both results available; any exception is raised as ExceptionGroup
  ```

- [ ] **`asyncio.Semaphore` used to limit concurrency on external services**
  *Grep:* Loops that spawn many `asyncio.create_task()` or `TaskGroup` tasks without a semaphore.
  *Fail:* `async with TaskGroup() as tg: for url in urls: tg.create_task(fetch(url))` — sends 10,000 concurrent requests.
  *Fix:* `sem = asyncio.Semaphore(32); async with sem: await fetch(url)` — caps concurrency at 32.

- [ ] **`async def` functions without `await` are removed**
  *Grep:* `async def` function bodies with no `await` keyword.
  *Fail:* `async def get_name(self) -> str: return self._name` — allocates a coroutine for no reason.
  *Fix:* Remove `async`. Return the value directly.

---

## 5. Functional Core, Imperative Shell (§6.4)

- [ ] **Domain calculation functions have no I/O side effects**
  *Grep:* `open(`, `requests.`, `db.`, `print(` inside functions that compute or transform domain values.
  *Fail:* `def calculate_tax(cart: Cart) -> Decimal: rate = db.fetch_rate(cart.region)` — untestable in isolation.
  *Fix:* `def calculate_tax(cart: Cart, rate: TaxRate) -> Decimal:` — inject dependencies; keep the function pure.

- [ ] **Immutability enforced at the domain boundary**
  *Grep:* Mutation of function parameters (`param.field = ...`, `param.append(...)`) in domain functions.
  *Fail:* `def apply_discount(order: Order): order.total *= 0.9` — mutates the caller's object.
  *Fix:* `def apply_discount(order: Order, rate: Decimal) -> Order: return dataclasses.replace(order, total=order.total * rate)` — returns a new instance.

- [ ] **`itertools` and generators used for lazy pipelines, not list comprehensions**
  *Grep:* `[f(x) for x in large_sequence]` where the result is immediately passed to another function.
  *Fail:* `filtered = [x for x in records if x.valid]` passed to `process(filtered)` — allocates a full list in memory.
  *Fix:* `filtered = (x for x in records if x.valid)` or `itertools.filterfalse(...)` — lazy, zero intermediate allocation.

- [ ] **`functools.cache` / `lru_cache` applied to pure, deterministic functions called repeatedly**
  *Inspect:* Functions called in loops with the same arguments.
  *Fail:* `def compute_basis(n: int) -> Matrix:` called 50,000 times per frame with the same `n` values.
  *Fix:* `@functools.cache def compute_basis(n: int) -> Matrix:` — computed once, cached forever for each `n`.

---

## 6. Resource & Path Discipline (§6.4)

- [ ] **`pathlib.Path` used exclusively — no `os.path` string manipulation**
  *Grep:* `os.path.join(`, `os.path.exists(`, `os.path.dirname(`, `os.getcwd()`.
  *Fail:* `config_path = os.path.join(base_dir, "config", "app.toml")` — platform-sensitive string concatenation.
  *Fix:* `config_path = Path(base_dir) / "config" / "app.toml"` — cross-platform, type-safe, IDE-navigable.

- [ ] **All file, network, and database resources use `with` context managers**
  *Grep:* `open(` without `with`, `httpx.Client()` without `with`, `sqlite3.connect(` without `with`.
  *Fail:* `f = open(path); data = f.read()` — file left open if an exception occurs.
  *Fix:* `with open(path) as f: data = f.read()` — guaranteed close on exit, error or not.

- [ ] **Unbounded file reads are forbidden — always read in chunks or with a size ceiling**
  *Grep:* `.read()` without a byte argument on file handles receiving external data.
  *Fail:* `content = f.read()` on a file received via upload endpoint — can exhaust memory.
  *Fix:* `content = f.read(MAX_FILE_BYTES)` with a defined ceiling, or use chunked iteration: `for chunk in iter(lambda: f.read(65536), b""):`.

- [ ] **Temporary files use `tempfile` and are cleaned up with `TemporaryDirectory`**
  *Grep:* `open("/tmp/` and manually constructed temp file paths.
  *Fail:* `tmp_path = f"/tmp/work_{os.getpid()}.bin"` — not cleaned up on exception; path is predictable.
  *Fix:* `with tempfile.TemporaryDirectory() as tmp: work = Path(tmp) / "work.bin"` — cleaned up on context exit.

---

## 7. Security & Input Validation (§10)

- [ ] **Pydantic `BaseModel` or `TypedDict` with schema validation at every I/O boundary**
  *Inspect:* Every HTTP handler, file parser, and IPC receiver — verify input is validated before use.
  *Fail:* `config = json.loads(text)` passed directly to domain logic — no validation; malformed data reaches business rules.
  *Fix:* `config = ConfigModel.model_validate_json(text)` — Pydantic validates shape, types, and constraints.

- [ ] **`subprocess` calls never use `shell=True` with interpolated values**
  *Grep:* `subprocess.run(` and `subprocess.Popen(` with `shell=True`.
  *Fail:* `subprocess.run(f"convert {user_filename}", shell=True)` — command injection vulnerability.
  *Fix:* `subprocess.run(["convert", user_filename], shell=False)` — passes arguments as a list; shell injection is impossible.

- [ ] **SQL queries use parameterized statements, never f-string interpolation**
  *Grep:* `f"SELECT` and `f"INSERT` and `"SELECT.*{` in database query strings.
  *Fail:* `cursor.execute(f"SELECT * FROM users WHERE id = {user_id}")` — SQL injection.
  *Fix:* `cursor.execute("SELECT * FROM users WHERE id = ?", (user_id,))` — parameterized; driver escapes correctly.

- [ ] **`secrets` module used for token generation, never `random`**
  *Grep:* `random.` in code that generates tokens, passwords, session IDs, or CSRF keys.
  *Fail:* `token = str(random.getrandbits(128))` — `random` is seeded and predictable; not cryptographically secure.
  *Fix:* `token = secrets.token_urlsafe(32)` — cryptographically strong, OS entropy source.

- [ ] **File paths from external input are sanitized against path traversal**
  *Grep:* `open(user_input)` and `Path(user_input)` without normalization.
  *Fail:* `Path(base_dir) / user_supplied_name` where `user_supplied_name` could be `../../etc/passwd`.
  *Fix:* `safe = (Path(base_dir) / user_supplied_name).resolve(); assert safe.is_relative_to(base_dir)` — rejects traversal attempts.

---

## 8. Performance & Memory (§6.4)

- [ ] **`__slots__` declared on hot-path classes with many instances**
  *Inspect:* Classes instantiated thousands of times per second (vertices, samples, events).
  *Fail:* `class Vertex: def __init__(self, x, y, z): self.x = x; self.y = y; self.z = z` — each instance carries a `__dict__` (40–200 bytes overhead).
  *Fix:* `class Vertex: __slots__ = ("x", "y", "z")` — no per-instance dict; measurably lower memory and faster attribute access.

- [ ] **`array.array` or `numpy` / `memoryview` used for numeric buffers, not `list[float]`**
  *Grep:* `list[float]` and `List[float]` in class fields storing audio samples, geometry coordinates, or pixel data.
  *Fail:* `samples: list[float] = []` for audio buffer — 56 bytes per float (Python object overhead) instead of 4.
  *Fix:* `samples: array.array = array.array("f")` or `numpy.ndarray` for large buffers — C-level memory layout.

- [ ] **Generator expressions replace list comprehensions in pipelines**
  *Grep:* `[... for ... in ...]` passed directly to `sum()`, `max()`, `any()`, `all()`, or another comprehension.
  *Fail:* `total = sum([x.weight for x in records])` — allocates a full list just to sum it.
  *Fix:* `total = sum(x.weight for x in records)` — generator; no intermediate allocation.

- [ ] **`weakref` used for caches that should not prevent garbage collection**
  *Grep:* `dict` or `list` caches that hold object references where the cache should not be the last reference.
  *Fail:* A module-level `_cache: dict[int, Node] = {}` that retains objects even after the caller drops its reference.
  *Fix:* `_cache: weakref.WeakValueDictionary[int, Node] = weakref.WeakValueDictionary()` — cache releases entries when no other reference exists.

---

## 9. Testing Discipline (§9)

- [ ] **Test names follow `test_<fn>_when_<condition>_should_<outcome>`**
  *Grep:* `def test_` without "when" and "should" clauses.
  *Fail:* `def test_validate():` — no condition, no expectation.
  *Fix:* `def test_validate_when_payload_empty_should_return_error():`

- [ ] **`@pytest.mark.parametrize` used for data-driven test cases**
  *Inspect:* Tests with multiple `assert` blocks or copy-pasted test bodies with different inputs.
  *Fail:* Three separate `test_validate_empty`, `test_validate_too_large`, `test_validate_bad_header` functions with identical structure.
  *Fix:*
  ```python
  @pytest.mark.parametrize("payload,expected_error", [
      (b"",          "PAYLOAD_EMPTY"),
      (b"x" * 2**21, "PAYLOAD_TOO_LARGE"),
      (b"\xff" * 16, "INVALID_MAGIC"),
  ])
  def test_validate_when_invalid_payload_should_return_error(payload, expected_error): ...
  ```

- [ ] **`hypothesis` used for property-based testing of math primitives and parsers**
  *Check:* `pyproject.toml` dev dependencies include `hypothesis`. Geometry, numerical, and serialization code has `@given(...)` tests.
  *Fail:* Only hand-crafted test inputs for a mesh weld algorithm or coordinate transformer.
  *Fix:*
  ```python
  from hypothesis import given, strategies as st
  @given(st.floats(min_value=-1e6, max_value=1e6, allow_nan=False))
  def test_deg_to_rad_round_trips_correctly(degrees): ...
  ```

- [ ] **No `time.sleep()` in tests for async sequencing**
  *Grep:* `time.sleep(` and `asyncio.sleep(` in test files.
  *Fail:* `time.sleep(0.1)` to wait for an async task to complete — flaky on slow CI.
  *Fix:* Use `pytest-asyncio` with proper `await`; use `asyncio.Event` or queue synchronization instead of timing.

- [ ] **Coverage gate is set in `pyproject.toml`**
  *Check:* `[tool.pytest.ini_options]` or `[tool.coverage.report]` contains `fail_under = 80` (or higher for domain code).
  *Fail:* No coverage threshold; coverage silently degrades.
  *Fix:* `[tool.coverage.report] fail_under = 80` and run `pytest --cov=src --cov-fail-under=80`.

---

## 10. Tooling Gates (§8)

- [ ] **`ruff check` passes with zero warnings as errors**
  *Command:* `ruff check src/`
  *Fail:* Any ruff warning present.
  *Fix:* Resolve each warning. Use `# noqa: CODE` only with an inline comment: `# noqa: E501  # URL cannot be shortened`.

- [ ] **`ruff format` produces no diff**
  *Command:* `ruff format --check src/`
  *Fail:* Any formatting difference detected.
  *Fix:* Run `ruff format src/` and commit the result.

- [ ] **`bandit -r src/` passes with zero high-severity findings**
  *Command:* `bandit -r src/ -ll`
  *Fail:* Any `HIGH` severity finding (SQL injection, `shell=True`, hardcoded password, `assert` for security).
  *Fix:* Resolve the finding; suppress with `# nosec BXXX` only with a documented justification comment.

- [ ] **`pip-audit` or `safety check` passes with zero high/critical CVEs**
  *Command:* `pip-audit` or `safety check -r requirements.txt`
  *Fail:* Any unresolved high or critical advisory.
  *Fix:* Upgrade the dependency or add a documented ignore entry with a review date.

---

*Signed: Zajfan Engineering Standard v2.0.0*
