#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <string>
#include <string_view>

namespace fat32_recovery::integrity {

using Digest = std::array<std::uint8_t, 32>;

class Sha256 {
public:
    static constexpr std::uint64_t max_bytes = std::numeric_limits<std::uint64_t>::max() / 8;
    static constexpr bool can_append(std::uint64_t current, std::uint64_t count) noexcept {
        return current <= max_bytes && count <= max_bytes - current;
    }

    // An invalid update leaves the context unchanged. Finalize seals it and is idempotent.
    bool update(const std::uint8_t* data, std::size_t size) noexcept;
    Digest finalize() noexcept;

private:
    void compress(const std::uint8_t* block) noexcept;
    std::array<std::uint32_t, 8> state_{0x6a09e667U,0xbb67ae85U,0x3c6ef372U,0xa54ff53aU,
                                        0x510e527fU,0x9b05688cU,0x1f83d9abU,0x5be0cd19U};
    std::array<std::uint8_t, 64> block_{};
    std::uint64_t bytes_{};
    std::size_t used_{};
    bool finalized_{};
    Digest digest_{};
};

std::string hex_digest(const Digest& digest);
bool parse_digest(std::string_view text, Digest& digest) noexcept;

} // namespace fat32_recovery::integrity
