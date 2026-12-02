#include "internal.hpp"

namespace fat32_recovery::directory {
namespace {

void append_hex(std::string& text, std::uint64_t value, unsigned digits) {
    constexpr char alphabet[] = "0123456789abcdef";
    while (digits > 0) {
        --digits;
        text.push_back(alphabet[(value >> (digits * 4U)) & 15U]);
    }
}

Allocation classify(fat32::EntryState state) noexcept {
    switch (state) {
    case fat32::EntryState::free: return Allocation::free;
    case fat32::EntryState::next:
    case fat32::EntryState::end_of_chain: return Allocation::allocated;
    case fat32::EntryState::reserved: return Allocation::reserved;
    case fat32::EntryState::bad: return Allocation::bad;
    case fat32::EntryState::invalid: return Allocation::invalid_reference;
    }
    return Allocation::unreadable;
}

}  // namespace

Candidate detail::make_candidate(const fat32::Volume& volume, const Entry& entry,
                                  const std::uint8_t* slot, bool deleted_long_slots_seen) {
    Candidate result{};
    const auto& geometry = volume.geometry();
    const auto& boot = volume.boot();
    result.id = "d1-";
    append_hex(result.id, geometry.volume_bytes, 16);
    append_hex(result.id, geometry.data_offset, 16);
    append_hex(result.id, geometry.cluster_bytes, 8);
    append_hex(result.id, boot.root_cluster, 8);
    append_hex(result.id, boot.volume_id ? 1U : 0U, 1);
    append_hex(result.id, boot.volume_id.value_or(0), 8);
    append_hex(result.id, geometry.selected_fat, 2);
    append_hex(result.id, entry.parent_cluster, 8);
    append_hex(result.id, entry.offset, 16);
    for (std::size_t index = 0; index < slot_size; ++index) {
        append_hex(result.id, slot[index], 2);
    }

    result.deleted_long_slots_seen = deleted_long_slots_seen;
    result.metadata_valid = entry.warnings == 0;
    if (entry.size == 0 && entry.first_cluster == 0) {
        return result;
    }
    if (!volume.cluster_offset(entry.first_cluster)) {
        result.allocation = Allocation::invalid_cluster;
        return result;
    }
    const auto observation = volume.fat_entry(entry.first_cluster);
    if (observation.error) {
        result.allocation = Allocation::unreadable;
        return result;
    }
    result.fat_copies_differ = observation.entry.differing_copies != 0;
    result.allocation = geometry.mirrored && result.fat_copies_differ
        ? Allocation::mirror_conflict : classify(observation.entry.state);
    return result;
}

const char* allocation_text(Allocation allocation) noexcept {
    switch (allocation) {
    case Allocation::none: return "not applicable";
    case Allocation::invalid_cluster: return "invalid recorded cluster";
    case Allocation::free: return "free";
    case Allocation::allocated: return "allocated";
    case Allocation::reserved: return "reserved";
    case Allocation::bad: return "bad";
    case Allocation::invalid_reference: return "invalid FAT reference";
    case Allocation::mirror_conflict: return "mirrored FAT conflict";
    case Allocation::unreadable: return "unreadable";
    }
    return "unknown";
}

}  // namespace fat32_recovery::directory
