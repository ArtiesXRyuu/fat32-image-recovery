#include "fat32_recovery/io/image_reader.hpp"

#include <array>
#include <fstream>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <winioctl.h>
#else
#include <sys/stat.h>
#endif

namespace fs = std::filesystem;
using fat32_recovery::ImageReader;
using fat32_recovery::ReaderErrc;

namespace {
constexpr int skipped = 77;
constexpr std::uint64_t sparse_offset = (std::uint64_t{1} << 31) + 17;

void require(bool condition, const char* failure) {
    if (!condition) {
        throw std::runtime_error(failure);
    }
}

ImageReader open_fixture(const fs::path& path) {
    auto result = ImageReader::open(path);
    if (!result) {
        std::cerr << "Open error category " << static_cast<int>(result.error.code)
                  << " with native code " << result.error.native.value() << '\n';
        throw std::runtime_error("Expected regular fixture to open.");
    }
    return std::move(*result.reader);
}

void textual_rejections() {
    for (const auto* text : {R"(\\.\PhysicalDrive0)", R"(\\?\GLOBALROOT\Device\Harddisk0)",
                             R"(\\.\pipe\fat32-test)", R"(\\server\share\image.img)",
                             "sample.img:stream", "../sample.img", "", "folder//sample.img"}) {
        require(ImageReader::validate_path(text).code == ReaderErrc::invalid_path,
                "Unsafe syntax was accepted.");
    }
    require(ImageReader::validate_path(fs::path{std::string("prefix\0suffix", 13)}).code ==
                ReaderErrc::invalid_path, "Embedded NUL was accepted.");
#ifdef _WIN32
    for (const auto* text : {"NUL.txt", "COM1", "AUX .txt", "C:relative.img", "image.img."}) {
        require(ImageReader::validate_path(text).code == ReaderErrc::invalid_path,
                "Unsafe Windows path was accepted.");
    }
#else
    for (const auto* text : {"/dev/null", "/./dev/sda", "/dev/disk/by-id/example",
                             "/proc/example", "/sys/example"}) {
        require(ImageReader::validate_path(text).code == ReaderErrc::invalid_path,
                "Device path was accepted.");
    }
#endif
    require(!ImageReader::validate_path("./sample.img"), "Normal relative path was rejected.");
}

void regular_reads(const fs::path& directory) {
    textual_rejections();
    auto reader = open_fixture(directory / "pattern.img");
    std::array<std::uint8_t, 4> bytes{};
    const auto nested = fs::u8path(u8"nested path/T\u00fcrk\u00e7e \u0131\u011f\u00fc\u015f\u00f6\u00e7 \u6771\u4eac.img");
    for (const auto& path : {nested, directory / nested}) {
        auto unicode = open_fixture(path);
        require(unicode.size() == 1 && !unicode.read_exact(0, bytes.data(), 1) && bytes[0] == 'U',
                "Relative or absolute nested Unicode fixture read differs.");
    }
    require(reader.size() == 8, "Pattern length is wrong.");
    require(!reader.read_exact(0, bytes.data(), 4) &&
                bytes == std::array<std::uint8_t, 4>{0x30, 0x31, 0x32, 0x33},
            "Beginning read differs.");
    require(!reader.read_exact(3, bytes.data(), 4) &&
                bytes == std::array<std::uint8_t, 4>{0x33, 0x34, 0x35, 0x36},
            "Middle read differs.");
    require(!reader.read_exact(7, bytes.data(), 1) && bytes[0] == 0x37,
            "Final byte differs.");
    require(!reader.read_exact(8, nullptr, 0), "Empty read at EOF failed.");
    require(reader.read_exact(8, bytes.data(), 1).code == ReaderErrc::out_of_bounds,
            "Positive read at EOF was accepted.");
    require(reader.read_exact(7, bytes.data(), 2).code == ReaderErrc::out_of_bounds,
            "Range beyond EOF was accepted.");
    require(reader.read_exact(9, nullptr, 0).code == ReaderErrc::invalid_offset,
            "Offset beyond EOF was accepted.");
    require(reader.read_exact(std::numeric_limits<std::uint64_t>::max(), bytes.data(), 1).code ==
                ReaderErrc::invalid_offset, "Maximum offset was accepted.");
    require(reader.read_exact(0, nullptr, 1).code == ReaderErrc::invalid_buffer_size,
            "Null positive-length buffer was accepted.");
    require(reader.read_exact(0, bytes.data(), ImageReader::max_read_size + 1).code ==
                ReaderErrc::invalid_buffer_size, "Oversized buffer request was accepted.");

    auto empty = open_fixture(directory / "empty.img");
    require(empty.size() == 0 && !empty.read_exact(0, nullptr, 0), "Empty file contract differs.");
    require(empty.read_exact(0, bytes.data(), 1).code == ReaderErrc::out_of_bounds,
            "Read from empty file was accepted.");
    require(ImageReader::open(directory / "does-not-exist.img").error.code ==
                ReaderErrc::file_not_found, "Missing file was misclassified.");
    require(ImageReader::open(directory).error.code == ReaderErrc::unsupported_file_type,
            "Directory input was misclassified.");

    auto moved = std::move(reader);
    require(!moved.read_exact(0, bytes.data(), 1) && bytes[0] == 0x30,
            "Moved reader lost the file.");
    require(reader.read_exact(0, bytes.data(), 1).code == ReaderErrc::io_failure,
            "Moved-from reader still accepts reads.");
    empty = std::move(moved);
    require(empty.size() == 8 && !empty.read_exact(7, bytes.data(), 1) && bytes[0] == 0x37,
            "Move assignment lost the file.");

    const auto truncation_fixture = directory / "truncation.img";
    auto changing = open_fixture(truncation_fixture);
    require(changing.size() == 8, "Truncation fixture has the wrong initial size.");
    fs::resize_file(truncation_fixture, 2);
    require(changing.read_exact(0, bytes.data(), 4).code == ReaderErrc::short_read,
            "External truncation was not detected as a short read.");
}

int link_setup_error(const std::error_code& error) {
#ifdef _WIN32
    const bool privilege_missing = error.category() == std::system_category() &&
                                   error.value() == ERROR_PRIVILEGE_NOT_HELD;
#else
    constexpr bool privilege_missing = false;
#endif
    const bool unavailable = privilege_missing || error == std::errc::permission_denied ||
                             error == std::errc::operation_not_permitted ||
                             error == std::errc::operation_not_supported;
    if (!unavailable) {
        throw std::system_error(error, "Unexpected synthetic symbolic link setup failure");
    }
    std::cout << "Synthetic symbolic link setup unavailable (code " << error.value() << ").\n";
    return skipped;
}

int link_checks(const fs::path& directory) {
    const auto file_link = directory / "file-link.img";
    const auto directory_link = directory / "directory-link";
    std::error_code error;
    fs::create_symlink(directory / "pattern.img", file_link, error);
    if (error) {
        return link_setup_error(error);
    }
    require(ImageReader::open(file_link).error.code == ReaderErrc::unsupported_file_type,
            "File link was not rejected.");
    fs::create_directory_symlink(directory, directory_link, error);
    if (error) {
        return link_setup_error(error);
    }
    require(ImageReader::open(directory_link / "pattern.img").error.code ==
                ReaderErrc::unsupported_file_type, "Directory link was not rejected.");
    return 0;
}

int prepare_sparse(const fs::path& path) {
#ifdef _WIN32
    const auto file = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        throw std::runtime_error("Could not open the empty sparse fixture.");
    }
    DWORD returned{};
    const bool sparse = DeviceIoControl(file, FSCTL_SET_SPARSE, nullptr, 0, nullptr, 0,
                                        &returned, nullptr) != 0;
    CloseHandle(file);
    if (!sparse) {
        return skipped;
    }
#else
    // Limit the allocation probe to one MiB before creating the large logical hole.
    {
        std::fstream probe(path, std::ios::in | std::ios::out | std::ios::binary);
        probe.seekp(1024 * 1024 - 1);
        probe.put('P');
        probe.close();
        require(static_cast<bool>(probe), "Could not write the sparse allocation probe.");
    }
    struct stat usage{};
    require(::stat(path.c_str(), &usage) == 0, "Could not inspect sparse probe allocation.");
    if (usage.st_blocks >= 1024) {
        return skipped;
    }
    fs::resize_file(path, 0);
#endif
    std::fstream output(path, std::ios::in | std::ios::out | std::ios::binary);
    static_assert(sparse_offset < static_cast<std::uint64_t>(
                      std::numeric_limits<std::streamoff>::max()));
    output.seekp(static_cast<std::streamoff>(sparse_offset));
    output.put('S');
    output.close();
    require(static_cast<bool>(output), "Could not write the large-offset marker.");
    return 0;
}

void sparse_read(const fs::path& path) {
    auto file = open_fixture(path);
    std::uint8_t bytes[2]{};
    require(file.size() == sparse_offset + 1 &&
                !file.read_exact(sparse_offset - 1, bytes, 2) && bytes[0] == 0 && bytes[1] == 0x53,
            "Large-offset sparse read differs.");
}
}  // namespace

int main(int argc, char* argv[]) {
    if (argc != 2) {
        return 1;
    }
    const std::string_view scenario{argv[1]};
    try {
        const auto directory = fs::current_path();
        if (scenario == "regular") {
            regular_reads(directory);
        } else if (scenario == "links") {
            return link_checks(directory);
        } else if (scenario == "prepare_sparse") {
            return prepare_sparse(directory / "sparse.img");
        } else if (scenario == "sparse") {
            sparse_read(directory / "sparse.img");
        } else {
            return 1;
        }
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
