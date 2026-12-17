/**
 * Canonical TypeScript service demonstrating the Zajfan Engineering Standard.
 *
 * Patterns shown:
 *   §3.1   — Guard clauses; flat happy path; no nested if-else
 *   §5     — Result<T,E> values; never throw in domain logic
 *   §4.1   — Discriminated union exhaustiveness with assertNever
 *   §6.4   — Functional core: pure functions, no I/O inside calculations
 *   §6.4   — Runtime boundary: schema validation at the perimeter (Zod)
 *   §2.2   — Verb-noun function names matching side-effect contracts
 */

import { z } from "zod";
import type { AccountId, IngestReceipt, IngestState, ValidationError } from "./types.js";
import { andThen, assertNever, Err, Ok } from "./types.js";
import type { Result } from "./types.js";

// ---------------------------------------------------------------------------
// §6.4 — Constants: typed, named, never magic literals in logic
// ---------------------------------------------------------------------------

const MAX_PAYLOAD_BYTES = 1_048_576; // 1 MiB
const MAGIC_BYTE = 0x5a;             // 'Z' — Zajfan marker

// ---------------------------------------------------------------------------
// §6.4 §13 — Serialization boundary: wire schema is separate from domain types.
// Schema drives the type; never duplicate manually.
// Always use .safeParse() at boundaries — .parse() throws.
// ---------------------------------------------------------------------------

const IngestRequestSchema = z
  .object({
    accountId: z.string().min(1),
    payload:   z.string().base64(),   // base64-encoded bytes
    version:   z.number().int().min(1),
  })
  .strict(); // §13 deny_unknown_fields equivalent

export type IngestRequest = z.infer<typeof IngestRequestSchema>;

/** Validates an untrusted inbound payload at the network/file boundary. */
export const parseIngestRequest = (raw: unknown): Result<IngestRequest, string> => {
  const result = IngestRequestSchema.safeParse(raw);
  return result.success
    ? Ok(result.data)
    : Err(`Invalid ingest request: ${result.error.message}`);
};

// ---------------------------------------------------------------------------
// §5 §3.1 — Pure domain validator: no I/O, no throws, guard clauses only.
// Returns a typed Result — callers never need try/catch.
// ---------------------------------------------------------------------------

/** Validates a decoded byte payload and returns an IngestReceipt on success. */
export const validatePayload = (
  accountId: AccountId,
  bytes: Uint8Array,
): Result<IngestReceipt, ValidationError> => {
  // Guard 1: empty check
  if (bytes.length === 0) {
    return Err("PAYLOAD_EMPTY" satisfies ValidationError);
  }

  // Guard 2: size ceiling — defense against payload exhaustion attacks
  if (bytes.length > MAX_PAYLOAD_BYTES) {
    return Err("PAYLOAD_TOO_LARGE" satisfies ValidationError);
  }

  // Guard 3: magic header verification
  if (bytes[0] !== MAGIC_BYTE) {
    return Err("INVALID_MAGIC_HEADER" satisfies ValidationError);
  }

  // Happy path: flat, at base indentation
  return Ok({
    accountId,
    bytesProcessed: bytes.length,
    recordCount:    Math.floor(bytes.length / 16),
  } satisfies IngestReceipt);
};

// ---------------------------------------------------------------------------
// §5 — Composing fallible steps with andThen (monadic chaining).
// No nested if-checks; each step passes errors through automatically.
// ---------------------------------------------------------------------------

/** Decodes a base64 string to a Uint8Array. Pure, no I/O. */
const decodeBase64 = (encoded: string): Result<Uint8Array, ValidationError> => {
  try {
    const binary = atob(encoded);
    const bytes  = new Uint8Array(binary.length);
    for (let i = 0; i < binary.length; i++) {
      bytes[i] = binary.charCodeAt(i);
    }
    return Ok(bytes);
  } catch {
    return Err("INVALID_MAGIC_HEADER");
  }
};

/** End-to-end pipeline: parse → decode → validate. Monadic chain, no nesting. */
export const processIngestRequest = (
  raw: unknown,
): Result<IngestReceipt, ValidationError | string> =>
  andThen(
    parseIngestRequest(raw),
    req => andThen(
      decodeBase64(req.payload),
      bytes => validatePayload(req.accountId as AccountId, bytes),
    ),
  );

// ---------------------------------------------------------------------------
// §4.1 — State machine: exhaustive dispatch over IngestState.
// Adding a new variant without a case here is a TypeScript compile error.
// ---------------------------------------------------------------------------

/** Advances the ingest state machine by one batch of records. */
export const advanceIngestState = (
  state: IngestState,
  newRecords: number,
): IngestState => {
  switch (state.kind) {
    case "idle":
      return { kind: "running", recordsSoFar: newRecords };

    case "running":
      if (newRecords === 0) {
        // Sentinel value → finalize
        return {
          kind: "done",
          receipt: {
            accountId:      "" as AccountId,
            bytesProcessed: state.recordsSoFar * 16,
            recordCount:    state.recordsSoFar,
          },
        };
      }
      return { kind: "running", recordsSoFar: state.recordsSoFar + newRecords };

    case "done":
    case "failed":
      // Terminal states: no further transitions
      return state;

    default:
      // §4.1 — exhaustiveness gate: compile error if a variant is unhandled
      return assertNever(state, "advanceIngestState");
  }
};

// ---------------------------------------------------------------------------
// §6.4 — Describe: pure, no I/O, maps error codes to human-readable strings.
// Keep at the outer shell boundary; never mix with domain logic.
// ---------------------------------------------------------------------------

export const describeValidationError = (error: ValidationError): string => {
  switch (error) {
    case "PAYLOAD_EMPTY":        return "payload is empty — nothing to process";
    case "PAYLOAD_TOO_LARGE":    return "payload exceeds the 1 MiB size ceiling";
    case "INVALID_MAGIC_HEADER": return "magic header byte mismatch";
    case "CHECKSUM_MISMATCH":    return "checksum verification failed";
    default:
      return assertNever(error, "describeValidationError");
  }
};
