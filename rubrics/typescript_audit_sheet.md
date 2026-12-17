# TypeScript Hand-Audit & Refactoring Sheet
**Version:** 2.0.0
**Reference:** Zajfan Engineering Standard §6.4 (Application Discipline), §4 (Type Modeling), §5 (Error Architecture)
**Target Systems:** Web apps, API microservices, desktop frontends (Tauri/Electron), CLI tools (Node), and shared libraries (pnpm monorepos)

Each check item lists what to grep for or observe, the failure signal, and the corrective action.
Pass = no instances violate the rule. Fail = at least one instance must be fixed before merge.

---

## 1. `tsconfig` Strictness Gate

- [ ] **`"strict": true` is enabled and not partially overridden**
  *Check:* `tsconfig.json` — verify `strict: true` and that none of the following are explicitly set to `false`: `strictNullChecks`, `strictFunctionTypes`, `strictBindCallApply`, `strictPropertyInitialization`, `noImplicitThis`, `useUnknownInCatchVariables`.
  *Fail:* `"strict": true, "strictNullChecks": false` — partially re-enables the most dangerous unsound behavior.
  *Fix:* Remove individual overrides. If migrating a legacy codebase, use `// @ts-expect-error` with a tracking comment rather than relaxing the global config.

- [ ] **`noUncheckedIndexedAccess` is enabled**
  *Check:* `tsconfig.json` contains `"noUncheckedIndexedAccess": true`.
  *Fail:* `const first = arr[0];` infers `T`, not `T | undefined` — silent crash when the array is empty.
  *Fix:* Enable the flag. Use `arr.at(0)` or add an explicit bounds check.

- [ ] **`exactOptionalPropertyTypes` is enabled**
  *Check:* `tsconfig.json` contains `"exactOptionalPropertyTypes": true`.
  *Fail:* `{ timeout?: number }` — allows assigning `{ timeout: undefined }` even when `undefined` is semantically different from "not present."
  *Fix:* Enable the flag. Use `Partial<T>` explicitly when `undefined` is intentional.

- [ ] **`noImplicitReturns` and `noFallthroughCasesInSwitch` are enabled**
  *Check:* `tsconfig.json` contains both flags set to `true`.
  *Fail:* A function with two branches returns a value in one and implicitly returns `undefined` in the other.
  *Fix:* Add explicit return statements to all branches. Use `never` for the unreachable branch.

---

## 2. Type System Precision (§4)

- [ ] **Domain ID types are branded with `unique symbol`**
  *Grep:* Function parameters named `*Id`, `*Key`, `*Token`, `*Handle` typed as bare `string` or `number`.
  *Fail:* `function transferFunds(fromId: string, toId: string, amount: number)` — wrong ID order is a runtime bug, not a compile error.
  *Fix:*
  ```typescript
  declare const __brand: unique symbol;
  type Brand<T, B> = T & { readonly [__brand]: B };
  type AccountId = Brand<string, "AccountId">;
  type Lamports  = Brand<number, "Lamports">;
  function transferFunds(from: AccountId, to: AccountId, amount: Lamports): void
  ```

- [ ] **Sum types use discriminated unions, not class hierarchies for closed sets**
  *Grep:* `instanceof` in switch statements; abstract classes with a fixed known set of subclasses.
  *Fail:* `abstract class Shape {}; class Circle extends Shape {}; class Rect extends Shape {}` — open hierarchy, no exhaustiveness.
  *Fix:*
  ```typescript
  type Shape =
    | { kind: "circle";    radius: number }
    | { kind: "rectangle"; width: number; height: number };
  ```

- [ ] **Discriminated union switches have a `never` exhaustiveness check**
  *Grep:* `switch (shape.kind)` without a `default: { const _: never = shape; }` arm.
  *Fail:* Adding a new `Shape` variant compiles silently, missing the new case.
  *Fix:*
  ```typescript
  function area(s: Shape): number {
    switch (s.kind) {
      case "circle":    return Math.PI * s.radius ** 2;
      case "rectangle": return s.width * s.height;
      default: {
        const _exhaustive: never = s;
        throw new Error(`Unhandled shape: ${JSON.stringify(_exhaustive)}`);
      }
    }
  }
  ```

