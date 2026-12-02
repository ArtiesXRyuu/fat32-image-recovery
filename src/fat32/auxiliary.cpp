#include "internal.hpp"
#include "fat32_recovery/util/checked_arithmetic.hpp"
#include "fat32_recovery/util/endian.hpp"

#include <algorithm>

namespace fat32_recovery::fat32 {

const char* status_text(AuxiliaryStatus status) noexcept {
    switch (status) {
    case AuxiliaryStatus::absent: return "absent";
    case AuxiliaryStatus::valid: return "valid";
    case AuxiliaryStatus::invalid_location: return "invalid location";
    case AuxiliaryStatus::unreadable: return "unreadable";
    case AuxiliaryStatus::invalid: return "invalid";
    case AuxiliaryStatus::inconsistent: return "inconsistent";
    }
    return "unknown";
}

void Volume::inspect_auxiliary(const std::array<std::uint8_t, detail::boot_bytes>& primary) {
    std::array<std::uint8_t, detail::boot_bytes> data{};
    const auto read_reserved = [&](std::uint16_t sector) {
        const auto offset = checked_multiply(sector, boot_.bytes_per_sector);
        if (sector == 0 || sector >= boot_.reserved_sectors || !offset ||
            !range_within(offset.value, boot_.bytes_per_sector, geometry_.reserved_bytes)) {
            return AuxiliaryStatus::invalid_location;
        }
        return read_volume(offset.value, data.data(), data.size())
            ? AuxiliaryStatus::unreadable : AuxiliaryStatus::valid;
    };

    if (boot_.fsinfo_sector != 0 && boot_.fsinfo_sector != 0xFFFF) {
        fsinfo_.status = read_reserved(boot_.fsinfo_sector);
        if (fsinfo_.status == AuxiliaryStatus::valid) {
            const auto value = [&](std::size_t offset) {
                return *read_le32(data.data(), data.size(), offset);
            };
            if (value(0) != 0x41615252 || value(484) != 0x61417272 || value(508) != 0xAA550000) {
                fsinfo_.status = AuxiliaryStatus::invalid;
            } else {
                const auto count = value(488);
                const auto next = value(492);
                if (count != 0xFFFFFFFF) {
                    if (count <= geometry_.cluster_count) fsinfo_.free_count = count;
                    else fsinfo_.status = AuxiliaryStatus::inconsistent;
                }
                if (next != 0xFFFFFFFF) {
                    if (next >= 2 && next <= geometry_.max_cluster) fsinfo_.next_free = next;
                    else fsinfo_.status = AuxiliaryStatus::inconsistent;
                }
            }
        }
        if (fsinfo_.status != AuxiliaryStatus::valid) {
            warnings_.emplace_back(std::string{"FSInfo: "} + status_text(fsinfo_.status));
        }
    }

    if (boot_.backup_sector == 0) {
        return;
    }
    backup_status_ = boot_.backup_sector == boot_.fsinfo_sector
        ? AuxiliaryStatus::invalid_location : read_reserved(boot_.backup_sector);
    if (backup_status_ == AuxiliaryStatus::valid) {
        BootSector backup{};
        if (detail::parse_boot(data, backup)) {
            backup_status_ = AuxiliaryStatus::invalid;
        } else {
            const bool bpb_match = std::equal(primary.begin() + 11, primary.begin() + 52,
                                              data.begin() + 11);
            const bool extended_match = boot_.extended_signature == backup.extended_signature &&
                (boot_.extended_signature != 0x29 || std::equal(primary.begin() + 67,
                    primary.begin() + 90, data.begin() + 67));
            if (!bpb_match || !extended_match) {
                backup_status_ = AuxiliaryStatus::inconsistent;
            }
        }
    }
    if (backup_status_ != AuxiliaryStatus::valid) {
        warnings_.emplace_back(std::string{"backup boot sector: "} + status_text(backup_status_));
    } else if (boot_.backup_sector != 6 || boot_.reserved_sectors - boot_.backup_sector < 3) {
        warnings_.emplace_back("backup boot record location differs from the recommended reserved layout");
    }
}

}  // namespace fat32_recovery::fat32
