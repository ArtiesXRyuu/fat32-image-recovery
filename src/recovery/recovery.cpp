#include "internal.hpp"
#include "fat32_recovery/util/checked_arithmetic.hpp"

#include <algorithm>
#include <array>
#include <memory>
#include <new>
#include <utility>

namespace fat32_recovery::recovery {
namespace {

namespace fs = std::filesystem;

bool same_extent(const Plan& a, const Plan& b) noexcept {
    return a.entry_offset == b.entry_offset && a.file_size == b.file_size &&
           a.first_cluster == b.first_cluster && a.cluster_count == b.cluster_count &&
           a.last_cluster == b.last_cluster && a.first_byte == b.first_byte &&
           a.end_byte == b.end_byte && a.selected_fat == b.selected_fat &&
           a.allocation_verified == b.allocation_verified &&
           a.inactive_fats_differ == b.inactive_fats_differ;
}

}  // namespace

bool detail::same_stamp(const ImageSnapshot& a, const ImageSnapshot& b) noexcept {
    return integrity::same_snapshot(a, b);
}

Failure detail::resolve_output_path(const fs::path& requested, const fs::path& current, fs::path& absolute) {
    if (requested.empty()) {
        return {Status::invalid_output_directory, "an existing output directory is required"};
    }
    // A sentinel lets the existing path validator accept a final dot and a trailing separator.
    const auto probe = requested / "fat32-path-check";
    const auto path = probe.is_absolute() ? probe : current / probe;
    if (ImageReader::validate_path(probe) || ImageReader::validate_path(path)) {
        return {Status::unsafe_output_path, "unsupported output directory syntax"};
    }
    absolute = path.lexically_normal().parent_path();
    return {};
}

bool valid_candidate_id(std::string_view id) noexcept {
    if (id.size() != candidate_id_size || id.substr(0, 3) != "d1-") return false;
    return std::all_of(id.begin() + 3, id.end(), [](char ch) {
        return (ch >= '0' && ch <= '9') || (ch >= 'a' && ch <= 'f');
    });
}

detail::OutputResult detail::open_output(const fs::path& absolute_directory, const std::string& name) {
    if (!absolute_directory.is_absolute() ||
        ImageReader::validate_path(absolute_directory / "fat32-path-check")) {
        return {nullptr, {Status::unsafe_output_path, "output directory must be absolute and validated"}};
    }
    const auto safe = [](char ch) {
        return (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') ||
               (ch >= '0' && ch <= '9') || ch == '_' || ch == '.' || ch == '-';
    };
    if (name.empty() || name.size() > 200 || name.front() == '.' || name.back() == '.' ||
        !std::all_of(name.begin(), name.end(), safe) || ImageReader::validate_path(fs::path{name})) {
        return {nullptr, {Status::unsafe_output_path, "unsafe generated output basename"}};
    }
    return open_output_native(absolute_directory, name);
}

void detail::transfer(Result& result, Output& output, const Read& read, const Revalidate& revalidate) {
    using Buffer = std::array<std::uint8_t, 128 * 1024>;
    auto& stream = result.stream_integrity;
    auto& staging = result.staging_integrity;
    stream.length = staging.length = result.plan.file_size;
    stream.state = integrity::State::incomplete;
    integrity::Sha256 accepted_hash;
    const auto run = [&]() -> Failure {
        const std::unique_ptr<Buffer> buffer{result.plan.file_size ? new (std::nothrow) Buffer : nullptr};
        if (!buffer && result.plan.file_size) return {Status::resource_limit, "cannot allocate transfer buffer"};
        for (std::uint64_t complete = 0; complete < result.plan.file_size;) {
            const auto count = static_cast<std::size_t>(
                std::min<std::uint64_t>(buffer->size(), result.plan.file_size - complete));
            const auto offset = checked_add(result.plan.first_byte, complete);
            if (!offset) return {Status::read_failure, "stream offset overflow"};
            if (const auto error = read(offset.value, buffer->data(), count)) return error;
            std::size_t written = 0;
            while (written < count) {
                const auto write = output.write_some(buffer->data() + written, count - written);
                if (write.error) return write.error;
                if (write.count == 0 || write.count > count - written) {
                    return {Status::write_failure, "write did not make valid progress"};
                }
                if (!accepted_hash.update(buffer->data() + written, write.count)) {
                    return {Status::write_failure, "cannot hash accepted output bytes"};
                }
                stream.processed += write.count;
                written += write.count;
            }
            complete += count;
        }
        if (const auto error = output.prepare(result.plan.file_size)) return error;
        staging.state = integrity::State::incomplete;
        integrity::Sha256 staged_hash;
        while (staging.processed < staging.length) {
            const auto count = static_cast<std::size_t>(
                std::min<std::uint64_t>(buffer->size(), staging.length - staging.processed));
            if (const auto error = output.read_back(staging.processed, buffer->data(), count)) return error;
            if (!staged_hash.update(buffer->data(), count)) {
                return {Status::write_failure, "cannot hash staging object bytes"};
            }
            staging.processed += count;
        }
        stream.digest = accepted_hash.finalize();
        stream.state = integrity::State::computed;
        staging.digest = staged_hash.finalize();
        staging.expected = stream.digest;
        staging.state = staging.digest == stream.digest ? integrity::State::match : integrity::State::mismatch;
        if (staging.state == integrity::State::mismatch) {
            return {Status::write_failure, "staging digest differs from accepted output stream"};
        }
        if (const auto error = revalidate()) return error;
        if (const auto error = output.publish()) return error;
        result.published = true;
        result.exported_bytes = result.plan.file_size;
        return {};
    };

    result.error = run();
    result.cleanup = output.close();
    if (!result.error && result.cleanup) result.error = result.cleanup;
}

Result recover(const fs::path& image, std::string_view id, const fs::path& output_directory) {
    using detail::same_stamp;
    Result result;
    if (!valid_candidate_id(id)) {
        result.error = {Status::invalid_candidate, "invalid candidate identifier"};
        return result;
    }
    result.plan.candidate_id = id;
    const auto run = [&]() -> Failure {
        if (const auto error = ImageReader::validate_path(image)) {
            return {Status::image_open_failed, "invalid image path", error.native};
        }
        std::error_code ec;
        const auto current = fs::current_path(ec);
        if (ec) return {Status::image_open_failed, "cannot resolve current directory", ec};
        const auto image_path = image.is_absolute() ? image : current / image;
        auto opened = ImageReader::open(image_path);
        if (!opened) return {Status::image_open_failed, "cannot open supported image", opened.error.native};
        result.image_size = opened.reader->size();
        const auto baseline = opened.reader->snapshot();
        if (baseline.error) {
            return {Status::read_failure, "cannot verify input identity and timestamps", baseline.error.native};
        }
        if (baseline.size != opened.reader->size()) {
            return {Status::input_changed, "input length changed during open"};
        }
        const auto parsed = fat32::Volume::open(std::move(*opened.reader));
        if (!parsed.volume) {
            const auto code = parsed.error.code == fat32::ErrorCode::read_failure
                              ? Status::read_failure : Status::invalid_image;
            return {code, parsed.error.message, parsed.error.reader_error.native};
        }
        const auto& volume = *parsed.volume;
        if (const auto error = detail::make_plan(volume, id, result.plan)) return error;
        if (!same_stamp(volume.image_snapshot(), baseline)) {
            return {Status::input_changed, "input identity or timestamps changed during planning"};
        }

        fs::path absolute_output;
        if (const auto error = detail::resolve_output_path(output_directory, current, absolute_output)) return error;
        result.filename = "recovered_" + result.plan.candidate_id + ".bin";
        auto target = detail::open_output(absolute_output, result.filename);
        if (!target.output) {
            result.cleanup = target.cleanup;
            return target.error;
        }

        const auto revalidate = [&]() -> Failure {
            if (!same_stamp(volume.image_snapshot(), baseline)) {
                return {Status::input_changed, "opened input changed during extraction"};
            }
            auto reopened = ImageReader::open(image_path);
            if (!reopened || !same_stamp(reopened.reader->snapshot(), baseline)) {
                return {Status::input_changed, "image path no longer resolves to the validated input"};
            }
            const auto fresh = fat32::Volume::open(std::move(*reopened.reader));
            if (!fresh.volume) return {Status::input_changed, "cannot revalidate FAT32 volume"};
            Plan verified;
            if (const auto error = detail::make_plan(*fresh.volume, id, verified)) {
                return {Status::input_changed, error.detail, error.native};
            }
            if (!same_extent(result.plan, verified) ||
                !same_stamp(fresh.volume->image_snapshot(), baseline) ||
                !same_stamp(volume.image_snapshot(), baseline)) {
                return {Status::input_changed, "recovery extent or input changed before publication"};
            }
            return {};
        };

        if (!same_stamp(volume.image_snapshot(), baseline)) {
            result.cleanup = target.output->close();
            return {Status::input_changed, "opened input changed before extraction"};
        }
        detail::transfer(result, *target.output,
            [&](std::uint64_t offset, std::uint8_t* bytes, std::size_t count) -> Failure {
                const auto error = volume.read_volume(offset, bytes, count);
                return error ? Failure{Status::read_failure, error.message, error.reader_error.native}
                             : Failure{};
            }, revalidate);
        return result.error;
    };
    result.error = run();
    return result;
}

const char* status_text(Status status) noexcept {
    switch (status) {
    case Status::exported: return "exported";
    case Status::image_open_failed: return "image open failed";
    case Status::invalid_image: return "invalid image";
    case Status::candidate_not_found: return "candidate not found";
    case Status::invalid_candidate: return "invalid candidate";
    case Status::ambiguous_candidate: return "ambiguous candidate";
    case Status::ineligible_allocation: return "ineligible allocation";
    case Status::conflicting_extent: return "conflicting extent";
    case Status::resource_limit: return "resource limit";
    case Status::input_changed: return "input changed";
    case Status::read_failure: return "read failure";
    case Status::invalid_output_directory: return "invalid output directory";
    case Status::unsafe_output_path: return "unsafe output path";
    case Status::output_exists: return "output already exists";
    case Status::write_failure: return "write failure";
    case Status::publication_failure: return "publication failure";
    case Status::cleanup_failure: return "cleanup or durability failure";
    }
    return "unknown";
}

}  // namespace fat32_recovery::recovery