- [ ] **`const` assertions used to narrow literal types**
  *Grep:* Constants passed to discriminated union constructors without `as const`.
  *Fail:* `const kind = "circle";` infers `string`, not `"circle"` — cannot use as a discriminant.
  *Fix:* `const kind = "circle" as const;` or define literals directly in the object: `{ kind: "circle" as const, radius: 5 }`.

- [ ] **`satisfies` operator used to validate literals against their type without widening**
  *Grep:* Object literals assigned to a type with `as` cast where `satisfies` would be more precise.
  *Fail:* `const config = { timeout: 5000, retries: 3 } as Config;` — `as` suppresses type errors.
  *Fix:* `const config = { timeout: 5000, retries: 3 } satisfies Config;` — validates the literal, preserves narrowed types.

- [ ] **`readonly` applied to function parameters and properties that must not mutate**
  *Grep:* Array parameters and object parameters in pure functions without `readonly` modifier.
  *Fail:* `function sort(items: number[]): number[]` — caller's array can be mutated inside the function.
  *Fix:* `function sort(items: readonly number[]): number[]` — signals immutability, allows passing `ReadonlyArray`.

---

## 3. Advanced Type Patterns

- [ ] **Mapped types used for type derivations, not manual duplication**
  *Grep:* Pairs of types where one is the other with all fields optional/required/readonly — added manually.
  *Fail:* A `PartialUser` type hand-written by copying `User` with every field made optional.
  *Fix:* `type PartialUser = Partial<User>;` — derived automatically; stays in sync when `User` changes.

- [ ] **Conditional types used for computed generic returns, not overloads with `any`**
  *Grep:* Overloaded functions that return different types based on input type, with `any` as the implementation signature.
  *Fail:*
  ```typescript
  function parse(input: string): ParsedA;
  function parse(input: Buffer): ParsedB;
  function parse(input: any): any { ... } // ← any in impl
  ```
  *Fix:*
  ```typescript
  type ParseResult<T extends string | Buffer> =
    T extends string ? ParsedA : ParsedB;
  function parse<T extends string | Buffer>(input: T): ParseResult<T>
  ```

- [ ] **Template literal types model string domain values, not raw `string`**
  *Grep:* String parameters describing typed domain formats (event names, route paths, CSS property names).
  *Fail:* `function emit(event: string)` — accepts any string, typos are runtime errors.
  *Fix:* `type AppEvent = "user:login" | "user:logout" | "session:expired"; function emit(event: AppEvent)`
  Or for dynamic patterns: `` type EventName = `${string}:${string}`; ``

- [ ] **`infer` used in conditional types to extract sub-types, not cast with `as`**
  *Grep:* `as` casts used to extract element types from arrays or return types from functions.
  *Fail:* `type ItemType = SomeArray extends Array<infer T> ? T : never` written correctly, but equivalent elsewhere uses `any` cast.
  *Fix:* Use `ReturnType<typeof fn>`, `Awaited<Promise<T>>`, `Parameters<typeof fn>[0]` — built-in conditional type utilities before writing custom `infer`.

---

## 4. Error Architecture (§5)

- [ ] **Domain functions return a `Result<T, E>` type, they never `throw`**
  *Grep:* `throw new Error(` and `throw new DomainError(` inside functions that are not I/O adapters or unexpected invariant violations.
  *Fail:* `function calculateDiscount(price: number, rate: number): number { if (rate > 1) throw new Error("rate > 1"); }` — forces callers to use try/catch for expected business rules.
  *Fix:*
  ```typescript
  type DiscountResult =
    | { ok: true;  value: number }
    | { ok: false; error: "rate_out_of_range" };
  function calculateDiscount(price: number, rate: number): DiscountResult
  ```
  Or use `neverthrow`'s `Result<T, E>` for a more ergonomic API.

- [ ] **`catch` blocks use `unknown`, not `any`**
  *Grep:* `catch (e)` where `e` is used without type narrowing, or `catch (e: any)`.
  *Fail:* `catch (e) { console.error(e.message); }` — `e` is `unknown`; accessing `.message` without narrowing is a type error in strict mode.
  *Fix:*
  ```typescript
  catch (e) {
    const msg = e instanceof Error ? e.message : String(e);
    logger.error(msg);
  }
  ```

- [ ] **Errors carry a `cause` field for chained context (ES2022)**
  *Grep:* `throw new Error(` where the error is re-thrown or wraps another error.
  *Fail:* `throw new Error(\`Failed to load config: ${originalError.message}\`);` — loses the original stack trace.
  *Fix:* `throw new Error("Failed to load config", { cause: originalError });` — preserves the full chain.

