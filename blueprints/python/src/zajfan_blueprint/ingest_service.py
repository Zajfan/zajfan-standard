"""
Canonical Python service demonstrating the Zajfan Engineering Standard.

Patterns shown:
  §3.1  — Guard clauses; flat happy path; maximum 2 indentation levels
  §5    — Result[T, E] values; domain functions never raise for expected failures
  §4.1  — StrEnum exhaustiveness via match statement
  §6.4  — Functional core: pure functions, no I/O inside calculations
  §6.4  — Async discipline: asyncio.TaskGroup, no blocking I/O in async fns
  §7    — Pydantic for I/O boundary validation (wire type ≠ domain type)
  §8    — secrets module for token generation; no shell=True in subprocess
  §8    — itertools / generators for lazy, zero-allocation pipelines
"""

from __future__ import annotations

import asyncio
import functools
import secrets
from collections.abc import AsyncIterator, Iterator

from pydantic import BaseModel, field_validator, model_validator

from zajfan_blueprint.types import (
    AccountId,
    Err,
    IngestConfig,
    IngestReceipt,
    IngestRepository,
    Ok,
    PayloadBytes,
    Result,
    SessionId,
    ValidationError,
)

# ---------------------------------------------------------------------------
# §7 §13 — Wire type: separated from domain type IngestReceipt.
# Pydantic validates shape, types, and constraints at the I/O boundary.
# Internal domain types (IngestReceipt, IngestConfig) are never Pydantic models.
# ---------------------------------------------------------------------------

class IngestRequestWire(BaseModel, frozen=True):
    """Inbound wire type for ingest requests. Validated at the HTTP/file boundary."""

    account_id: str
    payload_b64: str  # base64-encoded bytes
    version: int

    model_config = {"extra": "forbid"}  # §7 deny_unknown_fields equivalent

    @field_validator("account_id")
    @classmethod
    def account_id_must_be_nonempty(cls, v: str) -> str:
        if not v.strip():
            raise ValueError("account_id must not be blank")
        return v

    @field_validator("version")
    @classmethod
    def version_must_be_positive(cls, v: int) -> int:
        if v < 1:
            raise ValueError("version must be >= 1")
        return v


# ---------------------------------------------------------------------------
# §5 §3.1 — Pure domain validator: guard clauses, no I/O, no raises.
# Returns Result[IngestReceipt, ValidationError] — never raises for domain failures.
# ---------------------------------------------------------------------------

_MAGIC_BYTE = 0x5A
_MAX_BYTES_DEFAULT = 1_048_576


def validate_payload(
    account_id: AccountId,
    payload: bytes,
    session_id: SessionId,
    config: IngestConfig | None = None,
) -> Result[IngestReceipt, ValidationError]:
    """
    Validates a byte payload. Pure: no I/O, no side effects, deterministic.

    Returns Ok(IngestReceipt) on success or Err(ValidationError) on failure.
    Never raises for expected domain failures.
    """
    cfg = config or IngestConfig()

    # Guard 1: empty check
    if not payload:
        return Err(ValidationError.PAYLOAD_EMPTY)

    # Guard 2: size ceiling — defense against payload exhaustion
    if len(payload) > cfg.max_bytes:
        return Err(ValidationError.PAYLOAD_TOO_LARGE)

    # Guard 3: magic header verification
    if payload[0] != cfg.magic_byte:
        return Err(ValidationError.INVALID_MAGIC_HEADER)

    # Happy path: flat, at base indentation
    return Ok(IngestReceipt(
        account_id=account_id,
        bytes_processed=PayloadBytes(len(payload)),
        record_count=len(payload) // 16,
        session_id=session_id,
    ))


# ---------------------------------------------------------------------------
# §4.1 — Exhaustive match: Python 3.10+ structural pattern matching.
# Adding a new ValidationError variant without a case here is caught by pyright.
# ---------------------------------------------------------------------------

def describe_error(error: ValidationError) -> str:
    """Maps a ValidationError to a human-readable string. Pure, no I/O."""
    match error:
        case ValidationError.PAYLOAD_EMPTY:
            return "payload is empty — nothing to process"
        case ValidationError.PAYLOAD_TOO_LARGE:
            return "payload exceeds the configured size ceiling"
        case ValidationError.INVALID_MAGIC_HEADER:
            return "magic header byte mismatch"
        case ValidationError.CHECKSUM_MISMATCH:
            return "checksum verification failed"
        case _ as unreachable:
            # §4.1 — exhaustiveness gate: pyright narrows this to Never
            raise AssertionError(f"Unhandled ValidationError variant: {unreachable}")


# ---------------------------------------------------------------------------
# §5 §6.4 — Async service: no blocking I/O in async functions.
# asyncio.TaskGroup for structured concurrency (Python 3.11+).
# ---------------------------------------------------------------------------

class IngestService:
    """
    Orchestrates validation, caching, and persistence of ingest operations.

    §6.4 — Imperative shell: all I/O lives here; pure calculations are
    delegated to `validate_payload` (the functional core).
    """

    def __init__(self, repository: IngestRepository, config: IngestConfig | None = None) -> None:
        self._repository = repository
        self._config = config or IngestConfig()

    async def process(
        self,
        account_id: AccountId,
        raw_payload: bytes,
    ) -> Result[IngestReceipt, ValidationError]:
        """
        Full pipeline: cache check → validate → persist.

        §6.4 — All I/O is async; no blocking calls in this coroutine.
        """
        # Check cache first; avoid duplicate work
        cached = await self._repository.find_in_cache(account_id)
        if cached is not None:
            return Ok(cached)

        # §8 — secrets module for session ID generation (not `random`)
        session_id = SessionId(secrets.token_urlsafe(16))

        result = validate_payload(account_id, raw_payload, session_id, self._config)

        if isinstance(result, Ok):
            await self._repository.save(result.value)

        return result

    async def process_batch(
        self,
        requests: list[tuple[AccountId, bytes]],
    ) -> list[Result[IngestReceipt, ValidationError]]:
        """
        Processes multiple requests concurrently.

        §6.4 — asyncio.TaskGroup for structured concurrency: if any task
        raises, all others are cancelled and an ExceptionGroup is raised.
        """
        results: list[Result[IngestReceipt, ValidationError]] = []

        async with asyncio.TaskGroup() as tg:
            tasks = [
                tg.create_task(self.process(account_id, payload))
                for account_id, payload in requests
            ]

        # All tasks completed successfully (ExceptionGroup raised otherwise)
        results.extend(task.result() for task in tasks)
        return results


# ---------------------------------------------------------------------------
# §8 — Lazy pipeline: generator expression over records.
# Zero intermediate allocation — the caller consumes one record at a time.
# ---------------------------------------------------------------------------

def filter_valid_receipts(
    receipts: list[IngestReceipt],
    min_record_count: int,
) -> Iterator[IngestReceipt]:
    """
    Lazily yields receipts that meet the minimum record threshold.

    §8 — Generator: no intermediate list allocation regardless of input size.
    §6.4 — Pure: no I/O, no side effects.
    """
    return (r for r in receipts if r.record_count >= min_record_count)


@functools.cache
def compute_max_records_for_budget(byte_budget: int, record_size: int = 16) -> int:
    """
    Computes maximum record count for a given byte budget.

    §8 — @functools.cache: memoized; called repeatedly with the same args
    during planning (e.g., capacity estimation loops).
    §6.4 — Pure: deterministic, no I/O.
    """
    if record_size <= 0:
        raise ValueError(f"record_size must be > 0, got {record_size}")
    return byte_budget // record_size
