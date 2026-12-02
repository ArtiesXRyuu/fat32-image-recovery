#pragma once

#include "fat32_recovery/integrity/integrity.hpp"

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

namespace fat32_recovery::recovery {

enum class Status {
    exported, image_open_failed, invalid_image, candidate_not_found, invalid_candidate,
    ambiguous_candidate, ineligible_allocation, conflicting_extent, resource_limit,
    input_changed, read_failure, invalid_output_directory, unsafe_output_path,
    output_exists, write_failure, publication_failure, cleanup_failure
};

struct Failure {
    Status status{Status::exported};
    const char* detail{""};
    std::error_code native{};
    explicit operator bool() const noexcept { return status != Status::exported; }
};

struct Plan {
    std::string candidate_id;
    std::uint64_t entry_offset{};
    std::uint64_t file_size{};
    std::uint32_t first_cluster{};
    std::uint32_t cluster_count{};
    std::uint32_t last_cluster{};
    std::uint64_t first_byte{};
    std::uint64_t end_byte{};
    unsigned selected_fat{};
    bool allocation_verified{};
    bool inactive_fats_differ{};
    std::vector<std::string> warnings;
    static constexpr const char* method = "contiguous inference";
};

struct Result {
    Plan plan;
    std::string filename;
    std::uint64_t exported_bytes{};
    bool published{};
    Failure error;
    Failure cleanup;
    std::optional<std::uint64_t> image_size;
    integrity::Result stream_integrity{integrity::Scope::exported_stream};
    integrity::Result staging_integrity{integrity::Scope::staging_object};
};

inline constexpr std::size_t candidate_id_size = 150;
bool valid_candidate_id(std::string_view id) noexcept;
Result recover(const std::filesystem::path& image, std::string_view id,
               const std::filesystem::path& output_directory);
const char* status_text(Status status) noexcept;

}  // namespace fat32_recovery::recovery