- [ ] **Async rejection is always caught and typed**
  *Grep:* `Promise<void>` returned from functions where rejection is possible but not surfaced.
  *Fail:* `async function loadData() { const data = await fetch(url); ... }` — rejects silently if `fetch` throws.
  *Fix:* Either return `Promise<Result<T, E>>` or wrap in a typed `tryCatch` adapter. All rejections must be surfaced to callers.

---

## 5. Async / Promise Discipline (§6.4)

- [ ] **No `.then().catch()` chains — use `async/await` throughout**
  *Grep:* `.then(` and `.catch(` in non-library, non-interop code.
  *Fail:* `fetchUser(id).then(user => processUser(user)).catch(err => handleError(err))` — harder to read, harder to add async steps.
  *Fix:*
  ```typescript
  const user = await fetchUser(id);
  processUser(user);
  ```

- [ ] **`Promise.all` vs `Promise.allSettled` choice is deliberate**
  *Grep:* `Promise.all(` — verify the fail-fast behavior is intentional.
  *Fail:* `await Promise.all(tasks)` where some tasks can fail independently and others should still complete.
  *Fix:* Use `Promise.allSettled(tasks)` when partial failure is acceptable; `Promise.all` only when all-or-nothing is required.

- [ ] **Long-running async operations support cancellation via `AbortSignal`**
  *Grep:* `fetch(`, long polling loops, `setTimeout` chains that run indefinitely.
  *Fail:* `async function pollForUpdates()` with no cancellation path — leaks after component unmount or test teardown.
  *Fix:* Accept `signal?: AbortSignal` parameter. Check `signal.throwIfAborted()` at loop iteration start.

- [ ] **No `async` function without `await` inside**
  *Grep:* `async function` / `async () =>` bodies with no `await` expression.
  *Fail:* `async function getName(): Promise<string> { return this.m_name; }` — allocates a Promise for no reason.
  *Fix:* Remove `async`. Return the value directly.

- [ ] **Fire-and-forget patterns are explicitly marked and errors are captured**
  *Grep:* `void someAsyncFn()` or unawaited async calls without `.catch()`.
  *Fail:* `notifyServer(event);` — if `notifyServer` rejects, the rejection is unhandled and may crash Node.
  *Fix:* `void notifyServer(event).catch(err => logger.warn("notify failed", { cause: err }));` — explicit discard with error capture.

---

## 6. Runtime Boundary Validation (§6.4)

- [ ] **All network responses, file reads, and IPC payloads are validated with a schema**
  *Grep:* `JSON.parse(`, `response.json()`, `fs.readFileSync` without immediate schema validation.
  *Fail:* `const config = JSON.parse(text) as Config;` — `as Config` is a cast, not validation; malformed data reaches domain logic.
  *Fix:*
  ```typescript
  const result = ConfigSchema.safeParse(JSON.parse(text));
  if (!result.success) return Err(result.error);
  const config = result.data; // typed and validated
  ```

- [ ] **`.safeParse()` used at boundaries, never `.parse()` (which throws)**
  *Grep:* `Schema.parse(` in production paths.
  *Fail:* `UserSchema.parse(rawPayload)` — throws a `ZodError` on invalid input; forces try/catch at the call site.
  *Fix:* `UserSchema.safeParse(rawPayload)` — returns `{ success, data, error }` without throwing.

- [ ] **Schema types are derived from the schema, not duplicated manually**
  *Grep:* Pairs of a Zod/Valibot schema and a manually-written TypeScript `interface`/`type` with the same fields.
  *Fail:* `interface User { id: string; name: string; }` and `const UserSchema = z.object({ id: z.string(), name: z.string() })` maintained separately.
  *Fix:* `type User = z.infer<typeof UserSchema>;` — single source of truth; schema drives the type.

- [ ] **`deny_unknown_fields` equivalent is set on inbound schemas**
  *Grep:* Zod schema definitions for inbound (HTTP request body, file format) types — verify `.strict()` is applied.
  *Fail:* `z.object({ id: z.string() })` without `.strict()` — extra fields pass through silently.
  *Fix:* `z.object({ id: z.string() }).strict()` — extra fields cause a validation error.

---

## 7. Functional Core, Imperative Shell (§6.4)

