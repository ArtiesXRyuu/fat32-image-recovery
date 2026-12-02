#include "fat32_recovery/cli.hpp"
#include "info.hpp"
#include "directory_scan.hpp"
#include "report_commands.hpp"
#include "fat32_recovery/recovery/recovery.hpp"
#include "fat32_recovery/carving/carving.hpp"

#include <algorithm>
#include <ostream>
#include <string_view>

namespace fat32_recovery {
namespace {

void print_error(std::ostream& errors, const recovery::Failure& failure) {
    errors << "error: " << recovery::status_text(failure.status) << ": " << failure.detail;
    if (failure.native) errors << " (native code " << failure.native.value() << ')';
    errors << '\n';
}

int run_carving(int argc, const std::filesystem::path::value_type* const argv[],
                std::ostream& output, std::ostream& errors) {
    const auto usage_error = [&] {
        errors << "error: expected carve <image> --type <jpeg|png|all> --output <directory>.\n";
        return 2;
    };
    if (argc != 7 && argc != 9) return usage_error();
    NativeView type;
    NativeView directory;
    std::optional<reporting::Format> format;
    for (int i = 3; i < argc; i += 2) {
        if (ascii_equal(argv[i], "--type") && type.empty() && *argv[i + 1]) {
            type = argv[i + 1];
        } else if (ascii_equal(argv[i], "--output") && directory.empty() && *argv[i + 1]) {
            directory = argv[i + 1];
        } else if (ascii_equal(argv[i], "--format") && !format) {
            format = output_format(argv[i + 1]);
            if (!format) return usage_error();
        } else {
            return usage_error();
        }
    }
    if (directory.empty()) return usage_error();
    auto selection = carving::Selection::all;
    if (ascii_equal(type, "jpeg")) selection = carving::Selection::jpeg;
    else if (ascii_equal(type, "png")) selection = carving::Selection::png;
    else if (!ascii_equal(type, "all")) return usage_error();
    const auto result = carving::carve(argv[2], selection, std::filesystem::path{directory});
    if (format) return emit_report(reporting::carving_result(argv[2], result), *format, output, errors);
    if (result.scan.scanned || !result.error || result.scan.error) {
        output << "Scanned bytes: " << result.scan.scanned
               << "\nScan status: " << (result.scan.error ? "incomplete" : "complete")
               << "\nCandidates: " << result.scan.candidates.size() << '\n';
        for (const auto& candidate : result.scan.candidates) {
            output << candidate.id << " offset=" << candidate.start
                   << " status=" << carving::validation_text(candidate.validation);
            if (candidate.length) {
                output << " end=" << candidate.end << " bytes=" << candidate.length
                       << " allocation=" << carving::allocation_text(candidate.allocation);
            }
            if (*candidate.detail) output << " reason=" << candidate.detail;
            output << '\n';
        }
    }
    std::size_t published = 0;
    bool detailed_error = false;
    for (const auto& item : result.exports) {
        if (item.published) {
            ++published;
            output << "Exported: " << item.filename << " bytes=" << item.bytes << '\n';
            if (item.stream_integrity.digest) {
                output << "SHA-256 (exported stream): " << integrity::hex_digest(*item.stream_integrity.digest)
                       << "\nStaging SHA-256: " << integrity::name(item.staging_integrity.state) << '\n';
            }
        }
        if (item.error) {
            print_error(errors, item.error);
            detailed_error |= item.error.status == result.error.status;
        }
        if (item.cleanup && item.error.status != recovery::Status::cleanup_failure) {
            print_error(errors, item.cleanup);
        }
    }
    if (published) {
        output << "Method: " << carving::Candidate::method
               << "\nWarning: structural validation cannot establish decoding or original content integrity.\n";
    }
    if (!result.error) return 0;
    if (!detailed_error) print_error(errors, result.error);
    return result.error.status == recovery::Status::resource_limit ? 3 : 1;
}

int run_recovery(int argc, const std::filesystem::path::value_type* const argv[],
                 std::ostream& output, std::ostream& errors) {
    const auto usage_error = [&] {
        errors << "error: expected recover <image> --id <candidate> --output <directory>.\n";
        return 2;
    };
    if (argc != 7 && argc != 9) return usage_error();
    NativeView id;
    NativeView directory;
    std::optional<reporting::Format> format;
    for (int i = 3; i < argc; i += 2) {
        if (ascii_equal(argv[i], "--id") && id.empty() && *argv[i + 1]) {
            id = argv[i + 1];
        } else if (ascii_equal(argv[i], "--output") && directory.empty() && *argv[i + 1]) {
            directory = argv[i + 1];
        } else if (ascii_equal(argv[i], "--format") && !format) {
            format = output_format(argv[i + 1]);
            if (!format) return usage_error();
        } else {
            return usage_error();
        }
    }
    if (directory.empty()) return usage_error();
    if (id.size() != recovery::candidate_id_size ||
        !std::all_of(id.begin(), id.end(), [](auto ch) { return ch != 0 && static_cast<unsigned>(ch) < 128U; })) {
        errors << "error: invalid candidate identifier.\n";
        return 2;
    }
    std::string ascii(id.size(), '\0');
    std::transform(id.begin(), id.end(), ascii.begin(), [](auto ch) { return static_cast<char>(ch); });
    if (!recovery::valid_candidate_id(ascii)) {
        errors << "error: invalid candidate identifier.\n";
        return 2;
    }
    const auto result = recovery::recover(argv[2], ascii, std::filesystem::path{directory});
    if (format) return emit_report(reporting::recovery_result(argv[2], result), *format, output, errors);
    if (result.published) {
        output << "Recovery status: exported\nCandidate: " << result.plan.candidate_id
               << "\nMethod: " << recovery::Plan::method << "\nExported bytes: " << result.exported_bytes
               << "\nOutput file: " << result.filename << '\n';
        for (const auto& warning : result.plan.warnings) output << "Warning: " << warning << '\n';
        if (result.stream_integrity.digest) {
            output << "SHA-256 (exported stream): " << integrity::hex_digest(*result.stream_integrity.digest)
                   << "\nStaging SHA-256: " << integrity::name(result.staging_integrity.state) << '\n';
        }
    }
    if (!result.error) return 0;
    print_error(errors, result.error);
    if (result.cleanup && result.error.status != recovery::Status::cleanup_failure) {
        print_error(errors, result.cleanup);
    }
    return result.error.status == recovery::Status::resource_limit ? 3 : 1;
}

}  // namespace

int run_cli(int argc, const std::filesystem::path::value_type* const argv[],
            std::ostream& output, std::ostream& errors) {
    if (argc < 2) {
        errors << "error: missing command. Use --help for usage.\n";
        return 2;
    }
    const NativeView argument{argv[1]};
    const auto is_command = [argument](std::string_view ascii) {
        return ascii_equal(argument, ascii);
    };
    if (is_command("recover") || is_command("carve") || is_command("report") || is_command("verify")) {
        try {
            if (is_command("recover")) return run_recovery(argc, argv, output, errors);
            if (is_command("carve")) return run_carving(argc, argv, output, errors);
            if (is_command("report")) return run_report(argc, argv, reporting::Metadata::report, output, errors);
            return run_verify(argc, argv, output, errors);
        } catch (const std::filesystem::filesystem_error&) {
            errors << "error: cannot interpret an input or output path.\n";
            return 1;
        }
    }
    const bool info = is_command("info");
    const bool deleted = is_command("deleted");
    if (info || deleted || is_command("list")) {
        if (argc == 5 && ascii_equal(argv[3], "--format")) {
            try {
                const auto kind = info ? reporting::Metadata::info : deleted ? reporting::Metadata::deleted
                                                                            : reporting::Metadata::list;
                return run_report(argc, argv, kind, output, errors);
            } catch (const std::filesystem::filesystem_error&) {
                errors << "error: cannot interpret the image path.\n";
                return 1;
            }
        }
        if (argc != 3) {
            errors << "error: " << (info ? "info" : deleted ? "deleted" : "list")
                   << " requires exactly one image path. Use --help for usage.\n";
            return 2;
        }
        try {
            const std::filesystem::path path{argv[2]};
            if (info) return show_info(path, output, errors);
            return show_directory(path, deleted, output, errors);
        } catch (const std::filesystem::filesystem_error&) {
            errors << "error: cannot interpret the image path.\n";
            return 1;
        }
    }
    if (argc != 2) {
        errors << "error: expected exactly one argument. Use --help for usage.\n";
        return 2;
    }

    if (is_command("--help")) {
        output << "FAT32 Image Recovery\n"
                  "Usage: fat32-recovery [--help | --version | info <image> | list <image> | deleted <image>]\n"
                  "       fat32-recovery recover <image> --id <candidate> --output <directory> [--format json|text]\n"
                  "       fat32-recovery carve <image> --type <jpeg|png|all> --output <directory> [--format json|text]\n"
                  "       fat32-recovery report <image> [--format json|text] [--hash-image|--hash-volume] [--output directory]\n"
                  "       fat32-recovery verify <file> [--expected-sha256 digest] [--offset N --length N] [--format json|text]\n"
                  "\n"
                  "  --help     Show this help.\n"
                  "  --version  Show the application version.\n"
                  "  info       Inspect a read-only FAT32 volume image.\n"
                  "  list       List active files and directories recursively.\n"
                  "  deleted    List deleted file candidates (metadata only).\n"
                  "  recover    Export an eligible inferred contiguous extent.\n"
                  "  carve      Export structurally validated JPEG or PNG extents.\n"
                  "  report     Inspect FAT32 metadata and optionally hash or export a report.\n"
                  "  verify     Compute SHA-256 or compare it with a supplied digest.\n";
        return 0;
    }
    if (is_command("--version")) {
        output << "fat32-recovery " << FAT32_RECOVERY_VERSION << '\n';
        return 0;
    }

    if (!argument.empty() && argument.front() == '-') {
        errors << "error: invalid argument. Use --help for usage.\n";
    } else {
        errors << "error: unknown command. Use --help for usage.\n";
    }
    return 2;
}

}  // namespace fat32_recovery
