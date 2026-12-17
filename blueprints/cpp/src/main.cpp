// Requires: C++23 or later (-std=c++23)
// Demonstrates: std::expected monadic chaining, std::visit exhaustive dispatch,
// [[likely]]/[[unlikely]] branch hints, structured bindings, and the
// Zajfan error-at-value architecture (§6.1, §5).

#include "zajfan/service.hpp"
#include <array>
#include <cstddef>
#include <iostream>
#include <print>  // C++23 std::println

int main() {
    // §4.2 — Branded IDs: wrong order is a compile error.
    const zajfan::SessionId session { 42ULL };

    // Sample payload: magic byte + 31 data bytes = 1 record (16 bytes) + padding.
    const std::array<std::byte, 32> sample_data{
        std::byte{0x5A},
        std::byte{0x01}, std::byte{0x02}, std::byte{0x03},
    };

    // §6.1 §3.1 — Monadic chaining: .and_then() composes multiple fallible steps
    // without nested if-checks. Each step receives the previous success value.
    const auto result = zajfan::parse_and_validate_payload(sample_data, session)
        .and_then([](zajfan::IngestReceipt receipt) -> zajfan::Result<zajfan::IngestReceipt, zajfan::ValidationError> {
            // Downstream validation step (e.g. checksum, schema check)
            if (receipt.bytes_processed == 0) [[unlikely]] {
                return zajfan::Unexpected(zajfan::ValidationError::ChecksumMismatch);
            }
            return receipt;
        });

    // §5 — Error handling: pattern-match on success/failure without try/catch.
    if (!result) [[unlikely]] {
        std::println(stderr, "[Error] Validation failed: {}",
            zajfan::describe(result.error()));
        return 1;
    }

    // §4.1 — Structured binding: extracts named fields from IngestReceipt.
    const auto& [bytes, records, sess] = *result;
    std::println("[Success] Session {} — ingested {} bytes across {} records.",
        sess.value(), bytes, records);

    // §4.1 — std::variant + overloaded: exhaustive state machine dispatch.
    // Adding a new IngestState variant without a handler here is a compile error.
    zajfan::IngestState state { zajfan::IngestIdle{} };
    state = zajfan::advance_ingest_state(std::move(state), records);
    state = zajfan::advance_ingest_state(std::move(state), 0U);  // sentinel → Done

    std::visit(zajfan::overloaded{
        [](const zajfan::IngestIdle&)    { std::println("  State: Idle"); },
        [](const zajfan::IngestRunning& r) {
            std::println("  State: Running ({} records so far)", r.records_so_far);
        },
        [](const zajfan::IngestDone& d)  {
            std::println("  State: Done ({} records total)", d.receipt.record_count);
        },
        [](const zajfan::IngestFailed& f) {
            std::println(stderr, "  State: Failed — {}", zajfan::describe(f.reason));
        },
    }, state);

    return 0;
}
