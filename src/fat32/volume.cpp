#include "internal.hpp"
#include "fat32_recovery/util/checked_arithmetic.hpp"

#include <utility>

namespace fat32_recovery::fat32 {

Volume::Volume(ImageReader reader, BootSector boot, Geometry geometry) noexcept
    : reader_{std::move(reader)}, boot_{std::move(boot)}, geometry_{std::move(geometry)} {}

VolumeResult Volume::open(ImageReader reader) {
    std::array<std::uint8_t, detail::boot_bytes> primary{};
    if (reader.size() < primary.size()) {
        return {std::nullopt, {ErrorCode::truncated_boot, "image contains fewer than 512 boot bytes"}};
    }
    if (const auto error = reader.read_exact(0, primary.data(), primary.size())) {
        return {std::nullopt, {ErrorCode::read_failure, "cannot read the primary boot sector", error}};
    }
    BootSector boot{};
    if (const auto error = detail::parse_boot(primary, boot)) {
        return {std::nullopt, error};
    }
    Geometry geometry{};
    if (const auto error = detail::validate_geometry(boot, reader.size(), geometry)) {
        return {std::nullopt, error};
    }

    Volume volume{std::move(reader), std::move(boot), std::move(geometry)};
    const auto root = volume.cluster_offset(volume.boot_.root_cluster);
    if (!root) {
        return {std::nullopt, {ErrorCode::invalid_root, "root cluster exceeds the volume boundary"}};
    }
    volume.geometry_.root_offset = *root;
    const auto header_zero = volume.inspect_entry(0);
    if (header_zero.error) {
        return {std::nullopt, header_zero.error};
    }
    const auto header_one = volume.inspect_entry(1);
    if (header_one.error) {
        return {std::nullopt, header_one.error};
    }
    const auto expected_media_entry = 0x0FFFFF00U | volume.boot_.media;
    constexpr std::uint32_t header_one_mask = 0x03FFFFFF;
    if (header_zero.entry.value != expected_media_entry ||
        (header_one.entry.value & header_one_mask) != header_one_mask) {
        return {std::nullopt, {ErrorCode::invalid_fat_header, "invalid reserved entries in selected FAT"}};
    }
    if ((header_one.entry.value & 0x08000000) == 0) {
        volume.warnings_.emplace_back("selected FAT indicates an unclean shutdown");
    }
    if ((header_one.entry.value & 0x04000000) == 0) {
        volume.warnings_.emplace_back("selected FAT indicates recorded disk I/O errors");
    }
    const auto root_entry = volume.fat_entry(volume.boot_.root_cluster);
    if (root_entry.error) {
        return {std::nullopt, root_entry.error};
    }
    if (header_zero.entry.differing_copies || header_one.entry.differing_copies ||
        root_entry.entry.differing_copies) {
        volume.warnings_.emplace_back(volume.geometry_.mirrored
            ? "mirrored FAT copies differ in the observed entries (FAT[0], FAT[1] or root)"
            : "inactive FAT copies differ in the observed entries; this can be normal");
    }
    if (root_entry.entry.state != EntryState::next && root_entry.entry.state != EntryState::end_of_chain) {
        volume.warnings_.emplace_back("root cluster FAT entry does not describe an allocated chain");
    }
    if (volume.geometry_.trailing_bytes != 0) {
        volume.warnings_.emplace_back("image contains bytes beyond the declared volume");
    }
    if ((volume.boot_.extended_flags & 0xFF70) != 0) {
        volume.warnings_.emplace_back("reserved extended FAT flag bits are nonzero");
    }
    volume.inspect_auxiliary(primary);
    return {std::move(volume), {}};
}

std::optional<std::uint64_t> Volume::cluster_sector(std::uint32_t cluster) const noexcept {
    if (cluster < 2 || cluster > geometry_.max_cluster) {
        return std::nullopt;
    }
    const auto relative = checked_multiply(cluster - 2, boot_.sectors_per_cluster);
    if (!relative) {
        return std::nullopt;
    }
    const auto sector = checked_add(geometry_.first_data_sector, relative.value);
    if (!sector || !range_within(sector.value, boot_.sectors_per_cluster, geometry_.total_sectors)) {
        return std::nullopt;
    }
    return sector.value;
}

std::optional<std::uint64_t> Volume::cluster_offset(std::uint32_t cluster) const noexcept {
    const auto sector = cluster_sector(cluster);
    if (!sector) {
        return std::nullopt;
    }
    const auto offset = checked_multiply(*sector, boot_.bytes_per_sector);
    if (!offset || !range_within(offset.value, geometry_.cluster_bytes, geometry_.volume_bytes)) {
        return std::nullopt;
    }
    return offset.value;
}

Error Volume::read_volume(std::uint64_t offset, std::uint8_t* buffer, std::size_t length) const noexcept {
    const auto size = checked_integer_cast<std::uint64_t>(length);
    if (!size) {
        return {ErrorCode::arithmetic_overflow, "read size is not representable"};
    }
    if (!range_within(offset, size.value, geometry_.volume_bytes)) {
        return {ErrorCode::volume_out_of_bounds, "read lies outside the declared volume"};
    }
    if (const auto error = reader_.read_exact(offset, buffer, length)) {
        return {ErrorCode::read_failure, "cannot read the requested volume bytes", error};
    }
    return {};
}

}  // namespace fat32_recovery::fat32