- [ ] **Domain calculation functions have no I/O side effects**
  *Grep:* `fetch`, `fs.`, `db.`, `console.log` inside functions that perform calculations or state transforms.
  *Fail:* `async function calculateTax(cart: Cart): Promise<number> { const rate = await fetchTaxRate(); ... }` — impure, untestable in isolation.
  *Fix:* `function calculateTax(cart: Cart, taxRate: TaxRate): number` — inject dependencies, keep pure.

- [ ] **Shared state mutations happen in the outer shell, not inside pure calculators**
  *Inspect:* Functions that both calculate a value and mutate an external store.
  *Fail:* `function applyDiscount(order: Order): void { order.total *= 0.9; db.save(order); }` — side effects mixed with calculation.
  *Fix:* `function applyDiscount(order: Order, rate: number): Order { return { ...order, total: order.total * rate }; }` — pure; caller owns the save.

- [ ] **Data transformations use immutable patterns, not `Object.assign` mutation**
  *Grep:* `Object.assign(target,` where `target` is not a newly constructed local object.
  *Fail:* `Object.assign(existingUser, updates)` — mutates the input; callers may hold a stale reference.
  *Fix:* `const updatedUser = { ...existingUser, ...updates };` — returns a new object, original untouched.

---

## 8. Module System & Import Hygiene

- [ ] **`import type` used for type-only imports**
  *Grep:* `import {` where the imported name is used only as a type annotation.
  *Fail:* `import { User } from "./user";` when `User` is only referenced in type positions.
  *Fix:* `import type { User } from "./user";` — erased at compile time, no runtime module load.

- [ ] **Barrel files (`index.ts`) do not create circular dependencies**
  *Command:* `npx madge --circular --extensions ts src/`
  *Fail:* Any circular dependency detected.
  *Fix:* Identify the cycle with madge, break it by moving the shared type to a leaf module that neither side depends on.

- [ ] **No `require()` or CommonJS `module.exports` in an ESM codebase**
  *Grep:* `require(` and `module.exports` in `.ts` files.
  *Fail:* `const path = require("path");` in a TypeScript file compiled to ESM.
  *Fix:* `import path from "path";` — use ESM everywhere. Configure `"module": "ESNext"` in tsconfig.

- [ ] **Path aliases are consistent between tsconfig and the bundler/runtime**
  *Check:* `tsconfig.json` `paths` entries match Vite/esbuild/vitest alias configuration.
  *Fail:* `import { theme } from "@/tokens"` works in tsc but fails at runtime because Vite aliases are not configured.
  *Fix:* Define aliases once in a shared config (`vite.config.ts`) and reference it from `vitest.config.ts`. Sync `tsconfig.json` `paths` manually or via a `vite-tsconfig-paths` plugin.

---

## 9. Naming & Semantic Hygiene (§2)

- [ ] **No files named `*Manager.ts`, `*Helper.ts`, `*Utils.ts`, or `*Common.ts`**
  *Grep:* `Manager.ts`, `Helper.ts`, `Utils.ts`, `Common.ts` in `src/`.
  *Fail:* `authHelper.ts` — unclear responsibility; becomes a junk drawer.
  *Fix:* Rename to the concrete mechanism: `token-validator.ts`, `session-store.ts`, `credential-hasher.ts`.

- [ ] **Functions start with active verbs matching their side-effect contract (§2.2)**
  *Inspect:* Exported function names.
  *Fail:* `function userData(id: string)` — is this a getter? A fetch? A factory?
  *Fix:* Rename based on effect: `fetchUserById` (network), `getUserFromCache` (memory), `computeUserScore` (pure math).

- [ ] **React component files use `PascalCase`; hooks use `use` prefix; utilities use `camelCase`**
  *Grep:* Component files not matching `[A-Z][a-zA-Z]+\.tsx`; hook functions not starting with `use`.
  *Fail:* `userCard.tsx` for a React component; `function handleAuth()` for a React hook.
  *Fix:* `UserCard.tsx`; `function useAuth()`.

---

## 10. Testing Discipline (§9)

- [ ] **Test names follow `describe` / `it` with condition and expectation**
  *Grep:* `it("` and `test("` without "when" and "should" clauses.
  *Fail:* `it("user test")` — no condition, no expectation, test intent requires reading the body.
  *Fix:* `it("when balance is insufficient should return InsufficientFunds error")`

