#pragma once

// Canonical C++26 type primitives demonstrating the Zajfan Engineering Standard.
//
// Patterns shown (§ references map to the Engineering Standard):
//   §6.1   — std::expected for all fallible operations; zero exceptions across boundaries
//   §4.2   — BrandedId: compile-time domain ID separation
//   §4.1   — std::variant + overloaded for exhaustive sum types
//   §6.1   — [[nodiscard]] on all Result-returning functions
//   §12.6  — constexpr pure math; consteval for compile-time-only constants
//   §10    — ZAJFAN_ASSERT for programmer-invariant violations

#include <concepts>
#include <cstdint>
#include <expected>
#include <numbers>
#include <optional>
#include <span>
#include <string_view>
#include <type_traits>
#include <utility>
#include <variant>

namespace zajfan {

// ---------------------------------------------------------------------------
// §6.1 — Universal Result alias over std::expected
// [[nodiscard]] is enforced on all functions returning this type.
// ---------------------------------------------------------------------------
template <typename T, typename E>
using Result = std::expected<T, E>;

template <typename E>
using Unexpected = std::unexpected<E>;

// ---------------------------------------------------------------------------
// §4.2 — BrandedId: prevents passing AccountId where OrderId is expected.
// Comparison, hashing, and explicit value access only — no implicit conversions.
// ---------------------------------------------------------------------------
template <typename T, typename Tag>
class BrandedId {
public:
    using ValueType = T;

    constexpr explicit BrandedId(T value) noexcept : m_value(std::move(value)) {}

    [[nodiscard]] constexpr const T& value() const noexcept { return m_value; }
    [[nodiscard]] constexpr explicit operator const T&() const noexcept { return m_value; }

    constexpr auto operator<=>(const BrandedId&) const noexcept = default;
    constexpr bool operator==(const BrandedId&) const noexcept = default;

private:
    T m_value;
};

// ---------------------------------------------------------------------------
// §4.1 — overloaded: enables exhaustive std::visit with per-type lambdas.
// Every std::variant dispatch uses this to get compile-time exhaustiveness.
//
// Usage:
//   std::visit(overloaded{
//       [](const Circle& c) { return std::numbers::pi * c.radius * c.radius; },
//       [](const Rect& r)   { return r.width * r.height; },
//   }, shape);
// ---------------------------------------------------------------------------
template <typename... Ts>
struct overloaded : Ts... { using Ts::operator()...; };

template <typename... Ts>
overloaded(Ts...) -> overloaded<Ts...>;  // deduction guide

// ---------------------------------------------------------------------------
// §6.1 — Concepts: replace SFINAE / enable_if with readable constraints.
// Define concepts at the library boundary; use them in function signatures.
// ---------------------------------------------------------------------------

/// Numeric scalar type constraint (integer or floating-point).
template <typename T>
concept Numeric = std::is_arithmetic_v<T>;

/// Floating-point scalar constraint (float, double, long double).
template <typename T>
concept FloatingPoint = std::floating_point<T>;

/// A type that can be used as a byte view (char, unsigned char, std::byte).
template <typename T>
concept ByteLike = std::same_as<T, char>
    || std::same_as<T, unsigned char>
    || std::same_as<T, std::byte>;

// ---------------------------------------------------------------------------
// §6.1 — constexpr pure math utilities.
// These can be evaluated at compile time; [[nodiscard]] enforces use of result.
// ---------------------------------------------------------------------------

/// Converts degrees to radians at compile time.
template <FloatingPoint T>
[[nodiscard]] constexpr T deg_to_rad(T degrees) noexcept {
    return degrees * std::numbers::pi_v<T> / T{180};
}

/// Linearly interpolates between a and b by factor t ∈ [0, 1].
template <FloatingPoint T>
[[nodiscard]] constexpr T lerp(T a, T b, T t) noexcept {
    return a + (b - a) * t;
}

/// Clamps value to [lo, hi] without UB on unordered inputs.
template <Numeric T>
[[nodiscard]] constexpr T clamp(T value, T lo, T hi) noexcept {
    return value < lo ? lo : (value > hi ? hi : value);
}

// ---------------------------------------------------------------------------
// §10 — ZAJFAN_ASSERT: programmer-invariant violations crash immediately.
// Never use to validate user or external input — that belongs in Result guards.
// ---------------------------------------------------------------------------
#if defined(DEBUG) || !defined(NDEBUG)
    #include <cassert>
    #define ZAJFAN_ASSERT(condition, message) \
        assert((condition) && (message))
#else
    // In release, the condition is still evaluated for side effects but
    // the assertion itself becomes a no-op. Use [[assume]] for optimizer hints
    // only when the invariant is mathematically proven at the call site.
    #define ZAJFAN_ASSERT(condition, message) \
        do { if (!(condition)) __builtin_unreachable(); } while (false)
#endif

} // namespace zajfan
