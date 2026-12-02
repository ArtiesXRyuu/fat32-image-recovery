#pragma once

#include "fat32_recovery/io/image_reader.hpp"

#include <array>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace fat32_recovery::fat32 {

enum class ErrorCode {
    none, truncated_boot, invalid_signature, invalid_boot, invalid_bpb, unsupported_format,
    unsupported_geometry, unsupported_version, arithmetic_overflow, invalid_geometry,
    volume_out_of_bounds, insufficient_fat, invalid_root, invalid_active_fat,
    invalid_fat_header, invalid_cluster, read_failure
};

struct Error {
    ErrorCode code{ErrorCode::none};
    const char* message{""};
    ReaderError reader_error{};
    explicit operator bool() const noexcept { return code != ErrorCode::none; }
};

struct BootSector {
    std::array<std::uint8_t, 3> jump{};
    std::string oem;
    std::uint16_t bytes_per_sector{};
    std::uint8_t sectors_per_cluster{};
    std::uint16_t reserved_sectors{};
    std::uint8_t fat_count{};
    std::uint16_t root_entries{};
    std::uint16_t total_sectors_16{};
    std::uint8_t media{};
    std::uint16_t fat_sectors_16{};
    std::uint16_t sectors_per_track{};
    std::uint16_t heads{};
    std::uint32_t hidden_sectors{};
    std::uint32_t total_sectors_32{};
    std::uint32_t fat_sectors_32{};
    std::uint16_t extended_flags{};
    std::uint16_t version{};
    std::uint32_t root_cluster{};
    std::uint16_t fsinfo_sector{};
    std::uint16_t backup_sector{};
    std::uint8_t extended_signature{};
    std::optional<std::uint32_t> volume_id;
    std::optional<std::string> volume_label;
    std::optional<std::string> filesystem_text;
    std::uint16_t signature{};
};

struct Geometry {
    std::uint64_t total_sectors{};
    std::uint64_t volume_bytes{};
    std::uint64_t trailing_bytes{};
    std::uint64_t reserved_offset{};
    std::uint64_t reserved_bytes{};
    std::uint64_t fat_bytes{};
    std::vector<std::uint64_t> fat_offsets;
    std::uint64_t first_data_sector{};
    std::uint64_t data_offset{};
    std::uint64_t cluster_bytes{};
    std::uint32_t cluster_count{};
    std::uint32_t max_cluster{};
    std::uint64_t root_offset{};
    bool mirrored{};
    std::uint8_t selected_fat{};
};

enum class AuxiliaryStatus { absent, valid, invalid_location, unreadable, invalid, inconsistent };

struct FsInfo {
    AuxiliaryStatus status{AuxiliaryStatus::absent};
    std::optional<std::uint32_t> free_count;
    std::optional<std::uint32_t> next_free;
};

enum class EntryState { free, next, reserved, bad, end_of_chain, invalid };

struct FatEntry {
    std::uint32_t raw{};
    std::uint32_t value{};
    EntryState state{EntryState::invalid};
    unsigned differing_copies{};
};

struct EntryResult {
    FatEntry entry;
    Error error;
};

enum class ChainStatus { complete, stopped, corrupt, resource_limit, read_failure };
enum class ChainIssue { none, invalid_start, cycle, free, reserved, bad, invalid_next,
                        mirror_mismatch, resource_limit, read_failure };

struct ChainResult {
    ChainStatus status{ChainStatus::corrupt};
    ChainIssue issue{ChainIssue::invalid_start};
    std::vector<std::uint32_t> clusters;
    std::size_t differing_entries{};
    Error error;
};

struct VolumeResult;

class Volume {
public:
    static constexpr std::size_t max_chain_steps = 65536;

    static VolumeResult open(ImageReader reader);
    [[nodiscard]] const BootSector& boot() const noexcept { return boot_; }
    [[nodiscard]] const Geometry& geometry() const noexcept { return geometry_; }
    [[nodiscard]] std::uint64_t image_size() const noexcept { return reader_.size(); }
    [[nodiscard]] ImageSnapshot image_snapshot() const noexcept { return reader_.snapshot(); }
    [[nodiscard]] const FsInfo& fsinfo() const noexcept { return fsinfo_; }
    [[nodiscard]] AuxiliaryStatus backup_status() const noexcept { return backup_status_; }
    [[nodiscard]] const std::vector<std::string>& warnings() const noexcept { return warnings_; }

    [[nodiscard]] std::optional<std::uint64_t> cluster_sector(std::uint32_t cluster) const noexcept;
    [[nodiscard]] std::optional<std::uint64_t> cluster_offset(std::uint32_t cluster) const noexcept;
    [[nodiscard]] Error read_volume(std::uint64_t offset, std::uint8_t* buffer,
                                    std::size_t length) const noexcept;
    [[nodiscard]] EntryResult fat_entry(std::uint32_t cluster) const noexcept;
    [[nodiscard]] ChainResult walk_chain(std::uint32_t start,
                                         std::size_t step_limit = max_chain_steps,
                                         const std::function<bool(std::uint32_t)>& visit = {}) const;

private:
    Volume(ImageReader reader, BootSector boot, Geometry geometry) noexcept;
    [[nodiscard]] EntryResult inspect_entry(std::uint32_t index) const noexcept;
    void inspect_auxiliary(const std::array<std::uint8_t, 512>& primary);

    ImageReader reader_;
    BootSector boot_;
    Geometry geometry_;
    FsInfo fsinfo_;
    AuxiliaryStatus backup_status_{AuxiliaryStatus::absent};
    std::vector<std::string> warnings_;
};

struct VolumeResult {
    std::optional<Volume> volume;
    Error error;
};

const char* status_text(AuxiliaryStatus status) noexcept;
const char* chain_issue_text(ChainIssue issue) noexcept;

}  // namespace fat32_recovery::fat32
