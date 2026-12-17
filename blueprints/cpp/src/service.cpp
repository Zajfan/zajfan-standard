// Requires: C++23 or later (-std=c++23 / -std=c++26)
#include "zajfan/service.hpp"

namespace zajfan {

// §8 — Constants defined with constexpr: evaluated at compile time, no ODR concerns.
constexpr std::size_t kMaxPayloadBytes { 1024UZ * 1024UZ };  // 1 MiB ceiling
constexpr std::byte   kMagicByte       { 0x5A };             // 'Z' — Zajfan marker

// ---------------------------------------------------------------------------
// §6.1 §3.1 — parse_and_validate_payload
//
// Guard clauses return failure values immediately — no nesting, flat happy path.
// [[nodiscard]] is on the declaration; noexcept prevents stack-unwinding overhead.
// ---------------------------------------------------------------------------
[[nodiscard]] Result<IngestReceipt, ValidationError> parse_and_validate_payload(
    std::span<const std::byte> payload,
    SessionId                  session_id
) noexcept {
    // Guard 1: Empty check
    if (payload.empty()) [[unlikely]] {
        return Unexpected(ValidationError::PayloadEmpty);
    }

    // Guard 2: Size ceiling — defense against payload exhaustion attacks (§10.4)
    if (payload.size() > kMaxPayloadBytes) [[unlikely]] {
        return Unexpected(ValidationError::PayloadTooLarge);
    }

    // Guard 3: Magic header — format verification
    if (payload.front() != kMagicByte) [[unlikely]] {
        return Unexpected(ValidationError::InvalidMagicHeader);
    }

    // Happy path: linear and flat at base indentation
    const auto bytes_processed = static_cast<uint64_t>(payload.size());
    const auto record_count    = static_cast<uint32_t>(bytes_processed / 16U);

    return IngestReceipt{
        .bytes_processed = bytes_processed,
        .record_count    = record_count,
        .session_id      = session_id,
    };
}

// ---------------------------------------------------------------------------
// §4.1 — advance_ingest_state: exhaustive std::visit with the overloaded helper.
//
// Adding a new IngestState variant without handling it here is a compile error
// when the lambda set is non-generic (no catch-all auto lambda).
// ---------------------------------------------------------------------------
[[nodiscard]] IngestState advance_ingest_state(
    IngestState current,
    uint32_t    new_records
) noexcept {
    return std::visit(overloaded{
        // Idle → Running on first batch
        [new_records](IngestIdle) -> IngestState {
            return IngestRunning{ .records_so_far = new_records };
        },
        // Running → accumulate, or Done when new_records == 0 (sentinel)
        [new_records](IngestRunning r) -> IngestState {
            if (new_records == 0U) [[unlikely]] {
                return IngestDone{ .receipt = IngestReceipt{
                    .bytes_processed = r.records_so_far * 16ULL,
                    .record_count    = r.records_so_far,
                    .session_id      = SessionId{ 0 },
                }};
            }
            return IngestRunning{ .records_so_far = r.records_so_far + new_records };
        },
        // Terminal states are not advanceable — return unchanged
        [](IngestDone d)   -> IngestState { return d; },
        [](IngestFailed f) -> IngestState { return f; },
    }, std::move(current));
}

} // namespace zajfan
