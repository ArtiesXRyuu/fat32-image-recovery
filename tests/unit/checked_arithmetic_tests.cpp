#include "fat32_recovery/util/checked_arithmetic.hpp"

#include <cstdint>
#include <limits>

namespace {
using namespace fat32_recovery;

constexpr bool addition_and_multiplication() {
    constexpr auto max = std::numeric_limits<std::uint64_t>::max();
    return checked_add(max, 0).value == max &&
           checked_add(max, 1).error == NumericError::overflow &&
           checked_add(max - 1, 1).value == max &&
           checked_multiply(max, 0).value == 0 &&
           checked_multiply(1, max).value == max &&
           checked_multiply(max, 2).error == NumericError::overflow &&
           checked_multiply(9, 7).value == 63;
}

constexpr bool conversions_and_ranges() {
    constexpr auto max = std::numeric_limits<std::uint64_t>::max();
    return checked_integer_cast<std::uint64_t>(-1).error == NumericError::invalid_conversion &&
           checked_integer_cast<std::int64_t>(max).error == NumericError::invalid_conversion &&
           checked_integer_cast<std::int8_t>(-128).value == -128 &&
           checked_integer_cast<std::int8_t>(-129).error == NumericError::invalid_conversion &&
           checked_integer_cast<std::uint16_t>(65536).error == NumericError::invalid_conversion &&
           checked_integer_cast<std::int8_t>(std::uint16_t{128}).error ==
               NumericError::invalid_conversion &&
           checked_integer_cast<std::int64_t>(std::numeric_limits<std::int64_t>::min()).value ==
               std::numeric_limits<std::int64_t>::min() &&
           range_within(max, 0, max) && range_within(max - 1, 1, max) &&
           !range_within(max, 1, max) && !range_within(max, 0, max - 1);
}

static_assert(addition_and_multiplication());
static_assert(conversions_and_ranges());
}  // namespace

int main() {
    return addition_and_multiplication() && conversions_and_ranges() ? 0 : 1;
}
