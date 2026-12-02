#include "internal.hpp"

#include <algorithm>
#include <charconv>

namespace fat32_recovery::reporting {
namespace {

namespace fs = std::filesystem;
using Object = Value::Object;
using Array = Value::Array;
using detail::decimal;
using detail::digest_fields;

std::string source_name(const fs::path& path) {
    try {
        auto name = path.filename().u8string();
        if (name.size() > 512) name.replace(509, std::string::npos, "...");
        return name;
    } catch (const std::system_error&) {
        return "[invalid native filename encoding]";
    }
}

Value evidence(const integrity::Result& stream, const integrity::Result& staging) {
    return Object{{"exported_stream", digest_fields(stream)}, {"staging_object", digest_fields(staging)},
                  {"staging_reference", "accepted output stream"}, {"final_path_reread", false},
                  {"trusted_original_reference", false}, {"original_content_verified", false},
                  {"reference_note", stream.digest ? Value{"No trusted original digest was supplied."} : Value{}}};
}

} // namespace

Value detail::decimal(std::uint64_t value) {
    char text[21];
    const auto end = std::to_chars(text, text + sizeof(text), value);
    return std::string(text, end.ptr);
}

Value detail::optional_number(std::optional<std::uint64_t> value) {
    return value ? decimal(*value) : Value{};
}

Report detail::base(const fs::path& path, const char* operation) {
    Report report{};
    report.fields = {{"schema_version", "1"}, {"application", "fat32-recovery"},
        {"application_version", FAT32_RECOVERY_VERSION}, {"operation", operation},
        {"source", Object{{"name", source_name(path)}, {"size_bytes", Value{}}}},
        {"platform_limitations", "Regular files only; concurrent same-size changes may be undetectable."}};
    return report;
}

void detail::source_size(Report& report, std::optional<std::uint64_t> size) {
    const auto source = std::find_if(report.fields.begin(), report.fields.end(),
                                     [](const auto& field) { return field.first == "source"; });
    std::get<Value::Object>(source->second.data)[1].second = optional_number(size);
}

Value detail::digest_fields(const integrity::Result& value) {
    using integrity::State;
    return Object{{"algorithm", "SHA-256"}, {"scope", integrity::name(value.scope)},
        {"offset_bytes", value.state == State::not_computed ? Value{} : decimal(value.offset)},
        {"length_bytes", value.state == State::not_computed ? Value{} : decimal(value.length)},
        {"processed_bytes", decimal(value.processed)}, {"state", integrity::name(value.state)},
        {"digest", value.digest ? Value{integrity::hex_digest(*value.digest)} : Value{}},
        {"expected", value.expected ? Value{integrity::hex_digest(*value.expected)} : Value{}},
        {"issue", value.issue != integrity::Issue::none ? Value{integrity::name(value.issue)} : Value{}}};
}

Value detail::error_fields(const recovery::Failure& error) {
    if (!error) return {};
    return Object{{"category", recovery::status_text(error.status)}, {"detail", error.detail},
                  {"native_code", error.native ? Value{std::to_string(error.native.value())} : Value{}}};
}

void detail::operation_error(Report& report, const recovery::Failure& error) {
    report.fields.emplace_back("error", error_fields(error));
    if (error) {
        report.exit_code = error.status == recovery::Status::resource_limit ? 3 : 1;
        report.diagnostic = std::string(recovery::status_text(error.status)) + ": " + error.detail;
    }
}

void detail::append_cleanup(Report& report, const recovery::Failure& error, const recovery::Failure& primary) {
    report.fields.emplace_back("cleanup_error", error_fields(error));
    if (error && primary.status != recovery::Status::cleanup_failure) {
        report.diagnostic += std::string(". Cleanup: ") + error.detail;
    }
}

Value detail::strings(const std::vector<std::string>& values) {
    Array output;
    for (const auto& value : values) output.emplace_back(value);
    return output;
}

Report recovery_result(const fs::path& path, const recovery::Result& result) {
    auto report = detail::base(path, "recover");
    detail::source_size(report, result.image_size);
    const auto& plan = result.plan;
    const bool planned = plan.entry_offset != 0;
    report.fields.emplace_back("recovery", Object{
        {"candidate_id", plan.candidate_id.empty() ? Value{} : Value{plan.candidate_id}},
        {"method", recovery::Plan::method}, {"source_offset_bytes", planned ? decimal(plan.first_byte) : Value{}},
        {"source_end_exclusive_bytes", planned ? decimal(plan.end_byte) : Value{}},
        {"declared_size_bytes", planned ? decimal(plan.file_size) : Value{}},
        {"allocation_verified", planned ? Value{plan.allocation_verified} : Value{}},
        {"selected_fat", planned ? decimal(plan.selected_fat) : Value{}},
        {"output_name", result.filename.empty() ? Value{} : Value{result.filename}},
        {"published", result.published}, {"exported_bytes", decimal(result.exported_bytes)},
        {"integrity", evidence(result.stream_integrity, result.staging_integrity)}});
    report.fields.emplace_back("warnings", detail::strings(plan.warnings));
    detail::operation_error(report, result.error);
    detail::append_cleanup(report, result.cleanup, result.error);
    return report;
}

Report carving_result(const fs::path& path, const carving::Result& result) {
    auto report = detail::base(path, "carve");
    detail::source_size(report, result.image_size);
    report.fields.emplace_back("scan", Object{
        {"complete", result.scan.attempted ? Value{!result.scan.error} : Value{}},
        {"scanned_bytes", result.scan.attempted ? decimal(result.scan.scanned) : Value{}},
        {"error", detail::error_fields(result.scan.error)}});
    const carving::Limits limits;
    report.fields.emplace_back("limits", Object{
        {"scan_bytes", decimal(limits.scan_bytes)}, {"candidate_bytes", decimal(limits.candidate_bytes)},
        {"candidate_count", decimal(limits.candidates)}, {"validation_bytes", decimal(limits.validation_bytes)},
        {"export_bytes", decimal(limits.export_bytes)}});
    Array candidates;
    for (const auto& candidate : result.scan.candidates) {
        const bool framed = candidate.validation == carving::Validation::valid ||
                            candidate.validation == carving::Validation::overlap;
        const bool is_png = candidate.type == carving::Type::png;
        candidates.emplace_back(Object{
            {"id", candidate.id}, {"type", carving::type_text(candidate.type)},
            {"offset_bytes", decimal(candidate.start)}, {"end_exclusive_bytes", framed ? decimal(candidate.end) : Value{}},
            {"length_bytes", framed ? decimal(candidate.length) : Value{}},
            {"structural_status", carving::validation_text(candidate.validation)},
            {"png_crc", is_png ? (framed ? "MATCH" : candidate.png_crc_mismatch ? "MISMATCH" : "NOT_ESTABLISHED")
                               : "NOT_APPLICABLE"},
            {"allocation", carving::allocation_text(candidate.allocation)},
            {"reason", *candidate.detail ? Value{candidate.detail} : Value{}},
            {"warning", *candidate.warning ? Value{candidate.warning} : Value{}}});
    }
    report.fields.emplace_back("candidates", std::move(candidates));
    Array exports;
    for (const auto& item : result.exports) {
        const auto& candidate = result.scan.candidates.at(item.candidate_index);
        exports.emplace_back(Object{
            {"candidate_id", candidate.id}, {"type", carving::type_text(candidate.type)},
            {"method", carving::Candidate::method}, {"offset_bytes", decimal(candidate.start)},
            {"end_exclusive_bytes", decimal(candidate.end)}, {"exported_bytes", decimal(item.bytes)},
            {"structural_status", carving::validation_text(candidate.validation)},
            {"png_crc", candidate.type == carving::Type::png ? "MATCH" : "NOT_APPLICABLE"},
            {"output_name", item.filename}, {"published", item.published},
            {"integrity", evidence(item.stream_integrity, item.staging_integrity)},
            {"error", detail::error_fields(item.error)}, {"cleanup_error", detail::error_fields(item.cleanup)}});
    }
    report.fields.emplace_back("exports", std::move(exports));
    detail::operation_error(report, result.error);
    return report;
}

} // namespace fat32_recovery::reporting
