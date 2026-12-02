#include "internal.hpp"

#include <chrono>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <utility>

namespace {
namespace carve = fat32_recovery::carving;
using fat32_recovery::ImageReader;
using fat32_recovery::fat32::Volume;
using fat32_recovery::recovery::Status;

void require(bool good, const char* message) {
    if (!good) throw std::runtime_error(message);
}

void limits_and_read_errors() {
    auto reader = ImageReader::open("bounded.img");
    require(static_cast<bool>(reader), "open synthetic image");
    const auto parsed = Volume::open(std::move(*reader.reader));
    require(parsed.volume.has_value(), "parse synthetic image");
    const auto& volume = *parsed.volume;
    const auto initial = volume.image_snapshot();
    require(!initial.error, "snapshot synthetic image");
    const auto scan = [&](carve::Limits limits) { return carve::scan(volume, carve::Selection::all, limits); };
    const auto complete = scan({});
    require(!complete.error && complete.candidates.size() == 2 &&
            complete.candidates[0].validation == carve::Validation::valid &&
            complete.candidates[1].validation == carve::Validation::valid, "two valid extents");
    require(complete.candidates[0].allocation == carve::Allocation::allocated &&
            complete.candidates[1].allocation == carve::Allocation::free, "distinct current FAT observations");
    carve::Limits small;
    small.scan_bytes = 100;
    const auto range = scan(small);
    require(range.error.status == Status::resource_limit && range.scanned == 100, "scan range cap");
    small = {};
    small.candidates = 1;
    require(scan(small).error.status == Status::resource_limit, "signature cap");
    small = {};
    small.validation_bytes = 1;
    require(scan(small).error.status == Status::resource_limit, "aggregate validation cap");
    small = {};
    small.candidate_bytes = 20;
    const auto capped = scan(small);
    require(!capped.error && capped.candidates[0].validation == carve::Validation::limited &&
            capped.candidates[1].validation == carve::Validation::limited, "per-candidate cap");
    small = {};
    small.export_bytes = complete.candidates[0].length;
    const auto batch = carve::carve("bounded.img", carve::Selection::all, "output", small);
    require(batch.error.status == Status::resource_limit && batch.exports.size() == 1 &&
            batch.exports[0].published &&
            std::filesystem::file_size(std::filesystem::path{"output"} / batch.exports[0].filename)
                == complete.candidates[0].length, "batch cap preserves earlier publication");
    const auto changed_output = std::filesystem::current_path() / "changed-output";
    require(std::filesystem::create_directory(changed_output), "create changed-input output fixture");
    const auto original_time = std::filesystem::last_write_time("bounded.img");
    std::filesystem::last_write_time("bounded.img", original_time + std::chrono::seconds{2});
    const auto changed = carve::detail::export_candidate(volume, initial, "bounded.img",
                                                        complete.candidates[0], 0, changed_output);
    require(changed.error.status == Status::input_changed && !changed.published &&
            std::filesystem::is_empty(changed_output), "same-size source metadata change blocked export");
    // This disposable core-test image is the only fixture intentionally shortened by this test.
    std::filesystem::resize_file("bounded.img", volume.geometry().data_offset + 29);
    require(scan({}).error.status == Status::read_failure, "scanner did not propagate short read");
}
} // namespace

int main() {
    try {
        constexpr std::uint8_t answer[]{'1','2','3','4','5','6','7','8','9'};
        auto crc = carve::detail::crc_update(0xFFFFFFFFU, answer, 3);
        crc = carve::detail::crc_update(crc, answer + 3, 6);
        require((crc ^ 0xFFFFFFFFU) == 0xCBF43926U, "known PNG CRC-32 vector");
        limits_and_read_errors();
        std::cout << "CRC-32, bounded scanner, short read and export budget passed.\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
