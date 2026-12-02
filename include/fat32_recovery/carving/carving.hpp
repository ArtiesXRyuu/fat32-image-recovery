#pragma once

#include "fat32_recovery/fat32/volume.hpp"
#include "fat32_recovery/recovery/recovery.hpp"

#include <filesystem>
#include <string>
#include <vector>

namespace fat32_recovery::carving {

enum class Type { jpeg, png };
enum class Selection { jpeg, png, all };
enum class Validation { valid, malformed, truncated, unsupported, limited, overlap, read_failure };
enum class Allocation { unknown, free, allocated, mixed };

struct Limits {
    std::uint64_t scan_bytes{256ULL * 1024 * 1024};
    std::uint64_t candidate_bytes{16ULL * 1024 * 1024};
    std::size_t candidates{1024};
    std::uint64_t validation_bytes{128ULL * 1024 * 1024};
    std::uint64_t export_bytes{128ULL * 1024 * 1024};
};

struct Candidate {
    std::string id;
    Type type{};
    std::uint64_t start{};
    std::uint64_t end{}; // Exclusive. Unset when no validated extent was found.
    std::uint64_t length{};
    Validation validation{};
    Allocation allocation{Allocation::unknown};
    const char* detail{""};
    const char* warning{""};
    bool png_crc_mismatch{};
    static constexpr const char* method = "contiguous signature and structure";
};

struct Scan {
    std::vector<Candidate> candidates;
    std::uint64_t scanned{};
    recovery::Failure error{};
    bool attempted{};
};

struct Export {
    std::size_t candidate_index{};
    std::string filename;
    bool published{};
    std::uint64_t bytes{};
    recovery::Failure error;
    recovery::Failure cleanup;
    integrity::Result stream_integrity{integrity::Scope::exported_stream};
    integrity::Result staging_integrity{integrity::Scope::staging_object};
};

struct Result {
    Scan scan;
    std::vector<Export> exports;
    recovery::Failure error;
    std::optional<std::uint64_t> image_size;
};

Scan scan(const fat32::Volume& volume, Selection selection, Limits limits = {});
Result carve(const std::filesystem::path& image, Selection selection,
             const std::filesystem::path& output_directory, Limits limits = {});
const char* type_text(Type type) noexcept;
const char* validation_text(Validation status) noexcept;
const char* allocation_text(Allocation allocation) noexcept;

} // namespace fat32_recovery::carving