- [ ] **Tests do not couple to implementation details**
  *Inspect:* Test files — verify tests only call public API; no access to private module internals.
  *Fail:* `import { _internalCache } from "../session-store";` in a test file.
  *Fix:* Test behavior through the public API only. If internal state must be verified, expose a testing hook as `export const __testing = { ... }` with explicit documentation.

- [ ] **Network calls are mocked with MSW, not via interceptor monkey-patching**
  *Grep:* `jest.mock("axios"`, `jest.spyOn(global, "fetch"`, `fetchMock.` in test files.
  *Fail:* `jest.mock("axios")` — brittle, couples tests to the HTTP client library.
  *Fix:* Use MSW (Mock Service Worker) with `setupServer` — intercepts at the network level, library-agnostic, works in browser and Node.

- [ ] **No `setTimeout` or `setInterval` in tests for async sequencing**
  *Grep:* `setTimeout(` and `setInterval(` inside test files.
  *Fail:* `await new Promise(resolve => setTimeout(resolve, 100));` — flaky on slow CI machines.
  *Fix:* Use vitest's `vi.useFakeTimers()` and `vi.advanceTimersByTime(100)` for deterministic async control.

- [ ] **Coverage gates are enforced in CI for domain logic, not for adapter/glue code**
  *Check:* `vitest.config.ts` — verify `coverage.thresholds` are set and that adapter/infrastructure files are excluded from the threshold.
  *Fail:* No coverage gate; coverage silently drops as the codebase grows.
  *Fix:* Set `coverage.thresholds: { lines: 80, functions: 85 }` on the `src/domain/` path; exclude `src/adapters/` and `src/main.ts`.

---

## 11. Tooling Gates (§8)

- [ ] **biome (or eslint) lint passes with zero warnings as errors**
  *Command:* `npx biome check --reporter github src/` or `npx eslint src/ --max-warnings=0`
  *Fail:* Linter warnings are present; CI does not fail on warnings.
  *Fix:* Configure `--max-warnings=0` or `biome check --error-on-warnings` in CI.

- [ ] **`tsc --noEmit` passes with zero type errors**
  *Command:* `npx tsc --noEmit`
  *Fail:* Type errors present but not surfaced because the build toolchain (Vite, esbuild) transpiles without type checking.
  *Fix:* Run `tsc --noEmit` as a separate CI step. Never rely on the bundler for type safety.

- [ ] **`pnpm install --frozen-lockfile` is used in CI**
  *Check:* CI configuration — verify `pnpm install --frozen-lockfile` (or `--ci` for npm).
  *Fail:* `pnpm install` without `--frozen-lockfile` — CI may silently update transitive dependencies.
  *Fix:* Use `--frozen-lockfile`. Commit `pnpm-lock.yaml` to the repository.

---

## 12. Supply Chain & Security (§10)

- [ ] **`pnpm audit` passes with zero high/critical CVEs**
  *Command:* `pnpm audit --audit-level=high`
  *Fail:* Any high or critical advisory unresolved.
  *Fix:* Upgrade the dependency or add a documented `pnpm audit --ignore` entry with a review date.

- [ ] **`postinstall` scripts are audited and allowlisted**
  *Check:* `package.json` of all dependencies for `postinstall`, `install`, `prepare` scripts.
  *Fail:* A transitive dependency runs a `postinstall` script that makes network requests during CI.
  *Fix:* Use `pnpm config set ignore-scripts true` and explicitly allowlist trusted packages in `.npmrc`.

- [ ] **Secrets are never hardcoded or committed**
  *Grep:* `api_key`, `API_KEY`, `secret`, `password`, `token` in source files (not `.env.example`).
  *Fail:* `const API_KEY = "sk-live-..."` in source code.
  *Fix:* Load from `process.env` validated at startup with a Zod schema. Use `.env.local` (gitignored) for local development.

- [ ] **`Content-Security-Policy` headers are set for browser-deployed apps**
  *Inspect:* Server middleware or Vite/Next.js config — look for CSP header configuration.
  *Fail:* No CSP header; XSS attacks can inject and execute arbitrary scripts.
  *Fix:* Define a strict CSP: `Content-Security-Policy: default-src 'self'; script-src 'self'; style-src 'self' 'unsafe-inline'`. Tighten over time.

---

*Signed: Zajfan Engineering Standard v2.0.0*
