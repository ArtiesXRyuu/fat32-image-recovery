#include "fat32_recovery/fat32/volume.hpp"

#include <algorithm>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string_view>
#include <utility>

using namespace fat32_recovery;
using namespace fat32_recovery::fat32;
namespace fs = std::filesystem;

namespace {

void require(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

VolumeResult open_fixture(const char* path) {
    auto file = ImageReader::open(path);
    if (!file) {
        std::cerr << "Fixture open error " << static_cast<int>(file.error.code) << '\n';
        throw std::runtime_error(path);
    }
    return Volume::open(std::move(*file.reader));
}

Volume valid(const char* path) {
    auto result = open_fixture(path);
    if (!result.volume) {
        std::cerr << "Parse error: " << result.error.message << '\n';
        throw std::runtime_error(path);
    }
    return std::move(*result.volume);
}

bool has_warning(const Volume& volume, std::string_view text) {
    return std::any_of(volume.warnings().begin(), volume.warnings().end(),
        [text](const std::string& warning) { return warning.find(text) != std::string::npos; });
}

void geometry_and_auxiliary() {
    const auto volume = valid("primary.img");
    const auto& boot = volume.boot();
    const auto& g = volume.geometry();
    require(boot.jump[0] == 0xEB && boot.oem == "FIXTURE" && boot.signature == 0xAA55 &&
            boot.volume_id == 0x78563412U && boot.volume_label == "A?B" &&
            boot.filesystem_text == "FAT32" && boot.hidden_sectors == 2048 &&
            boot.sectors_per_track == 63 && boot.heads == 255, "primary BPB fields");
    require(g.volume_bytes == 34089472 && g.total_sectors == 66581 && g.trailing_bytes == 0 &&
            g.reserved_offset == 0 && g.reserved_bytes == 16384 && g.fat_bytes == 262144 &&
            g.fat_offsets == std::vector<std::uint64_t>{16384, 278528} &&
            g.first_data_sector == 1056 && g.data_offset == 540672 && g.cluster_bytes == 512 &&
            g.cluster_count == 65525 && g.max_cluster == 65526 && g.root_offset == 540672 &&
            g.mirrored && g.selected_fat == 0, "primary geometry");
    require(volume.cluster_sector(65526) == 66580ULL &&
            volume.cluster_offset(65526) == 34088960ULL &&
            !volume.cluster_offset(1) && !volume.cluster_sector(65527), "cluster conversion");
    require(volume.fsinfo().status == AuxiliaryStatus::valid &&
            volume.fsinfo().free_count == 123U && volume.fsinfo().next_free == 30U &&
            volume.backup_status() == AuxiliaryStatus::valid && volume.warnings().empty(),
            "valid FSInfo and backup");

    const auto alternate = valid("active.img");
    const auto& active = alternate.geometry();
    require(alternate.boot().bytes_per_sector == 1024 && !alternate.boot().volume_id &&
            !alternate.boot().volume_label && !alternate.boot().filesystem_text &&
            active.cluster_bytes == 1024 && active.first_data_sector == 544 &&
            active.selected_fat == 1 && !active.mirrored && active.trailing_bytes == 17 &&
            active.data_offset == 557056 && active.root_offset == 558080, "alternate geometry");
    const auto active_entry = alternate.fat_entry(3);
    require(!active_entry.error && active_entry.entry.state == EntryState::end_of_chain &&
            active_entry.entry.differing_copies == 1 &&
            alternate.walk_chain(3).status == ChainStatus::complete, "active FAT selection");
    require(alternate.fsinfo().status == AuxiliaryStatus::inconsistent &&
            !alternate.fsinfo().free_count && !alternate.fsinfo().next_free &&
            alternate.backup_status() == AuxiliaryStatus::inconsistent &&
            has_warning(alternate, "inactive FAT copies differ"), "auxiliary and mirror diagnostics");
    std::uint8_t byte{};
    require(alternate.read_volume(active.volume_bytes, &byte, 1).code ==
                ErrorCode::volume_out_of_bounds, "trailing bytes are outside the volume");

    const auto invalid = valid("aux_invalid.img");
    require(invalid.fsinfo().status == AuxiliaryStatus::invalid &&
            invalid.backup_status() == AuxiliaryStatus::invalid_location, "invalid auxiliary sectors");
    const auto unknown = valid("unknown_hints.img");
    require(unknown.boot().oem == "EXFAT" && unknown.fsinfo().status == AuxiliaryStatus::valid &&
            !unknown.fsinfo().free_count && !unknown.fsinfo().next_free, "unknown FSInfo fields");
}

void invalid_volumes() {
    const std::pair<const char*, ErrorCode> cases[] = {
        {"fat12.img", ErrorCode::unsupported_format},
        {"fat16.img", ErrorCode::unsupported_format},
        {"exfat.img", ErrorCode::unsupported_format},
        {"bad_signature.img", ErrorCode::invalid_signature},
        {"truncated_boot.img", ErrorCode::truncated_boot},
        {"sector_size.img", ErrorCode::invalid_bpb},
        {"cluster_size.img", ErrorCode::invalid_bpb},
        {"large_cluster.img", ErrorCode::unsupported_geometry},
        {"no_reserved.img", ErrorCode::invalid_bpb},
        {"no_fat.img", ErrorCode::invalid_bpb},
        {"no_fat_size.img", ErrorCode::invalid_bpb},
        {"insufficient_fat.img", ErrorCode::insufficient_fat},
        {"no_data.img", ErrorCode::invalid_geometry},
        {"root_zero.img", ErrorCode::invalid_root},
        {"root_outside.img", ErrorCode::invalid_root},
        {"bad_active.img", ErrorCode::invalid_active_fat},
        {"legacy_root.img", ErrorCode::invalid_bpb},
        {"legacy_fat_size.img", ErrorCode::invalid_bpb},
        {"both_totals.img", ErrorCode::invalid_bpb},
        {"version.img", ErrorCode::unsupported_version},
        {"marker_overlap.img", ErrorCode::unsupported_geometry},
        {"truncated_fat.img", ErrorCode::volume_out_of_bounds},
    };
    for (const auto& [path, expected] : cases) {
        const auto result = open_fixture(path);
        require(!result.volume && result.error.code == expected, path);
    }
}

void entries_and_chains() {
    const auto volume = valid("primary.img");
    const auto free_entry = volume.fat_entry(11);
    require(free_entry.entry.state == EntryState::free &&
            free_entry.entry.raw == 0xF0000000 && free_entry.entry.value == 0, "upper-bit mask");
    require(volume.fat_entry(17).entry.differing_copies == 0 &&
            volume.fat_entry(18).entry.state == EntryState::end_of_chain &&
            volume.fat_entry(1).error.code == ErrorCode::invalid_cluster, "entry boundaries");
    const std::pair<std::uint32_t, EntryState> states[] = {
        {3, EntryState::next}, {11, EntryState::free}, {12, EntryState::bad},
        {13, EntryState::reserved}, {14, EntryState::invalid}, {15, EntryState::reserved},
    };
    for (const auto& [cluster, state] : states) {
        const auto result = volume.fat_entry(cluster);
        require(!result.error && result.entry.state == state, "FAT entry state");
    }

    const auto chain_matches = [&](std::uint32_t start, std::vector<std::uint32_t> expected) {
        const auto chain = volume.walk_chain(start);
        return chain.status == ChainStatus::complete && chain.clusters == expected;
    };
    require(chain_matches(2, {2}) && chain_matches(3, {3, 4}) &&
            chain_matches(5, {5, 9, 10}), "valid cluster chains");

    const std::pair<std::uint32_t, ChainIssue> issues[] = {
        {0, ChainIssue::invalid_start}, {6, ChainIssue::cycle}, {7, ChainIssue::cycle},
        {11, ChainIssue::free}, {12, ChainIssue::bad}, {13, ChainIssue::reserved},
        {14, ChainIssue::invalid_next}, {16, ChainIssue::mirror_mismatch},
    };
    for (const auto& [cluster, issue] : issues) {
        const auto result = volume.walk_chain(cluster);
        require(result.status == ChainStatus::corrupt && result.issue == issue, "corrupt chain state");
    }
    const auto disagreement = volume.fat_entry(16);
    require(!disagreement.error && disagreement.entry.differing_copies == 1, "sampled mirrored mismatch");
    const auto limited = volume.walk_chain(5, 1);
    require(limited.status == ChainStatus::resource_limit &&
            limited.clusters == std::vector<std::uint32_t>{5}, "bounded chain walk");

    const auto long_volume = valid("long_chain.img");
    const auto long_chain = long_volume.walk_chain(2, 70000);
    require(long_chain.status == ChainStatus::resource_limit &&
            long_chain.issue == ChainIssue::resource_limit &&
            long_chain.clusters.size() == 65536 && long_chain.clusters.front() == 2 &&
            long_chain.clusters.back() == 65537 &&
            long_volume.fat_entry(65538).entry.state == EntryState::end_of_chain,
            "65,537-cluster valid chain must hit the hard resource limit");

    const auto changing = valid("mutable.img");
    fs::resize_file("mutable.img", 16384 + 8);
    const auto read_failure = changing.walk_chain(3);
    require(read_failure.status == ChainStatus::read_failure &&
            read_failure.error.reader_error.code == ReaderErrc::short_read, "truncated FAT during read");
}

}  // namespace

int main() {
    try {
        geometry_and_auxiliary();
        invalid_volumes();
        entries_and_chains();
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
