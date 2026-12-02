#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>

namespace fat32_recovery {

namespace detail {

template <typename T>
constexpr std::optional<T> read_little_endian(const std::uint8_t* buffer, std::size_t size,
                                               std::size_t offset) noexcept {
    if (buffer == nullptr || offset > size || sizeof(T) > size - offset) {
        return std::nullopt;
    }
    std::uint64_t value = 0;
    for (std::size_t index = 0; index < sizeof(T); ++index) {
        value |= static_cast<std::uint64_t>(buffer[offset + index]) << (8 * index);
    }
    return static_cast<T>(value);
}

}  // namespace detail

constexpr std::optional<std::uint16_t> read_le16(const std::uint8_t* buffer, std::size_t size,
                                                  std::size_t offset = 0) noexcept {
    return detail::read_little_endian<std::uint16_t>(buffer, size, offset);
}

constexpr std::optional<std::uint32_t> read_le32(const std::uint8_t* buffer, std::size_t size,
                                                  std::size_t offset = 0) noexcept {
    return detail::read_little_endian<std::uint32_t>(buffer, size, offset);
}

constexpr std::optional<std::uint64_t> read_le64(const std::uint8_t* buffer, std::size_t size,
                                                  std::size_t offset = 0) noexcept {
    return detail::read_little_endian<std::uint64_t>(buffer, size, offset);
}

}  // namespace fat32_recovery
