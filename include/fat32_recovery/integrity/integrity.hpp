#pragma once

#include "fat32_recovery/integrity/sha256.hpp"
#include "fat32_recovery/io/image_reader.hpp"

namespace fat32_recovery::integrity {

enum class Scope { file, range, fat32_volume, exported_stream, staging_object };
enum class State { not_computed, computed, match, mismatch, invalid_expected_digest, incomplete, error };
enum class Issue { none, invalid_range, out_of_bounds, resource_limit, input_changed, short_read, io };

struct Result {
    Scope scope{Scope::file};
    State state{State::not_computed};
    Issue issue{Issue::none};
    std::uint64_t offset{};
    std::uint64_t length{};
    std::uint64_t processed{};
    std::optional<Digest> digest{};
    std::optional<Digest> expected{};
    ReaderError reader_error{};
};

inline constexpr std::uint64_t hash_limit = 8ULL * 1024 * 1024 * 1024;
bool same_snapshot(const ImageSnapshot& a, const ImageSnapshot& b) noexcept;
Result hash(const ImageReader& reader, Scope scope, std::uint64_t offset, std::uint64_t length,
            std::optional<std::string_view> expected = {});
const char* name(Scope value) noexcept;
const char* name(State value) noexcept;
const char* name(Issue value) noexcept;

} // namespace fat32_recovery::integrity
