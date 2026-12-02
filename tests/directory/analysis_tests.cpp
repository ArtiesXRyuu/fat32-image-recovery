#include "fat32_recovery/directory/analysis.hpp"

#include <algorithm>
#include <array>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string_view>
#include <utility>

namespace {
namespace directory = fat32_recovery::directory;
namespace fat32 = fat32_recovery::fat32;

void check(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

fat32::Volume open(const char* path) {
    auto reader = fat32_recovery::ImageReader::open(std::filesystem::path{path});
    if (!reader) {
        throw std::runtime_error(std::string{"open synthetic image "} + path +
                                 " (reader code " + std::to_string(static_cast<int>(reader.error.code)) +
                                 ", native code " + std::to_string(reader.error.native.value()) + ')');
    }
    auto volume = fat32::Volume::open(std::move(*reader.reader));
    check(volume.volume.has_value(), "open FAT32 volume");
    return std::move(*volume.volume);
}

const directory::Entry& find(const directory::ScanResult& scan, std::string_view short_name) {
    const auto entry = std::find_if(scan.entries.begin(), scan.entries.end(), [&](const auto& row) {
        return row.short_name == short_name;
    });
    check(entry != scan.entries.end(), "expected entry missing");
    return *entry;
}

void timestamps() {
    std::array<std::uint8_t, 32> raw{};
    raw.fill(' ');
    raw[0] = 'A';
    std::fill(raw.begin() + 11, raw.end(), std::uint8_t{0});
    check(directory::parse_entry(raw.data(), raw.size() - 1).type == directory::EntryType::malformed,
          "partial entry");
    raw[13] = 200;
    raw[16] = 0x5D;
    raw[17] = 0xF0;  // 2100-02-29 is invalid.
    raw[18] = raw[16];
    raw[19] = raw[17];
    raw[24] = 0x21;
    raw[25] = 0;
    raw[23] = 0xC0;  // Hour 24 is invalid.
    const auto invalid = directory::parse_entry(raw.data(), raw.size());
    check(invalid.has_warning(directory::Warning::timestamp) && !invalid.created &&
          !invalid.modified && !invalid.accessed, "invalid timestamps");
    raw[0] = 0;
    raw[11] = 0x20;
    check(directory::parse_entry(raw.data(), raw.size()).type == directory::EntryType::end,
          "end marker takes precedence over attributes");
}

void normal(const fat32::Volume& volume) {
    const auto result = directory::scan(volume);
    check(result.status == directory::ScanStatus::complete && result.clusters_seen == 4 &&
          result.slots_seen == 49, "complete noncontiguous BFS");
    const auto& hello = find(result, "hello.txt");
    check(hello.type == directory::EntryType::file && hello.attributes == 0 &&
          hello.first_cluster == 0 && hello.warnings == 0 && hello.size == 0,
          "attribute-zero and empty SFN");
    check(hello.created && hello.created->date.year == 2024 && hello.created->date.day == 29 &&
          hello.created->second == 59 && hello.created->hundredths == 99 &&
          hello.accessed && hello.modified && hello.modified->second == 58, "valid timestamps");
    check(find(result, "\\xE5OK.TXT").raw_short[0] == 5, "special SFN first byte");
    check(find(result, "EXACT01.TXT").long_name == "Thirteen.txt!", "single full LFN");
    const auto& split = find(result, "ACROSS~1.TXT");
    check(split.long_name == u8"Across name \U0001F600.txt" && split.parent_cluster == 2 &&
          split.offset == 1056ULL * 512 + 18ULL * 512 + 32, "split LFN and surrogate");
    for (const auto* name : {"BADCHK.TXT", "BADORD.TXT", "BADSUR.TXT", "BADPAD.TXT", "INCOMP.TXT"}) {
        const auto& fallback = find(result, name);
        check(!fallback.long_name && fallback.display_name == name &&
              fallback.has_warning(directory::Warning::long_name), "invalid LFN fallback");
    }
    check(find(result, "MY VOLUME").type == directory::EntryType::volume_label, "volume label");
    check(find(result, "BADCLUS.BIN").has_warning(directory::Warning::cluster), "invalid file cluster");
    check(find(result, "C\\x1BTL.TXT").has_warning(directory::Warning::short_name), "SFN escaping");
    check(find(result, "ESCAPE.TXT").long_name == "A\\u2028B.txt", "LFN line separator escaping");
    const auto& last = find(result, "FILE0015.TXT");
    check(last.parent_cluster == 31 && last.depth == 2, "nested and full final cluster");
    check(std::none_of(result.entries.begin(), result.entries.end(), [](const auto& row) {
        return row.short_name == "GHOST.TXT" || row.type == directory::EntryType::dot;
    }), "marker and dot exclusion");
    check(!find(result, "?ELDIR").candidate, "deleted directory exclusion");
    std::vector<const directory::Candidate*> candidates;
    for (const auto& row : result.entries) {
        if (row.candidate) candidates.push_back(&*row.candidate);
    }
    check(candidates.size() == 2 && candidates[0]->id != candidates[1]->id,
          "deleted file IDs distinguish physical slots");
    check(candidates[0]->allocation == directory::Allocation::free &&
          candidates[0]->deleted_long_slots_seen && candidates[0]->metadata_valid &&
          candidates[1]->allocation == directory::Allocation::allocated &&
          !candidates[1]->deleted_long_slots_seen, "deleted evidence");
    const auto repeat = directory::scan(volume);
    check(find(repeat, "?ELETED.TXT").candidate->id == candidates[0]->id, "repeat candidate ID");

    for (const auto limit : {directory::ScanIssue::depth_limit, directory::ScanIssue::slot_limit,
                             directory::ScanIssue::cluster_limit}) {
        directory::Limits limits;
        if (limit == directory::ScanIssue::depth_limit) limits.depth = 0;
        if (limit == directory::ScanIssue::slot_limit) limits.slots = 1;
        if (limit == directory::ScanIssue::cluster_limit) limits.clusters = 1;
        const auto bounded = directory::scan(volume, limits);
        check(bounded.status == directory::ScanStatus::resource_limit && bounded.issue == limit,
              "global traversal limit");
    }
}
}  // namespace

int main(int argc, char** argv) {
    try {
        check(argc == 4, "usage: normal cycle cross-link");
        timestamps();
        normal(open(argv[1]));
        const auto cycle = directory::scan(open(argv[2]));
        check(cycle.status == directory::ScanStatus::corrupt &&
              cycle.chain_issue == fat32::ChainIssue::cycle, "FAT cycle");
        const auto cross = directory::scan(open(argv[3]));
        check(cross.status == directory::ScanStatus::corrupt &&
              cross.issue == directory::ScanIssue::cross_link, "directory cross-link");
        std::cout << "Directory analysis assertions passed.\n";
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
    return 0;
}
