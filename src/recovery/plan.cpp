#include "internal.hpp"
#include "fat32_recovery/directory/analysis.hpp"
#include "fat32_recovery/util/checked_arithmetic.hpp"

#include <array>
#include <unordered_set>

namespace fat32_recovery::recovery {
namespace {

using directory::Entry;
using directory::EntryType;

std::uint64_t required_clusters(std::uint64_t bytes, std::uint64_t cluster_bytes) noexcept {
    return bytes / cluster_bytes + (bytes % cluster_bytes != 0 ? 1U : 0U);
}

bool contains(const Plan& plan, std::uint32_t cluster) noexcept {
    return plan.cluster_count != 0 && cluster >= plan.first_cluster && cluster <= plan.last_cluster;
}

Failure verify_active(const fat32::Volume& volume, const directory::ScanResult& scanned,
                      const Plan& plan) {
    std::unordered_set<std::uint32_t> occupied;
    const auto inspect = [&](std::uint32_t first, std::uint64_t expected_count) -> Failure {
        bool conflict = false;
        const auto chain = volume.walk_chain(first, fat32::Volume::max_chain_steps - occupied.size(),
            [&](std::uint32_t cluster) {
                conflict = contains(plan, cluster) || !occupied.insert(cluster).second;
                return !conflict;
            });
        if (conflict) return {Status::conflicting_extent, "active cluster overlap or cross-link"};
        if (chain.status == fat32::ChainStatus::resource_limit) {
            return {Status::resource_limit, "active allocation scan reached its cluster limit"};
        }
        if (chain.status == fat32::ChainStatus::read_failure) {
            return {Status::read_failure, "cannot read active FAT chain", chain.error.reader_error.native};
        }
        if (chain.status != fat32::ChainStatus::complete ||
            (expected_count != 0 && chain.clusters.size() != expected_count)) {
            return {Status::conflicting_extent, "corrupted or inconsistent active allocation"};
        }
        return {};
    };

    if (const auto error = inspect(volume.boot().root_cluster, 0)) return error;
    for (const auto& entry : scanned.entries) {
        if (entry.deleted || entry.type == EntryType::volume_label) continue;
        if (entry.type == EntryType::malformed) {
            return {Status::conflicting_extent, "malformed active entry obscures allocation"};
        }
        if (entry.type == EntryType::directory) {
            if (entry.has_warning(directory::Warning::directory_size)) {
                return {Status::conflicting_extent, "active directory has inconsistent metadata"};
            }
            if (const auto error = inspect(entry.first_cluster, 0)) return error;
        } else if (entry.type == EntryType::file) {
            if (entry.has_warning(directory::Warning::cluster)) {
                return {Status::conflicting_extent, "active file has an invalid or inconsistent start"};
            }
            if (entry.size != 0) {
                const auto count = required_clusters(entry.size, volume.geometry().cluster_bytes);
                if (const auto error = inspect(entry.first_cluster, count)) return error;
            }
        }
    }
    return {};
}

Failure validate_slot(const fat32::Volume& volume, const Entry& entry, std::string_view id) {
    std::array<std::uint8_t, 32> bytes{};
    const auto& g = volume.geometry();
    if (entry.offset < g.data_offset || (entry.offset - g.data_offset) % bytes.size() != 0 ||
        !range_within(entry.offset, bytes.size(), g.volume_bytes)) {
        return {Status::invalid_candidate, "directory slot is outside the data region"};
    }
    if (const auto error = volume.read_volume(entry.offset, bytes.data(), bytes.size())) {
        return {Status::read_failure, "cannot reread candidate slot", error.reader_error.native};
    }
    constexpr char hex[] = "0123456789abcdef";
    const auto raw = id.substr(id.size() - 2 * bytes.size());
    for (std::size_t i = 0; i < bytes.size(); ++i) {
        if (raw[2 * i] != hex[bytes[i] >> 4U] || raw[2 * i + 1] != hex[bytes[i] & 15U]) {
            return {Status::input_changed, "candidate slot changed during validation"};
        }
    }
    return {};
}

}  // namespace

Failure detail::make_plan(const fat32::Volume& volume, std::string_view id, Plan& plan) {
    if (!valid_candidate_id(id)) return {Status::invalid_candidate, "invalid candidate identifier"};
    const auto scanned = directory::scan(volume);
    switch (scanned.status) {
    case directory::ScanStatus::complete: break;
    case directory::ScanStatus::resource_limit:
        return {Status::resource_limit, directory::issue_text(scanned.issue)};
    case directory::ScanStatus::read_failure:
        return {Status::read_failure, directory::issue_text(scanned.issue), scanned.read_error.reader_error.native};
    case directory::ScanStatus::corrupt:
        return {Status::conflicting_extent, directory::issue_text(scanned.issue)};
    }

    const Entry* selected = nullptr;
    for (const auto& entry : scanned.entries) {
        if (!entry.candidate || entry.candidate->id != id) continue;
        if (selected) return {Status::ambiguous_candidate, "candidate identifier occurs more than once"};
        selected = &entry;
    }
    if (!selected) return {Status::candidate_not_found, "candidate identifier is absent from the current image"};
    const auto& entry = *selected;
    if (!entry.deleted || entry.type != EntryType::file || !entry.candidate->metadata_valid) {
        return {Status::invalid_candidate, "deleted file metadata is inconsistent"};
    }
    if (const auto error = validate_slot(volume, entry, id)) return error;
    const auto& geometry = volume.geometry();
    plan = {std::string(id), entry.offset, entry.size, entry.first_cluster, 0, 0, 0, 0,
            geometry.selected_fat, false, scanned.differing_inactive_entries != 0, {}};
    const auto count = required_clusters(entry.size, geometry.cluster_bytes);
    if (count > 0) {
        const auto last = checked_add(entry.first_cluster, count - 1);
        const auto offset = volume.cluster_offset(entry.first_cluster);
        if (!last || !offset || last.value > geometry.max_cluster ||
            !range_within(*offset, entry.size, geometry.volume_bytes)) {
            return {Status::invalid_candidate, "contiguous extent exceeds the validated data region"};
        }
        if (count > fat32::Volume::max_chain_steps) {
            return {Status::resource_limit, "candidate exceeds the 65,536 cluster recovery limit"};
        }
        plan.cluster_count = static_cast<std::uint32_t>(count);
        plan.last_cluster = static_cast<std::uint32_t>(last.value);
        plan.first_byte = *offset;
        plan.end_byte = checked_add(*offset, entry.size).value;
    }

    if (const auto error = verify_active(volume, scanned, plan)) return error;
    if (count != 0) {
        for (const auto& other : scanned.entries) {
            if (&other == selected || !other.candidate || other.first_cluster < 2 ||
                other.first_cluster > plan.last_cluster) continue;
            const auto other_count = required_clusters(other.size, geometry.cluster_bytes);
            const auto other_last = checked_add(other.first_cluster, other_count ? other_count - 1 : 0);
            if (!other_last || other_last.value >= plan.first_cluster) {
                return {Status::ambiguous_candidate, "another deleted candidate overlaps the inferred extent"};
            }
        }
        for (auto cluster = plan.first_cluster; cluster <= plan.last_cluster; ++cluster) {
            const auto observation = volume.fat_entry(cluster);
            if (observation.error) {
                return {Status::read_failure, observation.error.message, observation.error.reader_error.native};
            }
            if (geometry.mirrored && observation.entry.differing_copies != 0) {
                return {Status::ineligible_allocation, "mirrored FAT entries disagree in the recovery extent"};
            }
            if (observation.entry.state != fat32::EntryState::free) {
                return {Status::ineligible_allocation, "a cluster in the recovery extent is not free"};
            }
            plan.inactive_fats_differ |= observation.entry.differing_copies != 0;
        }
    }
    plan.allocation_verified = true;
    plan.warnings.emplace_back(
        "Exported bytes cannot establish original content. Fragmentation and overwrite may be undetectable.");
    if (plan.inactive_fats_differ) {
        plan.warnings.emplace_back("Inactive FAT copies differ. The active FAT was used.");
    }
    return {};
}

}  // namespace fat32_recovery::recovery
