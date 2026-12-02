#include "internal.hpp"

#include <algorithm>
#include <memory>
#include <new>

namespace fat32_recovery::carving {

Limits detail::bounded(Limits requested) noexcept {
    const Limits cap;
    return {std::min(requested.scan_bytes, cap.scan_bytes), std::min(requested.candidate_bytes, cap.candidate_bytes),
            std::min(requested.candidates, cap.candidates), std::min(requested.validation_bytes, cap.validation_bytes),
            std::min(requested.export_bytes, cap.export_bytes)};
}

namespace {

Allocation observe(const fat32::Volume& volume, const Candidate& candidate) {
    const auto& geometry = volume.geometry();
    constexpr std::uint64_t cluster_sample_cap = 64;
    const auto first = (candidate.start - geometry.data_offset) / geometry.cluster_bytes;
    const auto last = (candidate.end - 1 - geometry.data_offset) / geometry.cluster_bytes;
    if (last >= geometry.cluster_count || last - first >= cluster_sample_cap) return Allocation::unknown;
    bool free = false;
    bool allocated = false;
    for (auto relative = first; relative <= last; ++relative) {
        const auto fat = volume.fat_entry(static_cast<std::uint32_t>(relative + 2));
        if (fat.error || (geometry.mirrored && fat.entry.differing_copies != 0)) return Allocation::unknown;
        switch (fat.entry.state) {
        case fat32::EntryState::free: free = true; break;
        case fat32::EntryState::next:
        case fat32::EntryState::end_of_chain: allocated = true; break;
        default: return Allocation::unknown;
        }
    }
    if (free && allocated) return Allocation::mixed;
    return free ? Allocation::free : Allocation::allocated;
}

} // namespace

Scan scan(const fat32::Volume& volume, Selection selection, Limits requested) {
    Scan result;
    result.attempted = true;
    const auto limits = detail::bounded(requested);
    const auto& geometry = volume.geometry();
    const auto first = geometry.data_offset;
    const auto available = geometry.volume_bytes - first;
    const auto stop = first + std::min(available, limits.scan_bytes);
    std::uint64_t accepted_end = first;
    auto budget = limits.validation_bytes;
    std::uint64_t window = 0;
    using Block = std::array<std::uint8_t, 64 * 1024>;
    const std::unique_ptr<Block> block{new (std::nothrow) Block};
    if (!block) {
        result.error = {recovery::Status::resource_limit, "cannot allocate scan block"};
        return result;
    }
    constexpr std::uint64_t png = 0x89504E470D0A1A0AULL;
    for (auto pos = first; pos < stop;) {
        const auto count = static_cast<std::size_t>(std::min<std::uint64_t>(block->size(), stop - pos));
        if (const auto error = volume.read_volume(pos, block->data(), count)) {
            result.error = {recovery::Status::read_failure, "cannot read scan block", error.reader_error.native};
            return result;
        }
        for (std::size_t index = 0; index < count; ++index) {
            window = (window << 8U) | (*block)[index];
            ++result.scanned;
            const bool jpeg = selection != Selection::png && result.scanned >= 2 &&
                              (window & 0xFFFFU) == 0xFFD8U;
            const bool png_match = selection != Selection::jpeg && result.scanned >= 8 && window == png;
            if (!jpeg && !png_match) continue;
            if (result.candidates.size() >= limits.candidates) {
                result.error = {recovery::Status::resource_limit, "signature count limit"};
                return result;
            }
            Candidate candidate;
            candidate.type = jpeg ? Type::jpeg : Type::png;
            candidate.start = pos + index - (jpeg ? 1U : 7U);
            candidate.id = std::string(type_text(candidate.type)) + "-" + std::to_string(candidate.start);
            detail::Cursor cursor(volume, candidate.start, geometry.volume_bytes, limits.candidate_bytes, budget);
            const auto checked = detail::validate(candidate.type, cursor);
            candidate.validation = checked.status;
            candidate.detail = checked.detail;
            candidate.png_crc_mismatch = checked.png_crc_mismatch;
            if (checked.status == Validation::valid) {
                candidate.warning = "framing only; decoded content and origin remain unverified";
                candidate.end = cursor.position();
                candidate.length = candidate.end - candidate.start;
                if (candidate.start < accepted_end) {
                    candidate.validation = Validation::overlap;
                    candidate.detail = "overlaps an earlier structurally validated extent";
                } else {
                    accepted_end = candidate.end;
                    candidate.allocation = observe(volume, candidate);
                }
            }
            result.candidates.push_back(std::move(candidate));
            if (checked.status == Validation::read_failure) {
                result.error = {recovery::Status::read_failure, checked.detail, cursor.io_error().reader_error.native};
                return result;
            }
            if (checked.status == Validation::limited && budget == 0) {
                result.error = {recovery::Status::resource_limit, "aggregate validation byte limit"};
                return result;
            }
        }
        pos += count;
    }
    if (result.scanned < available) {
        result.error = {recovery::Status::resource_limit, "scan range limit"};
    }
    return result;
}

const char* type_text(Type type) noexcept { return type == Type::jpeg ? "jpeg" : "png"; }

const char* validation_text(Validation status) noexcept {
    switch (status) {
    case Validation::valid: return "STRUCTURALLY_VALIDATED";
    case Validation::malformed: return "MALFORMED";
    case Validation::truncated: return "TRUNCATED";
    case Validation::unsupported: return "UNSUPPORTED";
    case Validation::limited: return "RESOURCE_LIMIT";
    case Validation::overlap: return "OVERLAPPING";
    case Validation::read_failure: return "READ_FAILURE";
    }
    return "UNKNOWN";
}

const char* allocation_text(Allocation allocation) noexcept {
    switch (allocation) {
    case Allocation::unknown: return "unknown";
    case Allocation::free: return "free in selected FAT";
    case Allocation::allocated: return "allocated in selected FAT";
    case Allocation::mixed: return "mixed free and allocated";
    }
    return "unknown";
}
} // namespace fat32_recovery::carving
