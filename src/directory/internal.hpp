#pragma once

#include "fat32_recovery/directory/analysis.hpp"

namespace fat32_recovery::directory::detail {

constexpr std::size_t slot_size = 32;
constexpr std::uint8_t deleted_marker = 0xE5;

inline void warn(Entry& entry, Warning warning) noexcept {
    entry.warnings |= static_cast<unsigned>(warning);
}

class LongName {
public:
    // Returns true if a previous unpaired sequence was displaced.
    bool push(const std::uint8_t* slot);
    bool observed() const noexcept { return observed_; }
    std::optional<std::string> decode(const std::array<std::uint8_t, 11>& short_name) const;
    void reset() noexcept { observed_ = false; valid_ = false; }

private:
    bool observed_{};
    bool valid_{};
    unsigned entries_{};
    unsigned remaining_{};
    unsigned checksum_{};
    std::array<std::uint16_t, 260> units_{};
};

Candidate make_candidate(const fat32::Volume& volume, const Entry& entry,
                         const std::uint8_t* slot, bool deleted_long_slots_seen);

}  // namespace fat32_recovery::directory::detail
