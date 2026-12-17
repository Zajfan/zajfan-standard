/**
 * §9 — Unit tests: in-module, black-box over public API, named with
 * `describe("fn") > it("when X should Y")` convention.
 * No implementation details accessed; no setTimeout or real network calls.
 */

import { describe, expect, it } from "vitest";
import {
  advanceIngestState,
  describeValidationError,
  parseIngestRequest,
  processIngestRequest,
  validatePayload,
} from "./ingest-service.js";
import { isErr, isOk, makeAccountId } from "./types.js";

// ---------------------------------------------------------------------------
// parseIngestRequest
// ---------------------------------------------------------------------------

describe("parseIngestRequest", () => {
  it("when input is valid base64 request should return Ok", () => {
    const raw = { accountId: "acc_1", payload: btoa("hello"), version: 1 };
    const result = parseIngestRequest(raw);
    expect(isOk(result)).toBe(true);
  });

  it("when accountId is missing should return Err with message", () => {
    const raw = { payload: btoa("hello"), version: 1 };
    const result = parseIngestRequest(raw);
    expect(isErr(result)).toBe(true);
  });

  it("when unknown field is present should return Err (deny_unknown_fields)", () => {
    const raw = { accountId: "a", payload: btoa("x"), version: 1, extra: true };
    const result = parseIngestRequest(raw);
    expect(isErr(result)).toBe(true);
  });
});

// ---------------------------------------------------------------------------
// validatePayload
// ---------------------------------------------------------------------------

const MAGIC = 0x5a;
const accountId = makeAccountId("acc_test");

describe("validatePayload", () => {
  it("when payload is empty should return PAYLOAD_EMPTY error", () => {
    const result = validatePayload(accountId, new Uint8Array(0));
    expect(isErr(result) && result.error).toBe("PAYLOAD_EMPTY");
  });

  it("when payload exceeds 1 MiB should return PAYLOAD_TOO_LARGE error", () => {
    const result = validatePayload(accountId, new Uint8Array(1_048_577));
    expect(isErr(result) && result.error).toBe("PAYLOAD_TOO_LARGE");
  });

  it("when magic byte is wrong should return INVALID_MAGIC_HEADER error", () => {
    const bytes = new Uint8Array([0xff, 0x00, 0x00]);
    const result = validatePayload(accountId, bytes);
    expect(isErr(result) && result.error).toBe("INVALID_MAGIC_HEADER");
  });

  it("when payload is valid should return receipt with correct record count", () => {
    const bytes = new Uint8Array(32).fill(0);
    bytes[0] = MAGIC;
    const result = validatePayload(accountId, bytes);
    expect(isOk(result)).toBe(true);
    if (isOk(result)) {
      expect(result.value.recordCount).toBe(2); // 32 / 16 = 2
      expect(result.value.bytesProcessed).toBe(32);
      expect(result.value.accountId).toBe(accountId);
    }
  });
});

// ---------------------------------------------------------------------------
// advanceIngestState — exhaustive state machine transitions
// ---------------------------------------------------------------------------

describe("advanceIngestState", () => {
  it("when state is idle should transition to running with first batch", () => {
    const next = advanceIngestState({ kind: "idle" }, 5);
    expect(next).toEqual({ kind: "running", recordsSoFar: 5 });
  });

  it("when state is running and sentinel 0 received should transition to done", () => {
    const next = advanceIngestState({ kind: "running", recordsSoFar: 10 }, 0);
    expect(next.kind).toBe("done");
  });

  it("when state is done should not change on further advance", () => {
    const done: ReturnType<typeof advanceIngestState> = {
      kind: "done",
      receipt: { accountId, bytesProcessed: 160, recordCount: 10 },
    };
    const next = advanceIngestState(done, 5);
    expect(next).toStrictEqual(done);
  });

  it("when state is failed should not change on further advance", () => {
    const failed: ReturnType<typeof advanceIngestState> = {
      kind: "failed",
      reason: "CHECKSUM_MISMATCH",
    };
    const next = advanceIngestState(failed, 5);
    expect(next).toStrictEqual(failed);
  });
});

// ---------------------------------------------------------------------------
// describeValidationError — full coverage of all error variants
// ---------------------------------------------------------------------------

describe("describeValidationError", () => {
  it("when error is PAYLOAD_EMPTY should return a non-empty description", () => {
    expect(describeValidationError("PAYLOAD_EMPTY").length).toBeGreaterThan(0);
  });

  it("when all variants are described should return distinct strings", () => {
    const errors = [
      "PAYLOAD_EMPTY",
      "PAYLOAD_TOO_LARGE",
      "INVALID_MAGIC_HEADER",
      "CHECKSUM_MISMATCH",
    ] as const;
    const descriptions = errors.map(describeValidationError);
    const unique = new Set(descriptions);
    expect(unique.size).toBe(errors.length);
  });
});
