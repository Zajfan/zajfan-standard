#include "zajfan/service.hpp"
#include <array>
#include <cassert>
#include <iostream>
#include <vector>

void test_parse_payload_when_empty_should_fail() {
    const std::vector<std::byte> empty_payload;
    const auto result = zajfan::parse_and_validate_payload(empty_payload);

    assert(!result.has_value());
    assert(result.error() == zajfan::ValidationError::PayloadEmpty);
    std::cout << "  PASS: test_parse_payload_when_empty_should_fail\n";
}

void test_parse_payload_when_invalid_header_should_fail() {
    const std::array<std::byte, 4> bad_payload{
        std::byte{0x00}, std::byte{0x01}, std::byte{0x02}, std::byte{0x03}
    };
    const auto result = zajfan::parse_and_validate_payload(bad_payload);

    assert(!result.has_value());
    assert(result.error() == zajfan::ValidationError::InvalidMagicHeader);
    std::cout << "  PASS: test_parse_payload_when_invalid_header_should_fail\n";
}

void test_parse_payload_when_valid_should_succeed() {
    const std::array<std::byte, 16> valid_payload{
        std::byte{0x5A}, std::byte{0x00}
    };
    const auto result = zajfan::parse_and_validate_payload(valid_payload);

    assert(result.has_value());
    assert(result->bytes_processed == 16);
    assert(result->record_count == 1);
    std::cout << "  PASS: test_parse_payload_when_valid_should_succeed\n";
}

int main() {
    std::cout << "[Test Suite] Running Zajfan Invariant Tests...\n";
    test_parse_payload_when_empty_should_fail();
    test_parse_payload_when_invalid_header_should_fail();
    test_parse_payload_when_valid_should_succeed();
    std::cout << "[Test Suite] All invariant tests passed successfully.\n";
    return 0;
}
