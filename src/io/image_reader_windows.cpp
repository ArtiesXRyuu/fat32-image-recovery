#include "image_reader_native.hpp"
#include "windows_handles.hpp"
#include "fat32_recovery/util/checked_arithmetic.hpp"

#include <cstring>
#include <string_view>
#include <utility>

namespace fat32_recovery::detail::windows {

ReaderError windows_error(DWORD value) noexcept {
    const auto error = std::error_code{static_cast<int>(value), std::system_category()};
    switch (value) {
    case ERROR_FILE_NOT_FOUND:
    case ERROR_PATH_NOT_FOUND: return {ReaderErrc::file_not_found, error};
    case ERROR_ACCESS_DENIED:
    case ERROR_SHARING_VIOLATION: return {ReaderErrc::permission_denied, error};
    case ERROR_DIRECTORY:
    case ERROR_CANT_ACCESS_FILE:
    case ERROR_REPARSE_POINT_ENCOUNTERED: return {ReaderErrc::unsupported_file_type, error};
    case ERROR_INVALID_NAME:
    case ERROR_BAD_PATHNAME:
    case ERROR_FILENAME_EXCED_RANGE: return {ReaderErrc::invalid_path, error};
    default: return {ReaderErrc::io_failure, error};
    }
}

ReaderError inspect_handle(HANDLE handle, bool directory, bool allow_cloud) noexcept {
    if (GetFileType(handle) != FILE_TYPE_DISK) {
        return {ReaderErrc::unsupported_file_type};
    }
    FILE_ATTRIBUTE_TAG_INFO info{};
    if (!GetFileInformationByHandleEx(handle, FileAttributeTagInfo, &info, sizeof(info))) {
        return windows_error(GetLastError());
    }
    const DWORD unavailable = FILE_ATTRIBUTE_OFFLINE | FILE_ATTRIBUTE_RECALL_ON_OPEN |
                              FILE_ATTRIBUTE_RECALL_ON_DATA_ACCESS;
    const bool is_directory = (info.FileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
    const bool is_reparse = (info.FileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0;
    const bool cloud_directory = directory && allow_cloud &&
        (info.ReparseTag & ~static_cast<DWORD>(IO_REPARSE_TAG_CLOUD_MASK)) == IO_REPARSE_TAG_CLOUD;
    if (is_directory != directory || (info.FileAttributes & unavailable) != 0 ||
        (is_reparse && !cloud_directory)) {
        return {ReaderErrc::unsupported_file_type};
    }
    return {};
}

static bool is_volume_root(HANDLE handle) noexcept {
    wchar_t name[64]{};
    const auto length = GetFinalPathNameByHandleW(
        handle, name, static_cast<DWORD>(sizeof(name) / sizeof(name[0])),
        FILE_NAME_OPENED | VOLUME_NAME_GUID);
    if (length == 0 || length >= sizeof(name) / sizeof(name[0])) {
        return false;
    }
    const std::wstring_view path{name, length};
    constexpr std::wstring_view prefix = LR"(\\?\Volume{)";
    constexpr std::wstring_view suffix = LR"(}\)";
    return path.size() >= prefix.size() + suffix.size() &&
           path.substr(0, prefix.size()) == prefix &&
           path.find_first_of(L"\\/", prefix.size()) == path.size() - 1 &&
           path.substr(path.size() - suffix.size()) == suffix;
}

Child open_child(HANDLE parent, const std::wstring& component, bool directory,
                 ACCESS_MASK extra_access, ULONG share, bool allow_cloud) noexcept {
    // Only a single validated segment is passed relative to an already opened directory.
    if (component.size() > std::numeric_limits<USHORT>::max() / sizeof(wchar_t)) {
        return {nullptr, {ReaderErrc::invalid_path}};
    }
    const auto bytes = static_cast<USHORT>(component.size() * sizeof(wchar_t));
    UNICODE_STRING name{bytes, bytes, const_cast<wchar_t*>(component.data())};
    OBJECT_ATTRIBUTES attributes{};
    InitializeObjectAttributes(&attributes, &name, OBJ_CASE_INSENSITIVE | OBJ_DONT_REPARSE,
                               parent, nullptr);

    IO_STATUS_BLOCK status_block{};
    HANDLE raw_handle{};
    const ACCESS_MASK access = FILE_READ_ATTRIBUTES | SYNCHRONIZE | extra_access |
                               (directory ? FILE_LIST_DIRECTORY : FILE_READ_DATA);
    // FILE_DIRECTORY_FILE is incompatible with this no-reparse/no-recall open.
    // The opened handle is checked for the expected directory or file type below.
    const ULONG options = FILE_OPEN_REPARSE_POINT | FILE_OPEN_NO_RECALL | FILE_SYNCHRONOUS_IO_NONALERT;
    const auto status = NtCreateFile(
        &raw_handle, access, &attributes, &status_block, nullptr, 0,
        share, FILE_OPEN, options, nullptr, 0);
    if (status < 0) {
        return {nullptr, windows_error(RtlNtStatusToDosError(status))};
    }
    Handle handle{raw_handle};
    if (const auto error = inspect_handle(handle.get(), directory, allow_cloud)) {
        return {nullptr, error};
    }
    return {std::move(handle), {}};
}

Child open_root(const std::filesystem::path& absolute_path) {
    auto root_name = absolute_path.root_path().wstring();
    if (root_name.size() != 3) {
        return {nullptr, {ReaderErrc::invalid_path}};
    }
    root_name.back() = L'\\';
    const auto drive = GetDriveTypeW(root_name.c_str());
    if (drive != DRIVE_FIXED && drive != DRIVE_REMOVABLE) {
        return {nullptr, {ReaderErrc::unsupported_file_type}};
    }

    const HANDLE raw_root = CreateFileW(
        root_name.c_str(), FILE_LIST_DIRECTORY | FILE_READ_ATTRIBUTES | SYNCHRONIZE,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
        FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT | FILE_FLAG_OPEN_NO_RECALL,
        nullptr);
    if (raw_root == INVALID_HANDLE_VALUE) {
        return {nullptr, windows_error(GetLastError())};
    }
    Handle parent{raw_root};
    if (const auto error = inspect_handle(parent.get(), true)) {
        return {nullptr, error};
    }
    if (!is_volume_root(parent.get())) {
        return {nullptr, {ReaderErrc::unsupported_file_type}};
    }
    return {std::move(parent), {}};
}

}  // namespace fat32_recovery::detail::windows

namespace fat32_recovery::detail {
using windows::windows_error;

NativeOpenResult open_native(const std::filesystem::path& absolute_path) {
    auto root = windows::open_root(absolute_path);
    if (root.error) return {-1, 0, root.error};
    auto parent = std::move(root.handle);

    const auto child_path = absolute_path.relative_path();
    for (auto component = child_path.begin(); component != child_path.end();) {
        const auto name = component->native();
        ++component;
        auto child = windows::open_child(parent.get(), name, component != child_path.end());
        if (child.error) {
            return {-1, 0, child.error};
        }
        parent = std::move(child.handle);
    }

    LARGE_INTEGER size{};
    if (!GetFileSizeEx(parent.get(), &size)) {
        return {-1, 0, windows_error(GetLastError())};
    }
    const auto length = checked_integer_cast<std::uint64_t>(size.QuadPart);
    if (!length) {
        return {-1, 0, {ReaderErrc::integer_overflow}};
    }
    return {reinterpret_cast<std::intptr_t>(parent.release()), length.value, {}};
}

void close_native(std::intptr_t handle) noexcept {
    CloseHandle(reinterpret_cast<HANDLE>(handle));
}

ImageSnapshot snapshot_native(std::intptr_t handle) noexcept {
    const auto file = reinterpret_cast<HANDLE>(handle);
    FILE_ID_INFO id{};
    FILE_BASIC_INFO times{};
    LARGE_INTEGER size{};
    if (!GetFileInformationByHandleEx(file, FileIdInfo, &id, sizeof(id)) ||
        !GetFileInformationByHandleEx(file, FileBasicInfo, &times, sizeof(times)) ||
        !GetFileSizeEx(file, &size)) {
        return {{}, 0, windows_error(GetLastError())};
    }
    ImageSnapshot result{};
    result.stamp[0] = id.VolumeSerialNumber;
    static_assert(sizeof(id.FileId.Identifier) == 2 * sizeof(std::uint64_t));
    std::memcpy(result.stamp.data() + 1, id.FileId.Identifier, sizeof(id.FileId.Identifier));
    result.size = static_cast<std::uint64_t>(size.QuadPart);
    result.stamp[4] = static_cast<std::uint64_t>(times.LastWriteTime.QuadPart);
    result.stamp[5] = static_cast<std::uint64_t>(times.ChangeTime.QuadPart);
    return result;
}

ReaderError read_native(std::intptr_t handle, std::uint64_t offset, std::uint8_t* buffer,
                        std::size_t length) noexcept {
    const auto position = checked_integer_cast<LONGLONG>(offset);
    if (!position || !checked_integer_cast<DWORD>(length)) {
        return {ReaderErrc::integer_overflow};
    }
    const auto file = reinterpret_cast<HANDLE>(handle);
    LARGE_INTEGER start{};
    start.QuadPart = position.value;
    if (!SetFilePointerEx(file, start, nullptr, FILE_BEGIN)) {
        return windows_error(GetLastError());
    }

    std::size_t complete = 0;
    while (complete < length) {
        const auto remaining = static_cast<DWORD>(length - complete);
        DWORD copied{};
        if (!ReadFile(file, buffer + complete, remaining, &copied, nullptr)) {
            const auto error = GetLastError();
            if (error == ERROR_HANDLE_EOF) {
                return {ReaderErrc::short_read, windows_error(error).native};
            }
            return windows_error(error);
        }
        if (copied == 0) {
            return {ReaderErrc::short_read};
        }
        if (copied > remaining) {
            return {ReaderErrc::io_failure};
        }
        complete += copied;
    }
    return {};
}

}  // namespace fat32_recovery::detail
