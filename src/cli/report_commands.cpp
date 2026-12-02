#include "report_commands.hpp"

#include <algorithm>
#include <charconv>
#include <ostream>

namespace fat32_recovery {
namespace {

std::optional<std::string> ascii(NativeView value, std::size_t max) {
    if (value.size() > max || !std::all_of(value.begin(), value.end(),
            [](auto ch) { return static_cast<unsigned>(ch) < 128U; })) return std::nullopt;
    std::string result(value.size(), '\0');
    std::transform(value.begin(), value.end(), result.begin(), [](auto ch) { return static_cast<char>(ch); });
    return result;
}

std::optional<std::uint64_t> number(NativeView value) {
    const auto text = ascii(value, 20);
    if (!text || text->empty()) return std::nullopt;
    std::uint64_t result{};
    const auto end = text->data() + text->size();
    const auto parsed = std::from_chars(text->data(), end, result);
    return parsed.ec == std::errc{} && parsed.ptr == end ? std::optional<std::uint64_t>{result} : std::nullopt;
}

} // namespace

bool ascii_equal(NativeView native, std::string_view expected) {
    return std::equal(native.begin(), native.end(), expected.begin(), expected.end());
}

std::optional<reporting::Format> output_format(NativeView value) {
    if (ascii_equal(value, "json")) return reporting::Format::json;
    if (ascii_equal(value, "text")) return reporting::Format::text;
    return std::nullopt;
}

int emit_report(const reporting::Report& report, reporting::Format format, std::ostream& output,
                std::ostream& errors) {
    const auto bytes = reporting::render(report.fields, format);
    if (!bytes) {
        if (format == reporting::Format::json) {
            output << "{\"schema_version\":\"1\",\"error\":{\"category\":\"report resource limit\"}}\n";
        }
        errors << "error: report could not be serialized within its limits.\n";
        return 3;
    }
    output << *bytes;
    if (!report.diagnostic.empty()) errors << "error: " << report.diagnostic << '\n';
    return report.exit_code;
}

int run_report(int argc, const NativeArg* const argv[], reporting::Metadata operation,
               std::ostream& output, std::ostream& errors) {
    using namespace reporting;
    const auto usage = [&] {
        errors << "error: expected report <image> [--format json|text] [--hash-image|--hash-volume] [--output directory].\n";
        return 2;
    };
    if (argc < 3) return usage();
    std::optional<Format> format;
    std::optional<std::filesystem::path> directory;
    auto hash = HashMode::none;
    for (int i = 3; i < argc; ++i) {
        const NativeView option{argv[i]};
        if (ascii_equal(option, "--format") && !format && i+1 < argc) {
            format = output_format(argv[++i]);
            if (!format) return usage();
        } else if (operation == Metadata::report && ascii_equal(option, "--output") &&
                   !directory && i+1 < argc && *argv[i+1]) {
            directory = std::filesystem::path{argv[++i]};
        } else if (operation == Metadata::report && hash == HashMode::none &&
                   (ascii_equal(option, "--hash-image") || ascii_equal(option, "--hash-volume"))) {
            hash = ascii_equal(option, "--hash-image") ? HashMode::image : HashMode::volume;
        } else {
            return usage();
        }
    }
    const auto selected = format.value_or(Format::text);
    auto report = inspect(argv[2], operation, hash);
    if (directory && report.exit_code == 0) {
        const auto result = publish(report, *directory, selected);
        if (result.error) {
            report.fields.emplace_back("report_publication", Value::Object{
                {"published", result.published}, {"status", recovery::status_text(result.error.status)},
                {"detail", result.error.detail},
                {"cleanup_detail", result.cleanup ? Value{result.cleanup.detail} : Value{}}});
            report.exit_code = result.error.status == recovery::Status::resource_limit ? 3 : 1;
            report.diagnostic = std::string(recovery::status_text(result.error.status)) + ": " + result.error.detail;
            if (result.cleanup && result.error.status != recovery::Status::cleanup_failure) {
                report.diagnostic += std::string(". Cleanup: ") + result.cleanup.detail;
            }
        }
    }
    return emit_report(report, selected, output, errors);
}

int run_verify(int argc, const NativeArg* const argv[], std::ostream& output, std::ostream& errors) {
    const auto usage = [&] {
        errors << "error: expected verify <file> [--expected-sha256 digest] [--offset N --length N] [--format json|text].\n";
        return 2;
    };
    if (argc < 3 || argc % 2 != 1) return usage();
    std::optional<std::string> expected;
    std::optional<std::uint64_t> offset, length;
    std::optional<reporting::Format> format;
    for (int i = 3; i < argc; i += 2) {
        const NativeView key{argv[i]}, value{argv[i+1]};
        if (ascii_equal(key, "--expected-sha256") && !expected) {
            expected = ascii(value, 64).value_or("");
        } else if (ascii_equal(key, "--offset") && !offset) {
            offset = number(value);
            if (!offset) return usage();
        } else if (ascii_equal(key, "--length") && !length) {
            length = number(value);
            if (!length) return usage();
        } else if (ascii_equal(key, "--format") && !format) {
            format = output_format(value);
            if (!format) return usage();
        } else {
            return usage();
        }
    }
    if (offset.has_value() != length.has_value()) return usage();
    std::optional<std::pair<std::uint64_t,std::uint64_t>> range;
    if (offset && length) range = std::make_pair(*offset, *length);
    const auto result = reporting::verify(argv[2],
        expected ? std::optional<std::string_view>{*expected} : std::nullopt, range);
    return emit_report(result, format.value_or(reporting::Format::text), output, errors);
}

} // namespace fat32_recovery
