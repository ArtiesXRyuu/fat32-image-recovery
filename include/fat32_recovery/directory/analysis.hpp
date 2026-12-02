#pragma once

#include "fat32_recovery/fat32/volume.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace fat32_recovery::directory {

enum class EntryType { file, directory, volume_label, malformed, end, long_slot, dot };
enum class Warning : unsigned {
    attributes = 1, short_name = 2, nt_flags = 4, timestamp = 8, cluster = 16,
    directory_size = 32, long_name = 64, volume_label_location = 128
};

struct Date {
    unsigned year{}, month{}, day{};
};

struct Timestamp {
    Date date;
    unsigned hour{}, minute{}, second{}, hundredths{};
};

enum class Allocation { none, invalid_cluster, free, allocated, reserved, bad,
                        invalid_reference, mirror_conflict, unreadable };

struct Candidate {
    std::string id;
    Allocation allocation{Allocation::none};
    bool metadata_valid{};
    bool deleted_long_slots_seen{};
    bool fat_copies_differ{};
};

struct Entry {
    EntryType type{EntryType::malformed};
    std::array<std::uint8_t, 11> raw_short{};
    std::string short_name;
    std::optional<std::string> long_name;
    std::string display_name;
    std::uint8_t attributes{};
    std::uint8_t nt_flags{};
    std::uint8_t creation_fine{};
    std::uint16_t cluster_high{};
    std::uint16_t cluster_low{};
    std::uint32_t first_cluster{};
    std::uint32_t size{};
    std::optional<Timestamp> created;
    std::optional<Timestamp> modified;
    std::optional<Date> accessed;
    std::uint64_t offset{};
    std::uint32_t parent_cluster{};
    std::size_t depth{};
    bool deleted{};
    unsigned warnings{};
    std::optional<Candidate> candidate;

    [[nodiscard]] bool has_warning(Warning warning) const noexcept {
        return (warnings & static_cast<unsigned>(warning)) != 0;
    }
};

struct Limits {
    // Caller limits can only reduce these hard ceilings.
    static constexpr std::size_t max_depth = 64;
    static constexpr std::size_t max_slots = 16384;
    static constexpr std::size_t max_clusters = fat32::Volume::max_chain_steps;
    std::size_t depth{max_depth};
    std::size_t slots{max_slots};
    std::size_t clusters{max_clusters};
};

enum class ScanStatus { complete, corrupt, read_failure, resource_limit };
enum class ScanIssue { none, depth_limit, slot_limit, cluster_limit, cross_link,
                       invalid_directory_cluster, chain_failure, cluster_read, partial_entry };

struct ScanResult {
    ScanStatus status{ScanStatus::complete};
    ScanIssue issue{ScanIssue::none};
    std::uint32_t affected_cluster{};
    fat32::ChainIssue chain_issue{fat32::ChainIssue::none};
    fat32::Error read_error{};
    std::size_t slots_seen{};
    std::size_t clusters_seen{};
    std::size_t orphan_long_sequences{};
    std::size_t differing_inactive_entries{};
    std::vector<Entry> entries;
};

[[nodiscard]] Entry parse_entry(const std::uint8_t* bytes, std::size_t size);
[[nodiscard]] ScanResult scan(const fat32::Volume& volume, Limits limits = {});
const char* issue_text(ScanIssue issue) noexcept;
const char* allocation_text(Allocation allocation) noexcept;

}  // namespace fat32_recovery::directory
