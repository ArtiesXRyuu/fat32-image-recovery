#pragma once

#include <cstdint>
#include <limits>
#include <type_traits>

namespace fat32_recovery {

enum class NumericError { none, overflow, invalid_conversion };

template <typename T>
struct NumericResult {
    T value{};
    NumericError error{NumericError::none};

    explicit constexpr operator bool() const noexcept { return error == NumericError::none; }
};

constexpr NumericResult<std::uint64_t> checked_add(std::uint64_t left,
                                                    std::uint64_t right) noexcept {
    if (right > std::numeric_limits<std::uint64_t>::max() - left) {
        return {0, NumericError::overflow};
    }
    return {left + right};
}

constexpr NumericResult<std::uint64_t> checked_multiply(std::uint64_t left,
                                                         std::uint64_t right) noexcept {
    if (left != 0 && right > std::numeric_limits<std::uint64_t>::max() / left) {
        return {0, NumericError::overflow};
    }
    return {left * right};
}

constexpr bool range_within(std::uint64_t offset, std::uint64_t length,
                            std::uint64_t limit) noexcept {
    return offset <= limit && length <= limit - offset;
}

template <typename To, typename From>
constexpr NumericResult<To> checked_integer_cast(From value) noexcept {
    static_assert(std::is_integral_v<To> && std::is_integral_v<From>);
    static_assert(!std::is_same_v<To, bool> && !std::is_same_v<From, bool>);
    static_assert(std::numeric_limits<To>::digits <= std::numeric_limits<std::uintmax_t>::digits);
    static_assert(std::numeric_limits<From>::digits <= std::numeric_limits<std::uintmax_t>::digits);

    // Check negative values in a signed domain before considering unsigned conversion.
    if constexpr (std::is_signed_v<From>) {
        if (value < 0) {
            if constexpr (std::is_unsigned_v<To>) {
                return {0, NumericError::invalid_conversion};
            } else {
                if (static_cast<std::intmax_t>(value) <
                    static_cast<std::intmax_t>(std::numeric_limits<To>::min())) {
                    return {0, NumericError::invalid_conversion};
                }
                return {static_cast<To>(value)};
            }
        }
    }
    if (static_cast<std::uintmax_t>(value) >
        static_cast<std::uintmax_t>(std::numeric_limits<To>::max())) {
        return {0, NumericError::invalid_conversion};
    }
    return {static_cast<To>(value)};
}

}  // namespace fat32_recovery
