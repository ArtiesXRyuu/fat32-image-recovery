#pragma once

#include "fat32_recovery/carving/carving.hpp"

#include <array>
#include <functional>

namespace fat32_recovery::carving::detail {

class Cursor {
public:
    Cursor(const fat32::Volume& volume, std::uint64_t start, std::uint64_t end,
           std::uint64_t size_limit, std::uint64_t& budget);
    using Read = std::function<fat32::Error(std::uint64_t, std::uint8_t*, std::size_t)>;
    Cursor(Read read, std::uint64_t start, std::uint64_t end,
           std::uint64_t size_limit, std::uint64_t& budget);
    bool read(std::uint8_t* output, std::size_t size);
    bool byte(std::uint8_t& value) { return read(&value, 1); }
    [[nodiscard]] std::uint64_t position() const noexcept { return position_; }
    [[nodiscard]] Validation status() const noexcept { return status_; }
    [[nodiscard]] const char* reason() const noexcept { return reason_; }
    [[nodiscard]] const fat32::Error& io_error() const noexcept { return io_error_; }

private:
    Read read_;
    std::uint64_t position_;
    const std::uint64_t bound_;
    const bool capped_;
    std::uint64_t& budget_;
    std::array<std::uint8_t, 4096> cache_{};
    std::uint64_t cache_start_{};
    std::size_t cached_{};
    Validation status_{Validation::valid};
    const char* reason_{""};
    fat32::Error io_error_{};
};

struct Structure {
    Validation status{Validation::valid};
    const char* detail{""};
    bool png_crc_mismatch{};
};

constexpr std::uint16_t be16(const std::uint8_t* p) noexcept {
    return static_cast<std::uint16_t>((static_cast<unsigned>(p[0]) << 8U) | p[1]);
}
constexpr std::uint32_t be32(const std::uint8_t* p) noexcept {
    return (static_cast<std::uint32_t>(p[0]) << 24U) |
           (static_cast<std::uint32_t>(p[1]) << 16U) |
           (static_cast<std::uint32_t>(p[2]) << 8U) | p[3];
}

inline constexpr std::array<std::uint8_t, 8> png_signature{137,80,78,71,13,10,26,10};
std::uint32_t crc_update(std::uint32_t crc, const std::uint8_t* data, std::size_t size) noexcept;
Structure validate_jpeg(Cursor& cursor);
Structure validate_png(Cursor& cursor);
Structure validate(Type type, Cursor& cursor);
Limits bounded(Limits requested) noexcept;
Export export_candidate(const fat32::Volume& volume, const ImageSnapshot& baseline,
                        const std::filesystem::path& image, const Candidate& candidate,
                        std::size_t index, const std::filesystem::path& directory);

} // namespace fat32_recovery::carving::detail
