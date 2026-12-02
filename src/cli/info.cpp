#include "info.hpp"
#include "fat32_recovery/fat32/volume.hpp"

#include <ostream>
#include <utility>

namespace fat32_recovery {

const char* reader_error_text(ReaderErrc error) noexcept {
    switch (error) {
    case ReaderErrc::file_not_found: return "file not found";
    case ReaderErrc::permission_denied: return "permission denied";
    case ReaderErrc::unsupported_file_type: return "unsupported file type or redirection";
    case ReaderErrc::invalid_path: return "invalid path";
    case ReaderErrc::invalid_offset: return "invalid read offset";
    case ReaderErrc::out_of_bounds: return "read outside image bounds";
    case ReaderErrc::invalid_buffer_size: return "invalid read buffer size";
    case ReaderErrc::integer_overflow: return "integer overflow";
    case ReaderErrc::short_read: return "short read";
    default: return "I/O failure";
    }
}

int show_info(const std::filesystem::path& path, std::ostream& output, std::ostream& errors) {
    auto opened = ImageReader::open(path);
    if (!opened) {
        errors << "error: cannot open image: " << reader_error_text(opened.error.code) << '\n';
        return 1;
    }
    const auto result = fat32::Volume::open(std::move(*opened.reader));
    if (!result.volume) {
        errors << "error: " << result.error.message;
        if (result.error.reader_error) {
            errors << ": " << reader_error_text(result.error.reader_error.code);
        }
        errors << '\n';
        return 1;
    }

    const auto& volume = *result.volume;
    const auto& boot = volume.boot();
    const auto& geometry = volume.geometry();
    output << "Image bytes: " << volume.image_size()
           << "\nFAT32 volume bytes: " << geometry.volume_bytes
           << "\nTrailing image bytes: " << geometry.trailing_bytes
           << "\nBytes per sector: " << boot.bytes_per_sector
           << "\nSectors per cluster: " << static_cast<unsigned>(boot.sectors_per_cluster)
           << "\nCluster bytes: " << geometry.cluster_bytes
           << "\nTotal sectors: " << geometry.total_sectors
           << "\nReserved sectors: " << boot.reserved_sectors
           << "\nFAT count: " << static_cast<unsigned>(boot.fat_count)
           << "\nBytes per FAT: " << geometry.fat_bytes
           << "\nFAT mirroring: " << (geometry.mirrored ? "enabled" : "disabled")
           << "\nSelected FAT index: " << static_cast<unsigned>(geometry.selected_fat)
           << "\nData region byte offset: " << geometry.data_offset
           << "\nData cluster count: " << geometry.cluster_count
           << "\nMaximum valid cluster: " << geometry.max_cluster
           << "\nRoot directory cluster: " << boot.root_cluster
           << "\nRoot directory byte offset: " << geometry.root_offset;
    if (boot.volume_label) {
        output << "\nVolume label: " << *boot.volume_label;
    }
    output << "\nFSInfo: " << fat32::status_text(volume.fsinfo().status)
           << "\nBackup boot sector: " << fat32::status_text(volume.backup_status())
           << "\nFAT copy comparison: observed entries only (FAT[0], FAT[1] and root)"
           << "\nValidation warnings: " << volume.warnings().size() << '\n';
    for (const auto& warning : volume.warnings()) {
        output << "Warning: " << warning << '\n';
    }
    return 0;
}

}  // namespace fat32_recovery
