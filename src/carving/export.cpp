#include "internal.hpp"
#include "../recovery/internal.hpp"

#include <utility>

namespace fat32_recovery::carving {
namespace {

namespace fs = std::filesystem;
namespace output = recovery::detail;
using recovery::Failure;
using recovery::Status;

} // namespace

Export detail::export_candidate(const fat32::Volume& volume, const ImageSnapshot& baseline,
                                const fs::path& image, const Candidate& candidate,
                                std::size_t index, const fs::path& directory) {
    Export result{};
    result.candidate_index = index;
    result.filename = std::string("carved_") + type_text(candidate.type) + "_" + std::to_string(candidate.start)
                    + (candidate.type == Type::jpeg ? ".jpg" : ".png");
    if (!output::same_stamp(volume.image_snapshot(), baseline)) {
        result.error = {Status::input_changed, "input changed before carving export"};
        return result;
    }
    auto target = output::open_output(directory, result.filename);
    if (!target.output) {
        result.error = target.error;
        result.cleanup = target.cleanup;
        return result;
    }
    if (!output::same_stamp(volume.image_snapshot(), baseline)) {
        result.error = {Status::input_changed, "input changed before staged transfer"};
        result.cleanup = target.output->close();
        return result;
    }
    recovery::Result transfer;
    transfer.plan.first_byte = candidate.start;
    transfer.plan.file_size = candidate.length;
    output::transfer(transfer, *target.output,
        [&](std::uint64_t offset, std::uint8_t* data, std::size_t size) -> Failure {
            const auto failure = volume.read_volume(offset, data, size);
            return failure ? Failure{Status::read_failure, failure.message, failure.reader_error.native} : Failure{};
        }, [&]() -> Failure {
            const auto reopened = ImageReader::open(image);
            if (!reopened || !output::same_stamp(reopened.reader->snapshot(), baseline) ||
                !output::same_stamp(volume.image_snapshot(), baseline)) {
                return {Status::input_changed, "input identity or metadata changed before publication"};
            }
            auto budget = candidate.length;
            detail::Cursor cursor(volume, candidate.start, candidate.end, candidate.length, budget);
            const auto checked = detail::validate(candidate.type, cursor);
            if (checked.status == Validation::read_failure) {
                return {Status::read_failure, checked.detail, cursor.io_error().reader_error.native};
            }
            if (checked.status != Validation::valid || cursor.position() != candidate.end ||
                !output::same_stamp(volume.image_snapshot(), baseline)) {
                return {Status::input_changed, "candidate structure or input changed before publication"};
            }
            return {};
        });
    result.published = transfer.published;
    result.bytes = transfer.exported_bytes;
    result.error = transfer.error;
    result.cleanup = transfer.cleanup;
    result.stream_integrity = transfer.stream_integrity;
    result.staging_integrity = transfer.staging_integrity;
    return result;
}

Result carve(const fs::path& image, Selection selection, const fs::path& directory, Limits requested) {
    Result result;
    const auto run = [&]() -> Failure {
        if (ImageReader::validate_path(image)) return {Status::image_open_failed, "invalid image path"};
        std::error_code ec;
        const auto current = fs::current_path(ec);
        if (ec) return {Status::image_open_failed, "cannot resolve image path", ec};
        const auto path = image.is_absolute() ? image : current / image;
        auto input = ImageReader::open(path);
        if (!input) return {Status::image_open_failed, "cannot open regular image", input.error.native};
        result.image_size = input.reader->size();
        const auto baseline = input.reader->snapshot();
        if (baseline.error) return {Status::read_failure, "cannot identify image", baseline.error.native};
        if (baseline.size != input.reader->size()) return {Status::input_changed, "input length changed during open"};
        const auto parsed = fat32::Volume::open(std::move(*input.reader));
        if (!parsed.volume) {
            const auto status = parsed.error.code == fat32::ErrorCode::read_failure
                              ? Status::read_failure : Status::invalid_image;
            return {status, parsed.error.message, parsed.error.reader_error.native};
        }
        fs::path absolute_output;
        if (const auto error = output::resolve_output_path(directory, current, absolute_output)) return error;
        if (const auto error = output::verify_output_directory(absolute_output)) return error;
        const auto limits = detail::bounded(requested);
        result.scan = scan(*parsed.volume, selection, limits);
        if (result.scan.error) return result.scan.error;
        if (!output::same_stamp(parsed.volume->image_snapshot(), baseline)) {
            return {Status::input_changed, "input changed during carving scan"};
        }
        auto remaining = limits.export_bytes;
        Failure first_failure{};
        for (std::size_t index = 0; index < result.scan.candidates.size(); ++index) {
            const auto& candidate = result.scan.candidates[index];
            if (candidate.validation != Validation::valid) continue;
            if (candidate.length > remaining) return {Status::resource_limit, "aggregate export byte limit"};
            remaining -= candidate.length;
            auto exported = detail::export_candidate(*parsed.volume, baseline, path, candidate, index,
                                                      absolute_output);
            const auto error = exported.error;
            result.exports.push_back(std::move(exported));
            if (error.status == Status::input_changed || error.status == Status::unsafe_output_path) return error;
            if (!first_failure && error) first_failure = error;
        }
        return first_failure;
    };
    result.error = run();
    return result;
}

} // namespace fat32_recovery::carving
