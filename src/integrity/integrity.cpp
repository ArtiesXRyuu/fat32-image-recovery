#include "fat32_recovery/integrity/integrity.hpp"
#include "fat32_recovery/util/checked_arithmetic.hpp"

#include <algorithm>
#include <memory>
#include <new>

namespace fat32_recovery::integrity {

bool same_snapshot(const ImageSnapshot& a, const ImageSnapshot& b) noexcept {
    return !a.error && !b.error && a.size == b.size && a.stamp == b.stamp;
}

Result hash(const ImageReader& reader, Scope scope, std::uint64_t offset, std::uint64_t length,
            std::optional<std::string_view> expected) {
    Result result{};
    result.scope = scope;
    result.offset = offset;
    result.length = length;
    if (expected) {
        Digest digest{};
        if (!parse_digest(*expected, digest)) {
            result.state = State::invalid_expected_digest;
            return result;
        }
        result.expected = digest;
    }
    const auto stop = checked_add(offset, length);
    if (!stop || (scope != Scope::file && scope != Scope::range && scope != Scope::fat32_volume) ||
        (scope == Scope::file && (offset != 0 || length != reader.size())) ||
        (scope == Scope::fat32_volume && offset != 0)) {
        result.state = State::error;
        result.issue = Issue::invalid_range;
        return result;
    }
    if (stop.value > reader.size()) {
        result.state = State::error;
        result.issue = Issue::out_of_bounds;
        return result;
    }
    if (length > hash_limit) {
        result.state = State::incomplete;
        result.issue = Issue::resource_limit;
        return result;
    }
    const auto baseline = reader.snapshot();
    if (baseline.error) {
        result.state = State::error;
        result.issue = Issue::io;
        result.reader_error = baseline.error;
        return result;
    }
    if (baseline.size != reader.size()) {
        result.state = State::incomplete;
        result.issue = Issue::input_changed;
        return result;
    }
    Sha256 sha;
    using Buffer = std::array<std::uint8_t, 128 * 1024>;
    const std::unique_ptr<Buffer> buffer{new (std::nothrow) Buffer};
    if (!buffer) {
        result.state = State::incomplete;
        result.issue = Issue::resource_limit;
        return result;
    }
    while (result.processed < length) {
        const auto count = static_cast<std::size_t>(std::min<std::uint64_t>(buffer->size(), length-result.processed));
        if (const auto error = reader.read_exact(offset+result.processed, buffer->data(), count)) {
            result.reader_error = error;
            result.state = State::incomplete;
            result.issue = error.code == ReaderErrc::short_read ? Issue::short_read : Issue::io;
            return result;
        }
        if (!sha.update(buffer->data(), count)) {
            result.state = State::error;
            result.issue = Issue::invalid_range;
            return result;
        }
        result.processed += count;
    }
    if (!same_snapshot(baseline, reader.snapshot())) {
        result.state = State::incomplete;
        result.issue = Issue::input_changed;
        return result;
    }
    result.digest = sha.finalize();
    result.state = !result.expected ? State::computed :
                   *result.digest == *result.expected ? State::match : State::mismatch;
    return result;
}

const char* name(Scope value) noexcept {
    switch (value) {
    case Scope::file: return "COMPLETE_REGULAR_FILE";
    case Scope::range: return "BYTE_RANGE";
    case Scope::fat32_volume: return "FAT32_VOLUME";
    case Scope::exported_stream: return "EXPORTED_STREAM";
    case Scope::staging_object: return "STAGING_OBJECT";
    }
    return "UNKNOWN";
}
const char* name(State value) noexcept {
    switch (value) {
    case State::not_computed: return "NOT_COMPUTED";
    case State::computed: return "COMPUTED";
    case State::match: return "MATCH";
    case State::mismatch: return "MISMATCH";
    case State::invalid_expected_digest: return "INVALID_EXPECTED_DIGEST";
    case State::incomplete: return "INCOMPLETE";
    case State::error: return "ERROR";
    }
    return "ERROR";
}
const char* name(Issue value) noexcept {
    switch (value) {
    case Issue::none: return "";
    case Issue::invalid_range: return "invalid range";
    case Issue::out_of_bounds: return "range extends beyond file";
    case Issue::resource_limit: return "hash byte limit";
    case Issue::input_changed: return "input changed or could not be revalidated";
    case Issue::short_read: return "short read";
    case Issue::io: return "I/O failure";
    }
    return "I/O failure";
}
} // namespace fat32_recovery::integrity
