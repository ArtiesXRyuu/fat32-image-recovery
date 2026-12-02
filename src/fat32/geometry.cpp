#include "internal.hpp"
#include "fat32_recovery/util/checked_arithmetic.hpp"

namespace fat32_recovery::fat32::detail {

Error validate_geometry(const BootSector& boot, std::uint64_t image_size, Geometry& g) {
    const std::uint64_t bps = boot.bytes_per_sector;
    const std::uint64_t spc = boot.sectors_per_cluster;
    if (bps != 512 && bps != 1024 && bps != 2048 && bps != 4096) {
        return {ErrorCode::invalid_bpb, "invalid bytes per sector"};
    }
    if (spc == 0 || spc > 128 || (spc & (spc - 1)) != 0) {
        return {ErrorCode::invalid_bpb, "invalid sectors per cluster"};
    }
    if (boot.reserved_sectors == 0 || boot.fat_count == 0) {
        return {ErrorCode::invalid_bpb, "reserved sector and FAT counts must be positive"};
    }
    if (boot.total_sectors_16 != 0 && boot.total_sectors_32 != 0) {
        return {ErrorCode::invalid_bpb, "both total sector fields are nonzero"};
    }
    if (boot.media != 0xF0 && boot.media < 0xF8) {
        return {ErrorCode::invalid_bpb, "invalid media descriptor"};
    }

    const std::uint64_t total = boot.total_sectors_16 != 0
        ? boot.total_sectors_16 : boot.total_sectors_32;
    const std::uint64_t fat_sectors = boot.fat_sectors_16 != 0
        ? boot.fat_sectors_16 : boot.fat_sectors_32;
    if (total == 0 || fat_sectors == 0) {
        return {ErrorCode::invalid_bpb, "total sector count and FAT size must be positive"};
    }
    const auto fat_region = checked_multiply(boot.fat_count, fat_sectors);
    const auto root_bytes = checked_multiply(boot.root_entries, 32);
    if (!fat_region || !root_bytes) {
        return {ErrorCode::arithmetic_overflow, "volume region multiplication overflow"};
    }
    const auto root_rounded = checked_add(root_bytes.value, bps - 1);
    const auto reserved_and_fats = checked_add(boot.reserved_sectors, fat_region.value);
    if (!root_rounded || !reserved_and_fats) {
        return {ErrorCode::arithmetic_overflow, "volume region addition overflow"};
    }
    const auto first_data = checked_add(reserved_and_fats.value, root_rounded.value / bps);
    if (!first_data) {
        return {ErrorCode::arithmetic_overflow, "first data sector overflow"};
    }
    if (first_data.value >= total) {
        return {ErrorCode::invalid_geometry, "volume regions leave no data sectors"};
    }

    const auto clusters = (total - first_data.value) / spc;
    if (clusters < 65525) {
        return {ErrorCode::unsupported_format, clusters < 4085
            ? "cluster count identifies FAT12" : "cluster count identifies FAT16"};
    }
    if (boot.root_entries != 0 || boot.fat_sectors_16 != 0 ||
        boot.total_sectors_16 != 0 || boot.fat_sectors_32 == 0) {
        return {ErrorCode::invalid_bpb, "FAT32 requires zero legacy root, FAT size and sector fields"};
    }
    if (boot.version != 0) {
        return {ErrorCode::unsupported_version, "only FAT32 version 0.0 is supported"};
    }
    const auto max_cluster = checked_add(clusters, 1);
    if (!max_cluster || max_cluster.value >= first_reserved) {
        return {ErrorCode::unsupported_geometry, "cluster numbers would overlap reserved FAT markers"};
    }
    const auto cluster_size = checked_multiply(bps, spc);
    if (!cluster_size) {
        return {ErrorCode::arithmetic_overflow, "cluster size overflow"};
    }
    if (cluster_size.value > 32768 || boot.fat_count > 16) {
        return {ErrorCode::unsupported_geometry, "support is limited to 32 KiB clusters and 16 FATs"};
    }
    if (boot.root_cluster < 2 || boot.root_cluster > max_cluster.value) {
        return {ErrorCode::invalid_root, "root cluster falls outside the data cluster range"};
    }

    g.mirrored = (boot.extended_flags & 0x0080) == 0;
    g.selected_fat = g.mirrored ? 0 : static_cast<std::uint8_t>(boot.extended_flags & 0x000F);
    if (g.selected_fat >= boot.fat_count) {
        return {ErrorCode::invalid_active_fat, "active FAT index falls outside the FAT count"};
    }

    const auto volume_size = checked_multiply(total, bps);
    const auto reserved_size = checked_multiply(boot.reserved_sectors, bps);
    const auto fat_size = checked_multiply(fat_sectors, bps);
    const auto data_offset = checked_multiply(first_data.value, bps);
    const auto required_entries = checked_add(clusters, 2);
    if (!volume_size || !reserved_size || !fat_size || !data_offset || !required_entries) {
        return {ErrorCode::arithmetic_overflow, "volume size or FAT capacity overflow"};
    }
    if (fat_size.value / 4 < required_entries.value) {
        return {ErrorCode::insufficient_fat, "FAT lacks space for data and reserved entries"};
    }
    if (volume_size.value > image_size) {
        return {ErrorCode::volume_out_of_bounds, "declared FAT32 volume exceeds the image size"};
    }

    g.fat_offsets.reserve(boot.fat_count);
    auto offset = reserved_size.value;
    for (unsigned copy = 0; copy < boot.fat_count; ++copy) {
        if (!range_within(offset, fat_size.value, data_offset.value)) {
            return {ErrorCode::invalid_geometry, "FAT overlaps the data region"};
        }
        g.fat_offsets.push_back(offset);
        offset = checked_add(offset, fat_size.value).value;
    }
    g.total_sectors = total;
    g.volume_bytes = volume_size.value;
    g.trailing_bytes = image_size - g.volume_bytes;
    g.reserved_bytes = reserved_size.value;
    g.fat_bytes = fat_size.value;
    g.first_data_sector = first_data.value;
    g.data_offset = data_offset.value;
    g.cluster_bytes = cluster_size.value;
    g.cluster_count = static_cast<std::uint32_t>(clusters);
    g.max_cluster = static_cast<std::uint32_t>(max_cluster.value);
    return {};
}

}  // namespace fat32_recovery::fat32::detail
