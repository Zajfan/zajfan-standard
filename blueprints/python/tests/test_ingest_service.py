"""
§9 — Unit tests: pytest naming convention test_<fn>_when_<condition>_should_<outcome>.
Tests use @pytest.mark.parametrize for data-driven cases.
No time.sleep(), no real network/disk I/O, no test-order dependencies.
"""

from __future__ import annotations

import pytest
from hypothesis import given, settings
from hypothesis import strategies as st

from zajfan_blueprint.ingest_service import (
    IngestRequestWire,
    compute_max_records_for_budget,
    describe_error,
    filter_valid_receipts,
    validate_payload,
)
from zajfan_blueprint.types import (
    AccountId,
    IngestConfig,
    IngestReceipt,
    Ok,
    Err,
    PayloadBytes,
    SessionId,
    ValidationError,
)

ACCOUNT_ID  = AccountId("acc_test")
SESSION_ID  = SessionId("sess_abc")
MAGIC       = 0x5A


# ---------------------------------------------------------------------------
# validate_payload
# ---------------------------------------------------------------------------

@pytest.mark.parametrize("payload,expected_error", [
    (b"",                        ValidationError.PAYLOAD_EMPTY),
    (b"\x5a" * (1_048_576 + 1), ValidationError.PAYLOAD_TOO_LARGE),
    (b"\xff" + b"\x00" * 15,    ValidationError.INVALID_MAGIC_HEADER),
])
def test_validate_payload_when_invalid_should_return_expected_error(
    payload: bytes,
    expected_error: ValidationError,
) -> None:
    result = validate_payload(ACCOUNT_ID, payload, SESSION_ID)
    assert isinstance(result, Err)
    assert result.error == expected_error


def test_validate_payload_when_valid_should_return_receipt_with_correct_counts() -> None:
    payload = bytes([MAGIC]) + bytes(31)  # 32 bytes = 2 records
    result = validate_payload(ACCOUNT_ID, payload, SESSION_ID)
    assert isinstance(result, Ok)
    assert result.value.record_count == 2
    assert result.value.bytes_processed == PayloadBytes(32)
    assert result.value.account_id == ACCOUNT_ID


def test_validate_payload_when_custom_config_should_respect_magic_byte() -> None:
    config = IngestConfig(magic_byte=0xAB)
    good_payload = bytes([0xAB]) + bytes(15)
    bad_payload  = bytes([0x5A]) + bytes(15)  # default magic, not custom

    assert isinstance(validate_payload(ACCOUNT_ID, good_payload, SESSION_ID, config), Ok)
    assert isinstance(validate_payload(ACCOUNT_ID, bad_payload,  SESSION_ID, config), Err)


# ---------------------------------------------------------------------------
# describe_error — full variant coverage
# ---------------------------------------------------------------------------

@pytest.mark.parametrize("error", list(ValidationError))
def test_describe_error_when_any_variant_should_return_nonempty_string(
    error: ValidationError,
) -> None:
    description = describe_error(error)
    assert isinstance(description, str)
    assert len(description) > 0


def test_describe_error_when_all_variants_should_return_distinct_descriptions() -> None:
    descriptions = [describe_error(e) for e in ValidationError]
    assert len(descriptions) == len(set(descriptions)), "each error must have a unique description"


# ---------------------------------------------------------------------------
# filter_valid_receipts — lazy generator
# ---------------------------------------------------------------------------

def _make_receipt(record_count: int) -> IngestReceipt:
    return IngestReceipt(
        account_id=ACCOUNT_ID,
        bytes_processed=PayloadBytes(record_count * 16),
        record_count=record_count,
        session_id=SESSION_ID,
    )


def test_filter_valid_receipts_when_threshold_set_should_exclude_low_count() -> None:
    receipts = [_make_receipt(1), _make_receipt(5), _make_receipt(10)]
    result = list(filter_valid_receipts(receipts, min_record_count=5))
    assert len(result) == 2
    assert all(r.record_count >= 5 for r in result)


def test_filter_valid_receipts_when_all_below_threshold_should_return_empty() -> None:
    receipts = [_make_receipt(1), _make_receipt(2)]
    result = list(filter_valid_receipts(receipts, min_record_count=10))
    assert result == []


# ---------------------------------------------------------------------------
# IngestRequestWire — boundary validation (deny_unknown_fields)
# ---------------------------------------------------------------------------

def test_ingest_request_wire_when_unknown_field_present_should_reject() -> None:
    import pydantic
    with pytest.raises(pydantic.ValidationError):
        IngestRequestWire(account_id="a", payload_b64="YQ==", version=1, extra_field="x")  # type: ignore[call-arg]


def test_ingest_request_wire_when_valid_should_parse() -> None:
    req = IngestRequestWire(account_id="acc_1", payload_b64="YQ==", version=1)
    assert req.account_id == "acc_1"


# ---------------------------------------------------------------------------
# §9 — Property-based tests with hypothesis
# ---------------------------------------------------------------------------

@given(st.integers(min_value=1, max_value=10_000_000))
@settings(max_examples=500)
def test_compute_max_records_when_positive_budget_should_never_exceed_budget(
    byte_budget: int,
) -> None:
    max_records = compute_max_records_for_budget(byte_budget)
    assert max_records * 16 <= byte_budget


@given(
    st.binary(min_size=1, max_size=1024).filter(
        lambda b: b[0] == MAGIC and len(b) <= 1_048_576
    )
)
def test_validate_payload_when_valid_magic_should_always_succeed(payload: bytes) -> None:
    result = validate_payload(ACCOUNT_ID, payload, SESSION_ID)
    assert isinstance(result, Ok), f"Expected Ok, got Err({result.error})"  # type: ignore[union-attr]
