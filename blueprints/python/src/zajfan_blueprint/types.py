"""
Canonical Python type primitives demonstrating the Zajfan Engineering Standard.

Patterns shown (§ references map to the Engineering Standard):
  §4.2  — Branded NewType for compile-time domain ID separation
  §4.1  — StrEnum for exhaustive domain states
  §5    — Result[T, E] as a value type; domain functions never raise for expected failures
  §4    — frozen dataclasses as immutable value objects
  §6.4  — Protocol for structural typing at module boundaries
"""

from __future__ import annotations

import dataclasses
from enum import StrEnum
from typing import Generic, Protocol, TypeVar

# ---------------------------------------------------------------------------
# §4.2 — Branded types: primitives crossing domain boundaries must be named.
# Python's NewType creates a distinct type identity for type-checkers (mypy/pyright)
# while remaining the underlying type at runtime — zero overhead.
# ---------------------------------------------------------------------------
# Note: Python 3.12+ can use `type AccountId = str` syntax instead.

from typing import NewType

AccountId = NewType("AccountId", str)
SessionId = NewType("SessionId", str)
PayloadBytes = NewType("PayloadBytes", int)

# ---------------------------------------------------------------------------
# §5 — Result[T, E]: domain errors are values, never raised exceptions.
# ---------------------------------------------------------------------------

T = TypeVar("T")
E = TypeVar("E")


@dataclasses.dataclass(frozen=True, slots=True)
class Ok(Generic[T]):
    """Successful outcome carrying a value."""
    value: T
    ok: bool = dataclasses.field(default=True, init=False)


@dataclasses.dataclass(frozen=True, slots=True)
class Err(Generic[E]):
    """Failed outcome carrying an error."""
    error: E
    ok: bool = dataclasses.field(default=False, init=False)


type Result[T, E] = Ok[T] | Err[E]  # noqa: UP040  # requires Python 3.12


# ---------------------------------------------------------------------------
# §4.1 — StrEnum: exhaustive domain state; the enum IS a string.
# Works transparently with JSON serializers, database drivers, and f-strings.
# ---------------------------------------------------------------------------

class ValidationError(StrEnum):
    PAYLOAD_EMPTY         = "PAYLOAD_EMPTY"
    PAYLOAD_TOO_LARGE     = "PAYLOAD_TOO_LARGE"
    INVALID_MAGIC_HEADER  = "INVALID_MAGIC_HEADER"
    CHECKSUM_MISMATCH     = "CHECKSUM_MISMATCH"


# ---------------------------------------------------------------------------
# §4 — Immutable value objects via frozen dataclass with __slots__.
# `slots=True` eliminates the per-instance __dict__ — lower memory, faster access.
# ---------------------------------------------------------------------------

@dataclasses.dataclass(frozen=True, slots=True)
class IngestReceipt:
    """Proof of a successful ingest operation. Immutable value object."""
    account_id:      AccountId
    bytes_processed: PayloadBytes
    record_count:    int
    session_id:      SessionId


@dataclasses.dataclass(frozen=True, slots=True)
class IngestConfig:
    """Pipeline configuration. Frozen — shared safely across threads."""
    max_bytes:  int  = 1_048_576  # 1 MiB
    magic_byte: int  = 0x5A       # 'Z' — Zajfan marker
    label:      str  = "default"


# ---------------------------------------------------------------------------
# §4   — Protocol for structural typing: any class with these methods satisfies
# the contract without inheriting from a base class. Duck typing with contracts.
# ---------------------------------------------------------------------------

class IngestRepository(Protocol):
    """Storage contract for the ingest pipeline. Structural — no inheritance needed."""

    async def find_in_cache(self, account_id: AccountId) -> IngestReceipt | None: ...

    async def save(self, receipt: IngestReceipt) -> None: ...
