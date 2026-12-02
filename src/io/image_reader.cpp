#include "fat32_recovery/io/image_reader.hpp"
#include "fat32_recovery/util/checked_arithmetic.hpp"
#include "image_reader_native.hpp"

#include <string_view>
#include <utility>

namespace fat32_recovery {
namespace {

#ifdef _WIN32
constexpr bool ascii_letter(wchar_t ch) noexcept {
    return (ch >= L'A' && ch <= L'Z') || (ch >= L'a' && ch <= L'z');
}

bool is_reserved_name(std::wstring_view component) noexcept {
    auto stem = component.substr(0, component.find(L'.'));
    while (!stem.empty() && stem.back() == L' ') {
        stem.remove_suffix(1);
    }
    wchar_t upper[7]{};
    if (stem.size() > 7) {
        return false;
    }
    for (std::size_t i = 0; i < stem.size(); ++i) {
        const auto ch = stem[i];
        upper[i] = ch >= L'a' && ch <= L'z' ? static_cast<wchar_t>(ch - L'a' + L'A') : ch;
    }
    const std::wstring_view name{upper, stem.size()};
    if (name == L"CON" || name == L"PRN" || name == L"AUX" || name == L"NUL" ||
        name == L"CONIN$" || name == L"CONOUT$") {
        return true;
    }
    return name.size() == 4 && (name.substr(0, 3) == L"COM" || name.substr(0, 3) == L"LPT") &&
           ((name[3] >= L'0' && name[3] <= L'9') ||
            name[3] == L'\u00B9' || name[3] == L'\u00B2' || name[3] == L'\u00B3');
}
#endif

}  // namespace

ReaderError ImageReader::validate_path(const std::filesystem::path& path) noexcept {
    using Char = std::filesystem::path::value_type;
    const std::basic_string_view<Char> text{path.native()};
    if (text.empty() || text.find(Char{}) != text.npos) {
        return {ReaderErrc::invalid_path};
    }

    std::size_t start = 0;
#ifdef _WIN32
    const bool drive = text.size() >= 2 && ascii_letter(text[0]) && text[1] == L':';
    constexpr std::wstring_view separators = L"/\\";
    if (drive) {
        if (text.size() < 3 || separators.find(text[2]) == separators.npos) {
            return {ReaderErrc::invalid_path};
        }
        start = 3;
    } else if (separators.find(text.front()) != separators.npos) {
        return {ReaderErrc::invalid_path};
    }
    if (text.find_first_of(L":*?\"<>|", start) != text.npos) {
        return {ReaderErrc::invalid_path};
    }
#else
    constexpr std::string_view separators = "/";
    if (text.find_first_of(":\\") != text.npos) {
        return {ReaderErrc::invalid_path};
    }
    if (text.front() == '/') {
        start = 1;
    }
#endif

#ifndef _WIN32
    const bool absolute_path = start != 0;
    bool first_component = true;
#endif
    for (;;) {
        const auto end = text.find_first_of(separators, start);
        const auto component = text.substr(start, end == text.npos ? end : end - start);
        if (component.empty() || (component.size() == 2 &&
                component[0] == Char{'.'} && component[1] == Char{'.'})) {
            return {ReaderErrc::invalid_path};
        }
        const bool dot = component.size() == 1 && component.front() == Char{'.'};
        if (dot && end == text.npos) {
            return {ReaderErrc::unsupported_file_type};
        }
#ifdef _WIN32
        if (!dot && (component.back() == L'.' || component.back() == L' ' ||
                     is_reserved_name(component))) {
            return {ReaderErrc::invalid_path};
        }
        for (const wchar_t ch : component) {
            if (ch < 32) {
                return {ReaderErrc::invalid_path};
            }
        }
#else
        if (absolute_path && first_component &&
            (component == "dev" || component == "proc" || component == "sys")) {
            return {ReaderErrc::invalid_path};
        }
        if (!dot) {
            first_component = false;
        }
#endif
        if (end == text.npos) {
            return {};
        }
        start = end + 1;
    }
}

ImageOpenResult ImageReader::open(const std::filesystem::path& path) {
    if (const auto error = validate_path(path)) {
        return {std::nullopt, error};
    }
    auto absolute_path = path;
    if (!path.is_absolute()) {
        std::error_code error;
        const auto current = std::filesystem::current_path(error);
        if (error) {
            const auto code = error == std::errc::permission_denied
                                  ? ReaderErrc::permission_denied : ReaderErrc::io_failure;
            return {std::nullopt, {code, error}};
        }
        absolute_path = current / path;
    }
    if (const auto error = validate_path(absolute_path)) {
        return {std::nullopt, error};
    }
    const auto result = detail::open_native(absolute_path.lexically_normal());
    if (result.error) {
        return {std::nullopt, result.error};
    }
    return {ImageReader{result.handle, result.size}, {}};
}

ImageReader::ImageReader(std::intptr_t handle, std::uint64_t size) noexcept
    : handle_{handle}, size_{size} {}

ImageReader::~ImageReader() {
    if (handle_ != invalid_handle) {
        detail::close_native(handle_);
    }
}

ImageReader::ImageReader(ImageReader&& other) noexcept
    : handle_{std::exchange(other.handle_, invalid_handle)}, size_{std::exchange(other.size_, 0)} {}

ImageReader& ImageReader::operator=(ImageReader&& other) noexcept {
    ImageReader incoming{std::move(other)};
    std::swap(handle_, incoming.handle_);
    std::swap(size_, incoming.size_);
    return *this;
}

ImageSnapshot ImageReader::snapshot() const noexcept {
    if (handle_ == invalid_handle) {
        return {{}, 0, {ReaderErrc::io_failure}};
    }
    return detail::snapshot_native(handle_);
}

ReaderError ImageReader::read_exact(std::uint64_t offset, std::uint8_t* buffer,
                                    std::size_t length) const noexcept {
    if (handle_ == invalid_handle) {
        return {ReaderErrc::io_failure};
    }
    if (offset > size_) {
        return {ReaderErrc::invalid_offset};
    }
    if (length > max_read_size || (length != 0 && buffer == nullptr)) {
        return {ReaderErrc::invalid_buffer_size};
    }
    const auto count = checked_integer_cast<std::uint64_t>(length);
    if (!count) {
        return {ReaderErrc::integer_overflow};
    }
    if (!range_within(offset, count.value, size_)) {
        return {ReaderErrc::out_of_bounds};
    }
    return length == 0 ? ReaderError{} : detail::read_native(handle_, offset, buffer, length);
}

}  // namespace fat32_recovery
