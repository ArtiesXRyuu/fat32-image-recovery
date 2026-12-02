#include "directory_scan.hpp"
#include "info.hpp"
#include "fat32_recovery/directory/analysis.hpp"

#include <iomanip>
#include <ostream>
#include <sstream>
#include <utility>

namespace fat32_recovery {
namespace {

void print_date(std::ostream& out, const directory::Date& date) {
    out << date.year << '-' << std::setw(2) << date.month << '-' << std::setw(2) << date.day;
}

std::string timestamp_text(const std::optional<directory::Timestamp>& time) {
    if (!time) return "unknown";
    std::ostringstream out;
    out << std::setfill('0');
    print_date(out, time->date);
    out << 'T' << std::setw(2) << time->hour << ':' << std::setw(2) << time->minute
        << ':' << std::setw(2) << time->second << '.' << std::setw(2) << time->hundredths;
    return out.str();
}

std::string date_text(const std::optional<directory::Date>& date) {
    if (!date) return "unknown";
    std::ostringstream out;
    out << std::setfill('0');
    print_date(out, *date);
    return out.str();
}

}  // namespace

int show_directory(const std::filesystem::path& path, bool deleted, std::ostream& output,
                   std::ostream& errors) {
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

    const auto scanned = directory::scan(*result.volume);
    const bool complete = scanned.status == directory::ScanStatus::complete;
    output << (deleted ? "Deleted file candidates (metadata only)" : "Active directory entries")
           << "\nScan status: " << (complete ? "complete" : "incomplete") << '\n';
    if (deleted) {
        output << "Recoverability: unknown. FAT allocation is sampled only at the first cluster.\n";
    }
    std::size_t reported = 0;
    std::size_t warned = 0;
    std::size_t malformed = 0;
    for (const auto& entry : scanned.entries) {
        if (entry.warnings != 0) ++warned;
        if (entry.type == directory::EntryType::malformed) ++malformed;
        const bool regular = entry.type == directory::EntryType::file;
        const bool folder = entry.type == directory::EntryType::directory;
        if (deleted ? !entry.candidate : entry.deleted || (!regular && !folder)) continue;
        ++reported;
        output << (folder ? "directory" : "file") << " name=" << std::quoted(entry.display_name)
               << " short=" << std::quoted(entry.short_name)
               << " parent_cluster=" << entry.parent_cluster << " depth=" << entry.depth
               << " offset=" << entry.offset << " first_cluster=" << entry.first_cluster
               << " size=" << entry.size << " attributes=" << static_cast<unsigned>(entry.attributes)
               << " created=" << timestamp_text(entry.created)
               << " modified=" << timestamp_text(entry.modified)
               << " accessed=" << date_text(entry.accessed)
               << " warnings=" << entry.warnings;
        if (entry.candidate) {
            const auto& candidate = *entry.candidate;
            output << " id=" << candidate.id
                   << " allocation=" << directory::allocation_text(candidate.allocation)
                   << " metadata_valid=" << (candidate.metadata_valid ? "yes" : "no")
                   << " deleted_lfn_slots=" << (candidate.deleted_long_slots_seen ? "yes" : "no")
                   << " differing_fat_copies=" << (candidate.fat_copies_differ ? "yes" : "no");
        }
        output << '\n';
    }
    output << "Entries reported: " << reported << "\nSlots examined: " << scanned.slots_seen
           << "\nDirectory clusters examined: " << scanned.clusters_seen
           << "\nEntries with metadata warnings: " << warned
           << "\nMalformed entries: " << malformed
           << "\nOrphan active LFN sequences: " << scanned.orphan_long_sequences
           << "\nDirectory FAT entries with differing inactive copies: "
           << scanned.differing_inactive_entries << '\n';
    for (const auto& warning : result.volume->warnings()) {
        output << "Volume warning: " << warning << '\n';
    }
    if (complete) return 0;
    errors << "error: " << directory::issue_text(scanned.issue)
           << " (cluster " << scanned.affected_cluster << ')';
    if (scanned.chain_issue != fat32::ChainIssue::none) {
        errors << ": " << fat32::chain_issue_text(scanned.chain_issue);
    }
    if (scanned.read_error.reader_error) {
        errors << ": " << reader_error_text(scanned.read_error.reader_error.code);
    }
    errors << '\n';
    return scanned.status == directory::ScanStatus::resource_limit ? 3 : 1;
}

}  // namespace fat32_recovery
