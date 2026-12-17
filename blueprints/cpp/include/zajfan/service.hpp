#pragma once

// Canonical service API demonstrating the Zajfan Engineering Standard.
//
// Patterns shown:
//   §6.1 §3.1  — std::expected + [[nodiscard]] + guard clauses (no exceptions)
//   §4.2       — BrandedId for domain-safe identifiers
//   §4.1       — std::variant sum type for ingest state
//   §6.1       — std::span<const std::byte> for all buffer parameters
//   §4         — Rule of Zero on value types (no manual destructor/copy/move)
//   §6.1       — alignas(32) on SIMD-eligible buffers
//   §6.1       — inline namespace for versioned API stability

#include "zajfan/types.hpp"
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <variant>
#include <vector>

namespace zajfan {

// ---------------------------------------------------------------------------
// §4.2 — Domain ID types: interchanging them is a compile-time error.
// ---------------------------------------------------------------------------
struct UserIdTag {};
using UserId = BrandedId<uint64_t, UserIdTag>;

struct SessionIdTag {};
using SessionId = BrandedId<uint64_t, SessionIdTag>;

// ---------------------------------------------------------------------------
// §6.1 — Error enum: enum class with explicit underlying type.
// A switch on this type without all cases is a compiler warning (-Wswitch-enum).
// ---------------------------------------------------------------------------
enum class ValidationError : uint8_t {
    PayloadEmpty      = 0,
    PayloadTooLarge   = 1,
    InvalidMagicHeader = 2,
    ChecksumMismatch  = 3,
};

/// Returns a human-readable description — useful for logging at the outer boundary.
[[nodiscard]] constexpr std::string_view describe(ValidationError e) noexcept {
    switch (e) {
        case ValidationError::PayloadEmpty:       return "payload is empty";
        case ValidationError::PayloadTooLarge:    return "payload exceeds the size ceiling";
        case ValidationError::InvalidMagicHeader: return "magic header byte mismatch";
        case ValidationError::ChecksumMismatch:   return "checksum verification failed";
    }
    // Unreachable: all enum values handled above.
    // __builtin_unreachable() informs the optimizer without introducing UB via a missing return.
    __builtin_unreachable();
}

// ---------------------------------------------------------------------------
// §4   — Value type: Rule of Zero. All members are owned via RAII types.
//        No manual destructor, copy, or move — the compiler generates them.
// ---------------------------------------------------------------------------
struct IngestReceipt {
    uint64_t bytes_processed { 0 };
    uint32_t record_count    { 0 };
    SessionId session_id;

    // static_assert documents the memory layout assumption for downstream
    // serializers or network protocols that read these fields.
    static_assert(sizeof(bytes_processed) == 8);
    static_assert(sizeof(record_count) == 4);
};

// ---------------------------------------------------------------------------
// §4.1 — Sum type: ingest state as std::variant (not inheritance hierarchy).
// Adding a new state requires handling it in every std::visit call site —
// the compiler enforces exhaustiveness when [[nodiscard]] + overloaded is used.
// ---------------------------------------------------------------------------
struct IngestIdle    {};
struct IngestRunning { uint32_t records_so_far; };
struct IngestDone    { IngestReceipt receipt; };
struct IngestFailed  { ValidationError reason; };

using IngestState = std::variant<IngestIdle, IngestRunning, IngestDone, IngestFailed>;

// ---------------------------------------------------------------------------
// §6.1 — SIMD-eligible buffer: 32-byte alignment for AVX2 vector operations.
// Never pass this by value; use std::span<const float> in function parameters.
// ---------------------------------------------------------------------------
struct alignas(32) SampleBlock {
    static constexpr std::size_t kCapacity = 512;
    std::array<float, kCapacity> samples {};
    uint32_t count { 0 };
};
static_assert(alignof(SampleBlock) == 32, "SampleBlock must be 32-byte aligned for AVX2");

// ---------------------------------------------------------------------------
// §6.1 §3.1 — Public API: pure, [[nodiscard]], noexcept, std::span parameters.
// ---------------------------------------------------------------------------

/// Validates and ingests a byte payload.
/// Returns an IngestReceipt on success, ValidationError on expected failures.
/// Never throws — all errors are modeled as values.
[[nodiscard]] Result<IngestReceipt, ValidationError> parse_and_validate_payload(
    std::span<const std::byte> payload,
    SessionId session_id
) noexcept;

/// Advances an IngestState machine by one record batch.
/// Demonstrates exhaustive std::visit usage at the call site (see service.cpp).
[[nodiscard]] IngestState advance_ingest_state(IngestState current, uint32_t new_records) noexcept;

} // namespace zajfan
