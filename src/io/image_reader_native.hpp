#pragma once

#include "fat32_recovery/io/image_reader.hpp"

namespace fat32_recovery::detail {

struct NativeOpenResult {
    std::intptr_t handle{-1};
    std::uint64_t size{};
    ReaderError error{};
};

NativeOpenResult open_native(const std::filesystem::path& absolute_path);
void close_native(std::intptr_t handle) noexcept;
ImageSnapshot snapshot_native(std::intptr_t handle) noexcept;
ReaderError read_native(std::intptr_t handle, std::uint64_t offset, std::uint8_t* buffer,
                        std::size_t length) noexcept;

}  // namespace fat32_recovery::detail
