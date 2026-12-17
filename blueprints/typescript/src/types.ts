/**
 * Canonical TypeScript primitives demonstrating the Zajfan Engineering Standard.
 *
 * Patterns shown (§ references map to the Engineering Standard):
 *   §4.2   — Branded types: compile-time domain ID separation
 *   §4.1   — Discriminated unions with exhaustiveness via never
 *   §5     — Result<T, E> as a value type; domain functions never throw
 *   §6.4   — readonly everywhere; pure functional core types
 */

// ---------------------------------------------------------------------------
// §4.2 — Branded types: primitives crossing domain boundaries must be wrapped.
// Passing an AccountId where an OrderId is expected is a compile-time error.
// ---------------------------------------------------------------------------

declare const __brand: unique symbol;
type Brand<T, B> = T & { readonly [__brand]: B };

export type AccountId = Brand<string, "AccountId">;
export type OrderId   = Brand<string, "OrderId">;
export type Lamports  = Brand<number, "Lamports">;
export type IsoDate   = Brand<string, "IsoDate">;

/** Constructs a branded AccountId — the only valid creation path. */
export const makeAccountId = (raw: string): AccountId => raw as AccountId;
export const makeOrderId   = (raw: string): OrderId   => raw as OrderId;
export const makeLamports  = (n: number):   Lamports  => n   as Lamports;

// ---------------------------------------------------------------------------
// §5 — Result<T, E>: domain errors are values, never thrown exceptions.
// Use Result everywhere a function can fail in an expected, recoverable way.
// ---------------------------------------------------------------------------

export type Ok<T>  = { readonly ok: true;  readonly value: T };
export type Err<E> = { readonly ok: false; readonly error: E };
export type Result<T, E> = Ok<T> | Err<E>;

export const Ok  = <T>(value: T):  Ok<T>  => ({ ok: true,  value });
export const Err = <E>(error: E):  Err<E> => ({ ok: false, error });

/** Type guard — narrows Result<T, E> to Ok<T>. */
export const isOk  = <T, E>(r: Result<T, E>): r is Ok<T>  => r.ok;
export const isErr = <T, E>(r: Result<T, E>): r is Err<E> => !r.ok;

/** Monadic map — transforms the success value, passes errors through. */
export const mapResult = <T, U, E>(
  result: Result<T, E>,
  fn: (value: T) => U,
): Result<U, E> => (isOk(result) ? Ok(fn(result.value)) : result);

/** Monadic chain — composes two fallible steps without nested if-checks. */
export const andThen = <T, U, E>(
  result: Result<T, E>,
  fn: (value: T) => Result<U, E>,
): Result<U, E> => (isOk(result) ? fn(result.value) : result);

// ---------------------------------------------------------------------------
// §4.1 — Discriminated unions: closed sum types with exhaustiveness.
// Never use class hierarchies for a fixed, known set of variants.
// ---------------------------------------------------------------------------

export type IngestState =
  | { readonly kind: "idle" }
  | { readonly kind: "running"; readonly recordsSoFar: number }
  | { readonly kind: "done";    readonly receipt: IngestReceipt }
  | { readonly kind: "failed";  readonly reason: ValidationError };

export type ValidationError =
  | "PAYLOAD_EMPTY"
  | "PAYLOAD_TOO_LARGE"
  | "INVALID_MAGIC_HEADER"
  | "CHECKSUM_MISMATCH";

export interface IngestReceipt {
  readonly accountId:       AccountId;
  readonly bytesProcessed:  number;
  readonly recordCount:     number;
}

// ---------------------------------------------------------------------------
// §4   — Exhaustiveness helper: the never type as a compile-time completeness gate.
// Add this as the default case in every switch over a discriminated union.
// ---------------------------------------------------------------------------

/** Throws at runtime if reached; narrows the type to `never` at compile time. */
export const assertNever = (value: never, label?: string): never => {
  throw new Error(`Unhandled variant${label ? ` in ${label}` : ""}: ${JSON.stringify(value)}`);
};
