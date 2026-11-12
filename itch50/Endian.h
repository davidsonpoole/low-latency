#pragma once

#include <bit>
#include <concepts>

namespace ll::itch50 {

// ITCH sends every integer field big-endian.
template <std::unsigned_integral T>
[[nodiscard]] constexpr T fromBigEndian(T v) noexcept {
    if constexpr (std::endian::native == std::endian::little) {
        return std::byteswap(v);
    } else {
        return v;
    }
}

// Swapping bytes is its own inverse, so encoding is the same operation.
template <std::unsigned_integral T>
[[nodiscard]] constexpr T toBigEndian(T v) noexcept {
    return fromBigEndian(v);
}

} // namespace ll::itch50
