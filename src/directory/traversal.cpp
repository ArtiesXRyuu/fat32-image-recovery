#include "internal.hpp"
#include "fat32_recovery/util/checked_arithmetic.hpp"

#include <algorithm>
#include <deque>
#include <unordered_set>
#include <utility>

namespace fat32_recovery::directory {
namespace {

struct PendingDirectory {
    std::uint32_t cluster;
    std::size_t depth;
};

struct Scanner {
    const fat32::Volume& volume;
    const Limits limits;
    ScanResult result;
    std::deque<PendingDirectory> pending;
    std::unordered_set<std::uint32_t> visited;
    std::vector<std::uint8_t> bytes;

    bool stop(ScanStatus status, ScanIssue issue, std::uint32_t cluster) {
        result.status = status;
        result.issue = issue;
        result.affected_cluster = cluster;
        return false;
    }

    bool process_entry(Entry entry, const std::uint8_t* slot, std::uint64_t offset,
                       const PendingDirectory& parent, detail::LongName& long_name,
                       bool deleted_long_slots);

    void scan_directory(const PendingDirectory& parent);
};

bool Scanner::process_entry(Entry entry, const std::uint8_t* slot, std::uint64_t offset,
                            const PendingDirectory& parent, detail::LongName& long_name,
                            bool deleted_long_slots) {
    entry.offset = offset;
    entry.parent_cluster = parent.cluster;
    entry.depth = parent.depth;
    const bool regular = entry.type == EntryType::file;
    const bool directory = entry.type == EntryType::directory;
    const bool cluster_valid = volume.cluster_offset(entry.first_cluster).has_value();

    if (long_name.observed()) {
        if (!entry.deleted && (regular || directory)) {
            entry.long_name = long_name.decode(entry.raw_short);
            if (entry.long_name) {
                entry.display_name = *entry.long_name;
            } else {
                detail::warn(entry, Warning::long_name);
            }
        } else {
            ++result.orphan_long_sequences;
        }
    }
    long_name.reset();

    if (entry.type == EntryType::dot) return true;
    if (entry.type == EntryType::volume_label && parent.depth != 0) {
        detail::warn(entry, Warning::volume_label_location);
    }
    if ((directory && !cluster_valid) ||
        (regular && (entry.size != 0 ? !cluster_valid : entry.first_cluster != 0))) {
        detail::warn(entry, Warning::cluster);
    }
    if (directory && entry.size != 0) {
        detail::warn(entry, Warning::directory_size);
    }
    if (regular && entry.deleted) {
        entry.candidate = detail::make_candidate(volume, entry, slot, deleted_long_slots);
    }
    const auto cluster = entry.first_cluster;
    const bool descend = directory && !entry.deleted;
    result.entries.push_back(std::move(entry));
    if (!descend) return true;
    if (!cluster_valid) {
        return stop(ScanStatus::corrupt, ScanIssue::invalid_directory_cluster, cluster);
    }
    if (parent.depth >= limits.depth) {
        return stop(ScanStatus::resource_limit, ScanIssue::depth_limit, cluster);
    }
    pending.push_back({cluster, parent.depth + 1});
    return true;
}

void Scanner::scan_directory(const PendingDirectory& parent) {
    detail::LongName long_name;
    bool deleted_long_slots = false;
    const auto chain = volume.walk_chain(parent.cluster, limits.clusters - visited.size(),
        [&](std::uint32_t cluster) {
            if (!visited.insert(cluster).second) {
                return stop(ScanStatus::corrupt, ScanIssue::cross_link, cluster);
            }
            result.clusters_seen = visited.size();
            const auto offset = volume.cluster_offset(cluster);
            if (!offset) {
                return stop(ScanStatus::corrupt, ScanIssue::invalid_directory_cluster, cluster);
            }
            if (const auto error = volume.read_volume(*offset, bytes.data(), bytes.size())) {
                result.read_error = error;
                return stop(ScanStatus::read_failure, ScanIssue::cluster_read, cluster);
            }
            for (std::size_t index = 0; index < bytes.size(); index += detail::slot_size) {
                if (result.slots_seen >= limits.slots) {
                    return stop(ScanStatus::resource_limit, ScanIssue::slot_limit, cluster);
                }
                const auto entry_offset = checked_add(*offset, index);
                if (!entry_offset || bytes.size() - index < detail::slot_size) {
                    return stop(ScanStatus::corrupt, ScanIssue::partial_entry, cluster);
                }
                ++result.slots_seen;
                const auto* slot = bytes.data() + index;
                auto entry = parse_entry(slot, detail::slot_size);
                if (entry.type == EntryType::end) return false;
                if (entry.type == EntryType::long_slot) {
                    if (entry.deleted) {
                        if (long_name.observed()) ++result.orphan_long_sequences;
                        long_name.reset();
                        deleted_long_slots = true;
                    } else {
                        deleted_long_slots = false;
                        if (long_name.push(slot)) ++result.orphan_long_sequences;
                    }
                    continue;
                }
                if (!process_entry(std::move(entry), slot, entry_offset.value, parent,
                                   long_name, deleted_long_slots)) {
                    return false;
                }
                deleted_long_slots = false;
            }
            return true;
        });

    if (long_name.observed()) ++result.orphan_long_sequences;
    result.differing_inactive_entries += !volume.geometry().mirrored ? chain.differing_entries : 0;
    if (result.status != ScanStatus::complete) return;
    switch (chain.status) {
    case fat32::ChainStatus::complete:
    case fat32::ChainStatus::stopped: return;
    case fat32::ChainStatus::resource_limit:
        stop(ScanStatus::resource_limit, ScanIssue::cluster_limit, parent.cluster);
        return;
    case fat32::ChainStatus::corrupt:
        result.chain_issue = chain.issue;
        stop(ScanStatus::corrupt, ScanIssue::chain_failure, parent.cluster);
        return;
    case fat32::ChainStatus::read_failure:
        result.read_error = chain.error;
        result.chain_issue = chain.issue;
        stop(ScanStatus::read_failure, ScanIssue::chain_failure, parent.cluster);
        return;
    }
}

}  // namespace

ScanResult scan(const fat32::Volume& volume, Limits limits) {
    limits.depth = std::min(limits.depth, Limits::max_depth);
    limits.slots = std::min(limits.slots, Limits::max_slots);
    limits.clusters = std::min(limits.clusters, Limits::max_clusters);
    Scanner scanner{volume, limits, {}, {}, {},
                    std::vector<std::uint8_t>(static_cast<std::size_t>(volume.geometry().cluster_bytes))};
    scanner.pending.push_back({volume.boot().root_cluster, 0});
    while (!scanner.pending.empty() && scanner.result.status == ScanStatus::complete) {
        const auto directory = scanner.pending.front();
        scanner.pending.pop_front();
        scanner.scan_directory(directory);
    }
    return std::move(scanner.result);
}

const char* issue_text(ScanIssue issue) noexcept {
    switch (issue) {
    case ScanIssue::none: return "none";
    case ScanIssue::depth_limit: return "directory depth limit";
    case ScanIssue::slot_limit: return "directory entry slot limit";
    case ScanIssue::cluster_limit: return "directory cluster limit";
    case ScanIssue::cross_link: return "repeated directory cluster or cross-link";
    case ScanIssue::invalid_directory_cluster: return "invalid active directory cluster";
    case ScanIssue::chain_failure: return "invalid or unreadable directory FAT chain";
    case ScanIssue::cluster_read: return "directory cluster read failed";
    case ScanIssue::partial_entry: return "partial or out-of-range directory entry";
    }
    return "unknown";
}

}  // namespace fat32_recovery::directory
