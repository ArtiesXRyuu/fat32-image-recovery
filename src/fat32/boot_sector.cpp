#include "internal.hpp"
#include "fat32_recovery/util/endian.hpp"

#include <algorithm>

namespace fat32_recovery::fat32::detail {
namespace {

std::string display_text(const std::uint8_t* bytes, std::size_t length) {
    std::string text;
    text.reserve(length);
    for (std::size_t i = 0; i < length; ++i) {
        text.push_back(bytes[i] >= 0x20 && bytes[i] <= 0x7E ? static_cast<char>(bytes[i]) : '?');
    }
    while (!text.empty() && text.back() == ' ') {
        text.pop_back();
    }
    return text;
}

}  // namespace

Error parse_boot(const std::array<std::uint8_t, boot_bytes>& data, BootSector& boot) {
    const auto word = [&data](std::size_t offset) { return *read_le16(data.data(), data.size(), offset); };
    const auto dword = [&data](std::size_t offset) { return *read_le32(data.data(), data.size(), offset); };

    boot.signature = word(510);
    if (boot.signature != 0xAA55) {
        return {ErrorCode::invalid_signature, "missing FAT boot signature at bytes 510 and 511"};
    }
    boot.jump = {data[0], data[1], data[2]};
    boot.oem = display_text(data.data() + 3, 8);
    if (boot.oem == "EXFAT" &&
        std::all_of(data.begin() + 11, data.begin() + 64,
                    [](std::uint8_t byte) { return byte == 0; })) {
        return {ErrorCode::unsupported_format, "exFAT volumes are outside the supported format"};
    }
    if (!(boot.jump[0] == 0xE9 || (boot.jump[0] == 0xEB && boot.jump[2] == 0x90))) {
        return {ErrorCode::invalid_boot, "invalid FAT boot jump encoding"};
    }

    boot.bytes_per_sector = word(11);
    boot.sectors_per_cluster = data[13];
    boot.reserved_sectors = word(14);
    boot.fat_count = data[16];
    boot.root_entries = word(17);
    boot.total_sectors_16 = word(19);
    boot.media = data[21];
    boot.fat_sectors_16 = word(22);
    boot.sectors_per_track = word(24);
    boot.heads = word(26);
    boot.hidden_sectors = dword(28);
    boot.total_sectors_32 = dword(32);
    boot.fat_sectors_32 = dword(36);
    boot.extended_flags = word(40);
    boot.version = word(42);
    boot.root_cluster = dword(44);
    boot.fsinfo_sector = word(48);
    boot.backup_sector = word(50);
    boot.extended_signature = data[66];
    if (boot.extended_signature == 0x29) {
        boot.volume_id = dword(67);
        boot.volume_label = display_text(data.data() + 71, 11);
        boot.filesystem_text = display_text(data.data() + 82, 8);
    }
    return {};
}

}  // namespace fat32_recovery::fat32::detail
