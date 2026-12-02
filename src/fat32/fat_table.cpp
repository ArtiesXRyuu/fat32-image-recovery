#include "internal.hpp"
#include "fat32_recovery/util/checked_arithmetic.hpp"
#include "fat32_recovery/util/endian.hpp"

#include <algorithm>
#include <unordered_set>

namespace fat32_recovery::fat32 {
EntryState detail::entry_state(std::uint32_t raw, std::uint32_t max_cluster) noexcept {
    const auto value = raw & fat_mask;
    if (value == 0) return EntryState::free;
    if (value >= detail::first_eoc) return EntryState::end_of_chain;
    if (value == detail::bad_cluster) return EntryState::bad;
    if (value == 1 || value >= detail::first_reserved) return EntryState::reserved;
    return value <= max_cluster ? EntryState::next : EntryState::invalid;
}

namespace {

ChainIssue invalid_chain_entry(EntryState state) noexcept {
    switch (state) {
    case EntryState::free: return ChainIssue::free;
    case EntryState::reserved: return ChainIssue::reserved;
    case EntryState::bad: return ChainIssue::bad;
    default: return ChainIssue::invalid_next;
    }
}

}  // namespace

EntryResult Volume::inspect_entry(std::uint32_t index) const noexcept {
    if (geometry_.selected_fat >= geometry_.fat_offsets.size()) {
        return {{}, {ErrorCode::read_failure, "FAT selection is unavailable"}};
    }
    std::array<std::uint8_t, 4> bytes{};
    const auto relative = checked_multiply(index, bytes.size());
    if (!relative || !range_within(relative.value, bytes.size(), geometry_.fat_bytes)) {
        return {{}, {ErrorCode::invalid_cluster, "FAT entry exceeds the table boundary"}};
    }
    const auto read = [&](std::size_t copy, std::uint32_t& raw) {
        const auto offset = checked_add(geometry_.fat_offsets[copy], relative.value);
        if (!offset) {
            return Error{ErrorCode::arithmetic_overflow, "FAT entry offset overflow"};
        }
        if (const auto error = read_volume(offset.value, bytes.data(), bytes.size())) {
            return error;
        }
        raw = *read_le32(bytes.data(), bytes.size());
        return Error{};
    };

    FatEntry result{};
    if (const auto error = read(geometry_.selected_fat, result.raw)) {
        return {{}, error};
    }
    result.value = result.raw & detail::fat_mask;
    result.state = detail::entry_state(result.raw, geometry_.max_cluster);
    for (std::size_t copy = 0; copy < geometry_.fat_offsets.size(); ++copy) {
        if (copy == geometry_.selected_fat) {
            continue;
        }
        std::uint32_t raw{};
        if (const auto error = read(copy, raw)) {
            return {{}, error};
        }
        if ((raw & detail::fat_mask) != result.value) {
            ++result.differing_copies;
        }
    }
    return {result, {}};
}

EntryResult Volume::fat_entry(std::uint32_t cluster) const noexcept {
    if (cluster < 2 || cluster > geometry_.max_cluster) {
        return {{}, {ErrorCode::invalid_cluster, "cluster index falls outside the data cluster range"}};
    }
    return inspect_entry(cluster);
}

ChainResult Volume::walk_chain(std::uint32_t start, std::size_t step_limit,
                               const std::function<bool(std::uint32_t)>& visit) const {
    ChainResult result{};
    if (start < 2 || start > geometry_.max_cluster) {
        return result;
    }

    const auto budget = std::min({step_limit, max_chain_steps,
                                  static_cast<std::size_t>(geometry_.cluster_count)});
    std::unordered_set<std::uint32_t> seen;
    auto cluster = start;
    for (;;) {
        if (seen.find(cluster) != seen.end()) {
            result.issue = ChainIssue::cycle;
            return result;
        }
        if (result.clusters.size() >= budget) {
            result.status = ChainStatus::resource_limit;
            result.issue = ChainIssue::resource_limit;
            return result;
        }

        const auto entry = fat_entry(cluster);
        if (entry.error) {
            result.status = ChainStatus::read_failure;
            result.issue = ChainIssue::read_failure;
            result.error = entry.error;
            return result;
        }
        if (entry.entry.differing_copies != 0) {
            ++result.differing_entries;
            if (geometry_.mirrored) {
                result.issue = ChainIssue::mirror_mismatch;
                return result;
            }
        }
        if (entry.entry.state != EntryState::next && entry.entry.state != EntryState::end_of_chain) {
            result.issue = invalid_chain_entry(entry.entry.state);
            return result;
        }
        seen.insert(cluster);
        result.clusters.push_back(cluster);
        if (visit && !visit(cluster)) {
            result.status = ChainStatus::stopped;
            result.issue = ChainIssue::none;
            return result;
        }
        if (entry.entry.state == EntryState::end_of_chain) {
            result.status = ChainStatus::complete;
            result.issue = ChainIssue::none;
            return result;
        }
        cluster = entry.entry.value;
    }
}

const char* chain_issue_text(ChainIssue issue) noexcept {
    switch (issue) {
    case ChainIssue::none: return "none";
    case ChainIssue::invalid_start: return "invalid start cluster";
    case ChainIssue::cycle: return "cycle";
    case ChainIssue::free: return "free cluster";
    case ChainIssue::reserved: return "reserved cluster";
    case ChainIssue::bad: return "bad cluster";
    case ChainIssue::invalid_next: return "invalid next cluster";
    case ChainIssue::mirror_mismatch: return "FAT mirror mismatch";
    case ChainIssue::resource_limit: return "FAT chain limit";
    case ChainIssue::read_failure: return "FAT read failure";
    }
    return "unknown";
}

}  // namespace fat32_recovery::fat32
