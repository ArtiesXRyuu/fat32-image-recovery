#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <winternl.h>

#include "fat32_recovery/io/image_reader.hpp"

#include <memory>

namespace fat32_recovery::detail::windows {

struct CloseHandleDeleter {
    void operator()(void* handle) const noexcept { CloseHandle(handle); }
};
using Handle = std::unique_ptr<void, CloseHandleDeleter>;

struct Child {
    Handle handle;
    ReaderError error;
};

ReaderError windows_error(DWORD value) noexcept;
ReaderError inspect_handle(HANDLE handle, bool directory, bool allow_cloud = true) noexcept;
Child open_root(const std::filesystem::path& path);
Child open_child(HANDLE parent, const std::wstring& component, bool directory,
                 ACCESS_MASK extra_access = 0,
                 ULONG share = FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                 bool allow_cloud = true) noexcept;

}  // namespace fat32_recovery::detail::windows
