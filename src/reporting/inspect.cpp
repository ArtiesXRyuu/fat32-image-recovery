#include "internal.hpp"
#include "fat32_recovery/directory/analysis.hpp"
#include "../recovery/internal.hpp"

#include <cstring>

namespace fat32_recovery::reporting {
namespace {

namespace fs = std::filesystem;
namespace txn = recovery::detail;
using Object = Value::Object;
using Array = Value::Array;
using recovery::Failure;
using recovery::Status;
using detail::decimal;
using integrity::Issue;
using integrity::Scope;
using integrity::State;

const char* operation_name(Metadata value) noexcept {
    switch (value) {
    case Metadata::info: return "info";
    case Metadata::list: return "list";
    case Metadata::deleted: return "deleted";
    case Metadata::report: return "report";
    }
    return "report";
}

ImageOpenResult open_source(Report& report, const fs::path& path) {
    if (const auto error = ImageReader::validate_path(path)) return {std::nullopt, error};
    std::error_code ec;
    const auto current = fs::current_path(ec);
    if (ec) return {std::nullopt, {ReaderErrc::io_failure, ec}};
    report.source_path = path.is_absolute() ? path : current / path;
    auto result = ImageReader::open(report.source_path);
    if (result) detail::source_size(report, result.reader->size());
    return result;
}

bool unchanged(const Report& report) {
    const auto reopened = ImageReader::open(report.source_path);
    return reopened && report.snapshot && integrity::same_snapshot(*report.snapshot, reopened.reader->snapshot());
}

Value geometry(const fat32::Volume& volume) {
    const auto& g = volume.geometry();
    const auto& b = volume.boot();
    return Object{{"volume_bytes", decimal(g.volume_bytes)}, {"trailing_bytes", decimal(g.trailing_bytes)},
        {"bytes_per_sector", decimal(b.bytes_per_sector)}, {"sectors_per_cluster", decimal(b.sectors_per_cluster)},
        {"cluster_bytes", decimal(g.cluster_bytes)}, {"total_sectors", decimal(g.total_sectors)},
        {"reserved_sectors", decimal(b.reserved_sectors)}, {"fat_count", decimal(b.fat_count)},
        {"fat_bytes", decimal(g.fat_bytes)}, {"selected_fat", decimal(g.selected_fat)}, {"mirrored", g.mirrored},
        {"data_offset_bytes", decimal(g.data_offset)}, {"cluster_count", decimal(g.cluster_count)},
        {"max_cluster", decimal(g.max_cluster)}, {"root_cluster", decimal(b.root_cluster)},
        {"root_offset_bytes", decimal(g.root_offset)}, {"label", b.volume_label ? Value{*b.volume_label} : Value{}},
        {"fsinfo", Object{{"status", fat32::status_text(volume.fsinfo().status)},
            {"free_clusters", detail::optional_number(volume.fsinfo().free_count)},
            {"next_free", detail::optional_number(volume.fsinfo().next_free)}}},
        {"backup_boot_sector_status", fat32::status_text(volume.backup_status())}};
}

Value date(const std::optional<directory::Date>& value) {
    if (!value) return {};
    return Object{{"year", decimal(value->year)}, {"month", decimal(value->month)}, {"day", decimal(value->day)}};
}

Value timestamp(const std::optional<directory::Timestamp>& value) {
    if (!value) return {};
    return Object{{"date", date(value->date)}, {"hour", decimal(value->hour)}, {"minute", decimal(value->minute)},
                  {"second", decimal(value->second)}, {"hundredths", decimal(value->hundredths)},
                  {"timezone", Value{}}};
}

Value entry_fields(const directory::Entry& entry) {
    return Object{{"type", entry.type == directory::EntryType::file ? "file" : "directory"},
        {"display_name", entry.display_name}, {"short_name", entry.short_name},
        {"long_name", entry.long_name ? Value{*entry.long_name} : Value{}},
        {"offset_bytes", decimal(entry.offset)}, {"size_bytes", decimal(entry.size)}, {"depth", decimal(entry.depth)},
        {"parent_cluster", decimal(entry.parent_cluster)}, {"first_cluster", decimal(entry.first_cluster)},
        {"attributes", decimal(entry.attributes)}, {"deleted", entry.deleted}, {"warning_mask", decimal(entry.warnings)},
        {"created", timestamp(entry.created)}, {"modified", timestamp(entry.modified)}, {"accessed", date(entry.accessed)}};
}

Failure collect_entries(Report& target, const fat32::Volume& volume, Metadata operation) {
    const auto scan = directory::scan(volume);
    constexpr std::size_t cap = 256;
    Array active;
    Array deleted;
    std::size_t active_count = 0;
    std::size_t deleted_count = 0;
    std::size_t malformed = 0;
    for (const auto& entry : scan.entries) {
        if (entry.type == directory::EntryType::malformed) ++malformed;
        if (entry.candidate && operation != Metadata::list) {
            ++deleted_count;
            if (deleted.size() < cap) {
                Object row{{"id", entry.candidate->id}, {"entry", entry_fields(entry)},
                    {"first_cluster_allocation", directory::allocation_text(entry.candidate->allocation)},
                    {"metadata_valid", entry.candidate->metadata_valid},
                    {"deleted_lfn_slots_seen", entry.candidate->deleted_long_slots_seen},
                    {"differing_fat_copies", entry.candidate->fat_copies_differ}};
                deleted.emplace_back(std::move(row));
            }
        }
        if (!entry.deleted && operation != Metadata::deleted &&
            (entry.type == directory::EntryType::directory || entry.type == directory::EntryType::file)) {
            ++active_count;
            if (active.size() < cap) active.emplace_back(entry_fields(entry));
        }
    }
    const bool truncated = active_count > cap || deleted_count > cap;
    target.fields.emplace_back("scan", Object{
        {"complete", scan.status == directory::ScanStatus::complete}, {"records_truncated", truncated},
        {"record_limit_per_category", decimal(cap)}, {"slots_seen", decimal(scan.slots_seen)},
        {"directory_clusters_seen", decimal(scan.clusters_seen)}, {"malformed_entries", decimal(malformed)},
        {"issue", scan.issue == directory::ScanIssue::none ? Value{} : Value{directory::issue_text(scan.issue)}},
        {"chain_issue", scan.chain_issue == fat32::ChainIssue::none ? Value{} :
            Value{fat32::chain_issue_text(scan.chain_issue)}},
        {"active_seen", operation != Metadata::deleted ? decimal(active_count) : Value{}},
        {"deleted_seen", operation != Metadata::list ? decimal(deleted_count) : Value{}}});
    if (operation != Metadata::deleted) target.fields.emplace_back("active_entries", std::move(active));
    if (operation != Metadata::list) target.fields.emplace_back("deleted_candidates", std::move(deleted));
    if (scan.status == directory::ScanStatus::resource_limit ||
        (scan.status == directory::ScanStatus::complete && truncated)) {
        return {Status::resource_limit, truncated ? "report record limit" : directory::issue_text(scan.issue)};
    }
    if (scan.status == directory::ScanStatus::corrupt) {
        return {Status::invalid_image, directory::issue_text(scan.issue)};
    }
    if (scan.status == directory::ScanStatus::read_failure) {
        return {Status::read_failure, directory::issue_text(scan.issue), scan.read_error.reader_error.native};
    }
    return {};
}

void add_hash(Report& report, integrity::Result result) {
    report.fields.emplace_back("integrity", detail::digest_fields(result));
    switch (result.state) {
    case State::mismatch: report.exit_code = 4; report.diagnostic = "SHA-256 differs from supplied reference"; break;
    case State::invalid_expected_digest: report.exit_code = 2; report.diagnostic = "expected SHA-256 requires 64 hex characters"; break;
    case State::incomplete:
    case State::error:
        report.exit_code = result.issue == Issue::resource_limit ? 3 : 1;
        report.diagnostic = integrity::name(result.issue);
        break;
    default: break;
    }
    if (result.state == State::computed) {
        report.fields.emplace_back("reference_note", "Digest computed without a trusted reference.");
    }
}

integrity::Result stale(integrity::Result result) {
    result.state = State::incomplete;
    result.issue = Issue::input_changed;
    result.digest.reset();
    return result;
}

} // namespace

Report inspect(const fs::path& path, Metadata operation, HashMode hash_mode) {
    auto report = detail::base(path, operation_name(operation));
    integrity::Result digest{};
    digest.scope = hash_mode == HashMode::volume ? Scope::fat32_volume : Scope::file;
    const auto analyze = [&]() -> Failure {
        auto opened = open_source(report, path);
        if (!opened) return {Status::image_open_failed, "cannot open supported image", opened.error.native};
        report.snapshot = opened.reader->snapshot();
        if (report.snapshot->error || report.snapshot->size != opened.reader->size()) {
            return {Status::input_changed, "cannot establish stable image identity"};
        }
        const auto parsed = fat32::Volume::open(std::move(*opened.reader));
        if (!parsed.volume) {
            const auto status = parsed.error.code == fat32::ErrorCode::read_failure ?
                                Status::read_failure : Status::invalid_image;
            return {status, parsed.error.message, parsed.error.reader_error.native};
        }
        const auto& volume = *parsed.volume;
        report.fields.emplace_back("volume", geometry(volume));
        report.fields.emplace_back("warnings", detail::strings(volume.warnings()));
        const auto error = operation == Metadata::info ? Failure{} : collect_entries(report, volume, operation);
        if (hash_mode != HashMode::none) {
            auto fresh = ImageReader::open(report.source_path);
            digest.length = hash_mode == HashMode::volume ? volume.geometry().volume_bytes : volume.image_size();
            digest = fresh && integrity::same_snapshot(*report.snapshot, fresh.reader->snapshot())
                   ? integrity::hash(*fresh.reader, digest.scope, 0, digest.length) : stale(digest);
        }
        if (!integrity::same_snapshot(*report.snapshot, volume.image_snapshot()) || !unchanged(report)) {
            if (digest.state != State::not_computed) digest = stale(digest);
            return {Status::input_changed, "source changed during metadata analysis"};
        }
        return error;
    };
    const auto error = analyze();
    add_hash(report, digest);
    detail::operation_error(report, error);
    return report;
}

Report verify(const fs::path& path, std::optional<std::string_view> expected,
              std::optional<std::pair<std::uint64_t,std::uint64_t>> range) {
    auto report = detail::base(path, "verify");
    integrity::Result result{};
    result.scope = range ? Scope::range : Scope::file;
    if (range) {
        result.offset = range->first;
        result.length = range->second;
    }
    integrity::Digest check{};
    if (expected && !integrity::parse_digest(*expected, check)) {
        result.state = State::invalid_expected_digest;
        add_hash(report, result);
        return report;
    }
    auto opened = open_source(report, path);
    if (!opened) {
        result.state = State::error;
        result.issue = Issue::io;
        add_hash(report, result);
        detail::operation_error(report, {Status::image_open_failed, "cannot open supported regular file", opened.error.native});
        return report;
    }
    report.snapshot = opened.reader->snapshot();
    result = integrity::hash(*opened.reader, result.scope, result.offset,
                             range ? result.length : opened.reader->size(), expected);
    if (result.digest && !unchanged(report)) result = stale(result);
    add_hash(report, result);
    return report;
}

recovery::Result publish(const Report& report, const fs::path& directory, Format format) {
    recovery::Result result;
    if (report.exit_code || !report.snapshot) {
        result.error = {Status::publication_failure, "cannot publish an incomplete report"};
        return result;
    }
    const auto bytes = render(report.fields, format);
    if (!bytes) {
        result.error = {Status::resource_limit, "serialized report limit"};
        return result;
    }
    std::error_code ec;
    const auto current = fs::current_path(ec);
    if (ec) {
        result.error = {Status::invalid_output_directory, "cannot resolve report directory", ec};
        return result;
    }
    fs::path absolute;
    result.error = txn::resolve_output_path(directory, current, absolute);
    if (result.error) return result;
    result.filename = format == Format::json ? "fat32-report.json" : "fat32-report.txt";
    auto target = txn::open_output(absolute, result.filename);
    if (!target.output) {
        result.error = target.error;
        result.cleanup = target.cleanup;
        return result;
    }
    result.plan.file_size = bytes->size();
    txn::transfer(result, *target.output, [&](std::uint64_t offset, std::uint8_t* data, std::size_t length) -> Failure {
        if (offset > bytes->size() || length > bytes->size() - offset) {
            return {Status::read_failure, "report buffer range error"};
        }
        std::memcpy(data, bytes->data() + static_cast<std::size_t>(offset), length);
        return {};
    }, [&]() -> Failure {
        return unchanged(report) ? Failure{} : Failure{Status::input_changed, "image changed before report publication"};
    });
    return result;
}

} // namespace fat32_recovery::reporting
