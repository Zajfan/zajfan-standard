# C# / .NET Hand-Audit & Refactoring Sheet
**Version:** 2.0.0
**Reference:** Zajfan Engineering Standard §6.4 (Application Discipline), §4 (Type Modeling), §5 (Error Architecture)
**Target Systems:** Enterprise services, backend APIs (.NET 8/9), Blazor/Razor apps, Unity plugins (C# 12+)

Each check item lists what to grep for or observe, the failure signal, and the corrective action.
Pass = no instances violate the rule. Fail = at least one instance must be fixed before merge.

---

## 1. Nullable Reference Types & Null Safety (§4)

- [ ] **`<Nullable>enable</Nullable>` is set in every `.csproj`**
  *Check:* Every `.csproj` file — verify `<Nullable>enable</Nullable>` is present (or inherited from `Directory.Build.props`).
  *Fail:* Missing `<Nullable>enable</Nullable>` — the compiler treats all reference types as nullable by default.
  *Fix:* Add to `Directory.Build.props` at the solution root: `<Nullable>enable</Nullable>` applies to the entire solution.

- [ ] **The null-forgiving operator `!` carries a justification comment**
  *Grep:* `!` at the end of expressions (e.g. `value!`, `config.Value!`).
  *Fail:* `var id = GetUser()!.Id;` — suppresses a nullable warning without explanation.
  *Fix:* Add a comment: `var id = GetUser()!.Id; // null-safe: GetUser() returns null only before Initialize(), which is called in ctor`.

- [ ] **`ArgumentNullException.ThrowIfNull()` guards all public method parameters**
  *Grep:* `public` and `internal` methods with reference-type parameters — check for null guards at entry.
  *Fail:* `public void Register(UserProfile profile) { _store.Add(profile); }` — silent NPE if `profile` is null.
  *Fix:* `ArgumentNullException.ThrowIfNull(profile);` as the first statement — throws with the parameter name automatically.

- [ ] **Pattern matching used for null checks, not `== null` comparisons**
  *Grep:* `if (value == null)` and `if (value != null)`.
  *Fail:* `if (result != null) { Process(result); }` — verbose; doesn't take advantage of the type narrowing.
  *Fix:* `if (result is not null) { Process(result); }` or `if (result is { } r) { Process(r); }` — compiler narrows the type after the check.

---

## 2. Modern Type Modeling (§4)

- [ ] **Value objects use `readonly record struct`, not class with `Equals` override**
  *Grep:* Classes overriding `Equals()` and `GetHashCode()` to implement value semantics.
  *Fail:* `public class UserId { public Guid Value; public override bool Equals(object? o) => ... }` — 40+ boilerplate bytes.
  *Fix:* `public readonly record struct UserId(Guid Value);` — structural equality, immutability, and deconstruction for free.

- [ ] **DTOs and domain events use `record`, not `class` with init-only properties**
  *Grep:* `class` types with all `{ get; init; }` properties and no methods.
  *Fail:* `public class IngestReceipt { public Guid Id { get; init; } ... }` — verbose; no structural equality.
  *Fix:* `public record IngestReceipt(Guid Id, long BytesProcessed, int RecordCount);` — primary constructor, `with` expressions, structural equality.

- [ ] **Required properties (C# 11) used instead of non-nullable constructor parameters where init makes sense**
  *Inspect:* Records and classes with 5+ constructor parameters where most are optional in some scenarios.
  *Fail:* A 10-parameter constructor where callers must pass `null` for most parameters.
  *Fix:* Use `required` properties with an object initializer: `new Config { ConnectionString = "...", TimeoutMs = 5000 }` — compiler enforces all `required` fields are set.

- [ ] **Discriminated unions modeled with sealed class hierarchies or `OneOf<T1, T2>`**
  *Inspect:* `bool IsSuccess` + `string? ErrorMessage` + `T? Value` on the same type.
  *Fail:* `class Result { public bool Ok; public string? Error; public T? Value; }` — illegal states representable (Ok=true, Error non-null).
  *Fix:* Use `OneOf<TSuccess, TError>` from the `OneOf` package, or a sealed class hierarchy:
  ```csharp
  public abstract record ValidationResult;
  public sealed record Success(IngestReceipt Receipt) : ValidationResult;
  public sealed record Failure(ValidationError Error) : ValidationResult;
  ```

- [ ] **`enum` types use explicit underlying type and are exhaustively switched**
  *Grep:* `enum` declarations without an explicit type, and `switch` statements on enums with a catch-all `default`.
  *Fail:* `enum Status { Active, Inactive }` switched with `default: break` — new variants are silently ignored.
  *Fix:* `enum Status : byte { Active, Inactive }`. Use exhaustive switch expression:
  ```csharp
  string label = status switch {
      Status.Active   => "Active",
      Status.Inactive => "Inactive",
      _               => throw new UnreachableException($"Unhandled: {status}"),
  };
  ```

---

## 3. Error Architecture (§5)

- [ ] **Domain validation failures are returned as `Result<T, TError>`, not thrown**
  *Grep:* `throw new` inside domain service methods for predictable business rule failures.
  *Fail:* `throw new ValidationException("rate must be ≤ 1")` inside a discount calculation — forces callers to use try/catch for a business rule.
  *Fix:* Return `Result<Decimal, DiscountError>` using `FluentResults`, `ErrorOr`, or `OneOf`. Exceptions are for unexpected infrastructure faults only.

- [ ] **Custom exception types extend a domain base exception**
  *Grep:* `throw new Exception(` and `throw new ApplicationException(` in domain code.
  *Fail:* `throw new Exception("record not found")` — indistinguishable from a framework exception.
  *Fix:* Define `class DomainException : Exception {}` and subclass it: `class RecordNotFoundException(string id) : DomainException($"Record {id} not found")`.

- [ ] **API errors use `ProblemDetails` (RFC 7807), not raw string responses**
  *Inspect:* Controller error responses and middleware exception handlers.
  *Fail:* `return BadRequest("validation failed")` — no structured machine-readable error body.
  *Fix:* Use `TypedResults.Problem(detail: "...", statusCode: 400)` or the built-in `ProblemDetails` type with `title`, `detail`, `type`, and `extensions`.

- [ ] **`catch` blocks never swallow exceptions silently**
  *Grep:* `catch` blocks containing only a comment or `// ignored` with no logging or re-throw.
  *Fail:* `try { ... } catch (Exception) { }` — silent swallow; failures become invisible.
  *Fix:* At minimum log: `catch (Exception ex) { _logger.LogError(ex, "Failed to ..."); throw; }` — always re-throw unless you have an explicit documented reason not to.

---

## 4. Async & CancellationToken Discipline (§6.4)

- [ ] **Every `async` method accepts `CancellationToken cancellationToken = default`**
  *Grep:* `async Task` and `async ValueTask` method signatures without `CancellationToken`.
  *Fail:* `public async Task<Config> LoadAsync()` — cannot be cancelled by callers or timeout handlers.
  *Fix:* `public async Task<Config> LoadAsync(CancellationToken cancellationToken = default)` — forward the token to every awaited call inside.

- [ ] **`ConfigureAwait(false)` used in library code (not application code)**
  *Grep:* `await ` calls in library/infrastructure crates without `.ConfigureAwait(false)`.
  *Fail:* `var data = await repository.GetAsync();` in a library — may deadlock on `SynchronizationContext`-bound runtimes (e.g., WinForms, old ASP.NET).
  *Fix:* `var data = await repository.GetAsync().ConfigureAwait(false);` in all library-layer code. Application layers (controllers, Blazor components) may omit it.

- [ ] **No `async void` methods except event handlers**
  *Grep:* `async void` in non-event-handler contexts.
  *Fail:* `private async void LoadData()` called as a fire-and-forget — exceptions thrown inside are unobservable and crash the process.
  *Fix:* Change to `private async Task LoadDataAsync()`. Fire-and-forget requires explicit `_ = LoadDataAsync().ContinueWith(t => Log(t.Exception), TaskContinuationOptions.OnlyOnFaulted)`.

- [ ] **`ValueTask<T>` used for hot-path methods that frequently complete synchronously**
  *Inspect:* `Task<T>` returned from cache-read, in-memory lookup, or trivially-satisfied awaitable operations called millions of times per second.
  *Fail:* `public Task<User?> FindInCache(UserId id)` returns a completed `Task.FromResult(null)` 90% of the time — allocates a `Task` object per call.
  *Fix:* `public ValueTask<User?> FindInCache(UserId id)` — zero allocation when the result is immediately available.

- [ ] **`IAsyncEnumerable<T>` used for streaming data, not `Task<IEnumerable<T>>`**
  *Grep:* `Task<IEnumerable<`, `Task<List<`, `Task<IReadOnlyList<` in service and repository methods dealing with potentially large result sets.
  *Fail:* `Task<IEnumerable<LogEntry>> GetLogsAsync()` — buffers the entire result set in memory before returning.
  *Fix:* `IAsyncEnumerable<LogEntry> StreamLogsAsync()` — caller processes each item as it arrives; `await foreach`.

---

## 5. Memory & Performance Discipline (§6.1)

- [ ] **`Span<T>` / `ReadOnlySpan<T>` used for zero-copy buffer operations**
  *Grep:* `byte[]` parameters and `string` parameters in parsing and processing functions.
  *Fail:* `void ParsePacket(byte[] data)` — creates a full array copy at every call site.
  *Fix:* `void ParsePacket(ReadOnlySpan<byte> data)` — zero-copy view over any contiguous memory source.

- [ ] **`ArrayPool<T>` used for large temporary arrays**
  *Grep:* `new byte[` and `new T[` for large allocations in hot paths (> 1 KB).
  *Fail:* `var buffer = new byte[65536];` allocated per request in a high-throughput handler — heavy GC pressure.
  *Fix:*
  ```csharp
  var buffer = ArrayPool<byte>.Shared.Rent(65536);
  try { ... }
  finally { ArrayPool<byte>.Shared.Return(buffer); }
  ```

- [ ] **`IDisposable` resources use `using var` or `using` block — no manual `Dispose()`**
  *Grep:* `.Dispose()` called manually outside of a finalizer or `IDisposable` implementation.
  *Fail:* `var stream = new FileStream(path, FileMode.Open); ... stream.Dispose();` — not disposed on exception.
  *Fix:* `using var stream = new FileStream(path, FileMode.Open);` — disposed on scope exit, error or not.

- [ ] **LINQ chains do not materialize with `.ToList()` unnecessarily mid-chain**
  *Grep:* `.ToList()` and `.ToArray()` on IQueryable or IEnumerable that is immediately consumed by another LINQ method.
  *Fail:* `var active = users.Where(u => u.IsActive).ToList().Select(u => u.Name).ToList()` — two unnecessary materializations.
  *Fix:* `var activeNames = users.Where(u => u.IsActive).Select(u => u.Name).ToList()` — one pass, one allocation.

- [ ] **`Any()` used instead of `Count() > 0`**
  *Grep:* `.Count() > 0`, `.Count() == 0`, `.Count() != 0` in boolean expressions.
  *Fail:* `if (orders.Count() > 0)` on an `IQueryable` — executes a `COUNT(*)` SQL query when only existence is needed.
  *Fix:* `if (orders.Any())` — executes `SELECT TOP 1` or `EXISTS`, far cheaper.

---

## 6. Dependency Injection & Architecture (§7)

- [ ] **Dependencies are injected via constructor — no `ServiceLocator` pattern**
  *Grep:* `IServiceProvider.GetService(` and `IServiceProvider.GetRequiredService(` outside of `Program.cs` / composition root.
  *Fail:* `var repo = _services.GetRequiredService<IUserRepository>();` inside a domain service.
  *Fix:* Inject `IUserRepository repo` via the constructor. The composition root wires the graph once.

- [ ] **Service lifetime (Singleton / Scoped / Transient) is documented in registration**
  *Inspect:* `AddSingleton`, `AddScoped`, `AddTransient` calls in DI setup.
  *Fail:* `services.AddSingleton<IOrderService, OrderService>()` where `OrderService` injects a `DbContext` (Scoped) — captive dependency bug; the DbContext is captured in a Singleton forever.
  *Fix:* Add a comment: `// Scoped: one per request — holds EF DbContext`. Verify lifetimes: Singleton must only depend on Singleton; Scoped may depend on Scoped or Singleton.

- [ ] **`IOptions<T>` used for configuration, not `IConfiguration` directly in services**
  *Grep:* `IConfiguration` injected into services below the composition root.
  *Fail:* `private readonly IConfiguration _config; ... _config["Database:ConnectionString"]` — string-keyed, no type safety, no validation at startup.
  *Fix:* Define `class DatabaseOptions { public string ConnectionString { get; set; } = ""; }`. Inject `IOptions<DatabaseOptions>`. Validate at startup with `services.AddOptions<DatabaseOptions>().ValidateDataAnnotations().ValidateOnStart()`.

- [ ] **EF entity types never cross the HTTP transport boundary**
  *Grep:* Controller action return types — verify they are DTOs/records, not EF entity classes.
  *Fail:* `return Ok(await _db.Users.FindAsync(id));` — returns an EF-tracked entity with circular navigation properties; may serialize unexpected data or cause lazy-load exceptions.
  *Fix:* Project to a DTO: `return Ok(await _db.Users.Where(u => u.Id == id).Select(u => new UserDto(u.Id, u.Name)).FirstOrDefaultAsync());`

---

## 7. LINQ Discipline

- [ ] **`Where()` before `Select()`, not after**
  *Grep:* `.Select(x => ...).Where(x => ...)` chains.
  *Fail:* `users.Select(u => new UserDto(u)).Where(d => d.IsActive)` — transforms all records before filtering.
  *Fix:* `users.Where(u => u.IsActive).Select(u => new UserDto(u))` — filters first, transforms only the matching subset.

- [ ] **EF queries use `AsNoTracking()` for read-only operations**
  *Grep:* `_db.` calls without `.AsNoTracking()` where the returned entity is never modified and saved.
  *Fail:* `var user = await _db.Users.FindAsync(id);` in a read-only endpoint — EF tracks all loaded entities in the change tracker.
  *Fix:* `var user = await _db.Users.AsNoTracking().FirstOrDefaultAsync(u => u.Id == id);` — no change tracking overhead.

- [ ] **`First()` used only when absence is a programmer invariant; `FirstOrDefault()` otherwise**
  *Grep:* `.First(` without a comment explaining why null is impossible.
  *Fail:* `var order = orders.First(o => o.Id == id)` — throws `InvalidOperationException` if not found; caller must handle this as an exception.
  *Fix:* `var order = orders.FirstOrDefault(o => o.Id == id)` — returns null; caller pattern-matches or handles gracefully. Use `First()` only when absence is a true programmer invariant.

---

## 8. Testing Discipline (§9)

- [ ] **Test method names follow `Method_WhenCondition_ShouldExpectedOutcome`**
  *Grep:* `[Fact]` and `[Theory]` methods without `When` and `Should` clauses in the name.
  *Fail:* `[Fact] public void TestValidate()` — no condition, no expectation.
  *Fix:* `[Fact] public void Validate_WhenPayloadIsEmpty_ShouldReturnPayloadEmptyError()`

- [ ] **`[Theory]` with `[InlineData]` / `[MemberData]` used for data-driven tests**
  *Inspect:* Tests with identical structure for multiple inputs.
  *Fail:* Three separate `[Fact]` methods testing the same function with different inputs.
  *Fix:*
  ```csharp
  [Theory]
  [InlineData(new byte[0],      ValidationError.PayloadEmpty)]
  [InlineData(new byte[2<<20],  ValidationError.PayloadTooLarge)]
  public void Validate_WhenInvalidPayload_ShouldReturnExpectedError(
      byte[] payload, ValidationError expected) { ... }
  ```

- [ ] **`FluentAssertions` used for readable assertion messages**
  *Grep:* `Assert.Equal(`, `Assert.True(`, `Assert.NotNull(` in test assertions.
  *Fail:* `Assert.Equal(expected, actual)` — on failure shows `Expected: foo, Actual: bar` with no context.
  *Fix:* `actual.Should().Be(expected)` or `result.Should().BeOfType<Success>()` — rich failure messages with property names and context.

- [ ] **Integration tests use `WebApplicationFactory<TProgram>` over manual wiring**
  *Inspect:* Integration test projects — verify they reference `Microsoft.AspNetCore.Mvc.Testing`.
  *Fail:* Integration tests that manually construct the DI container and controllers.
  *Fix:* `class MyTests : IClassFixture<WebApplicationFactory<Program>>` — tests against the real HTTP pipeline with configurable test doubles.

---

## 9. Build & Analyzer Gates (§8)

- [ ] **`<TreatWarningsAsErrors>true</TreatWarningsAsErrors>` in `Directory.Build.props`**
  *Check:* Solution root `Directory.Build.props` or each `.csproj`.
  *Fail:* Warnings treated as suggestions — they accumulate silently over time.
  *Fix:* Add `<TreatWarningsAsErrors>true</TreatWarningsAsErrors>` to `Directory.Build.props`. Suppress individual warnings with `<NoWarn>CSXXX</NoWarn>` only with a documented justification.

- [ ] **Roslyn analyzers are enabled at `latest-recommended` level**
  *Check:* `<AnalysisLevel>latest-recommended</AnalysisLevel>` in `.csproj` or `Directory.Build.props`.
  *Fail:* No `AnalysisLevel` set — many correctness and security analyzers are disabled.
  *Fix:* Set `<AnalysisLevel>latest-recommended</AnalysisLevel>`. Add `SonarAnalyzer.CSharp` or `Roslynator.Analyzers` for additional coverage.

- [ ] **`dotnet format` produces no diff in CI**
  *Command:* `dotnet format --verify-no-changes`
  *Fail:* Formatting inconsistencies present — style debates happen in code review instead of being automated away.
  *Fix:* Add `dotnet format --verify-no-changes` as a CI step. Run `dotnet format` locally before committing.

- [ ] **`dotnet-outdated` or Dependabot configured for dependency management**
  *Check:* Dependabot config (`.github/dependabot.yml`) or `dotnet-outdated` scheduled CI run.
  *Fail:* No automated dependency update mechanism — security patches require manual discovery.
  *Fix:* Add `.github/dependabot.yml` with `package-ecosystem: nuget` and a weekly schedule.

---

*Signed: Zajfan Engineering Standard v2.0.0*
