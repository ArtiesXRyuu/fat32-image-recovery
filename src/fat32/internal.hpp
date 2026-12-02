#pragma once

#include "fat32_recovery/fat32/volume.hpp"

namespace fat32_recovery::fat32::detail {

constexpr std::size_t boot_bytes = 512;
constexpr std::uint32_t fat_mask = 0x0FFFFFFF;
constexpr std::uint32_t first_reserved = 0x0FFFFFF0;
constexpr std::uint32_t bad_cluster = 0x0FFFFFF7;
constexpr std::uint32_t first_eoc = 0x0FFFFFF8;

EntryState entry_state(std::uint32_t raw, std::uint32_t max_cluster) noexcept;
Error parse_boot(const std::array<std::uint8_t, boot_bytes>& data, BootSector& boot);
Error validate_geometry(const BootSector& boot, std::uint64_t image_size, Geometry& geometry);

}  // namespace fat32_recovery::fat32::detail
