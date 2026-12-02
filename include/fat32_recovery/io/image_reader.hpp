#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <system_error>

namespace fat32_recovery {

enum class ReaderErrc {
    none,
    file_not_found,
    permission_denied,
    unsupported_file_type,
    invalid_path,
    invalid_offset,
    out_of_bounds,
    integer_overflow,
    short_read,
    io_failure,
    invalid_buffer_size
};

struct ReaderError {
    ReaderErrc code{ReaderErrc::none};
    std::error_code native{};

    explicit operator bool() const noexcept { return code != ReaderErrc::none; }
};

struct ImageOpenResult;

struct ImageSnapshot {
    // Native file identity and modification/change timestamps.
    std::array<std::uint64_t, 8> stamp{};
    std::uint64_t size{};
    ReaderError error;
};

class ImageReader {
public:
    static constexpr std::size_t max_read_size = 1024 * 1024;

    ~ImageReader();
    ImageReader(const ImageReader&) = delete;
    ImageReader& operator=(const ImageReader&) = delete;
    ImageReader(ImageReader&& other) noexcept;
    ImageReader& operator=(ImageReader&& other) noexcept;

    // Performs syntax checks only and does not open the path.
    static ReaderError validate_path(const std::filesystem::path& path) noexcept;
    static ImageOpenResult open(const std::filesystem::path& path);

    // Size captured from the verified file handle at open time.
    [[nodiscard]] std::uint64_t size() const noexcept { return size_; }
    [[nodiscard]] ImageSnapshot snapshot() const noexcept;

    // The caller supplies length writable bytes and serializes calls on an instance.
    // A failed I/O operation may leave a partial prefix in the buffer.
    [[nodiscard]] ReaderError read_exact(std::uint64_t offset, std::uint8_t* buffer,
                                         std::size_t length) const noexcept;

private:
    static constexpr std::intptr_t invalid_handle = -1;
    ImageReader(std::intptr_t handle, std::uint64_t size) noexcept;

    std::intptr_t handle_;
    std::uint64_t size_;
};

struct ImageOpenResult {
    std::optional<ImageReader> reader;
    ReaderError error;

    explicit operator bool() const noexcept { return reader.has_value(); }
};

}  // namespace fat32_recovery
