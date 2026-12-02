#include "internal.hpp"

namespace fat32_recovery::carving::detail {
namespace {
constexpr auto table() noexcept {
    std::array<std::uint32_t, 256> values{};
    for (std::size_t i = 0; i < values.size(); ++i) {
        auto value = static_cast<std::uint32_t>(i);
        for (unsigned bit = 0; bit < 8; ++bit) {
            value = (value >> 1U) ^ ((value & 1U) != 0 ? 0xEDB88320U : 0U);
        }
        values[i] = value;
    }
    return values;
}
constexpr auto crc_table = table();
}

std::uint32_t crc_update(std::uint32_t crc, const std::uint8_t* data, std::size_t size) noexcept {
    for (std::size_t i = 0; i < size; ++i) {
        crc = (crc >> 8U) ^ crc_table[(crc ^ data[i]) & 0xFFU];
    }
    return crc;
}
} // namespace fat32_recovery::carving::detail
