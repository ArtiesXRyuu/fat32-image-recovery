#pragma once

#include "fat32_recovery/io/image_reader.hpp"

#include <filesystem>
#include <iosfwd>

namespace fat32_recovery {

const char* reader_error_text(ReaderErrc error) noexcept;
int show_info(const std::filesystem::path& path, std::ostream& output, std::ostream& errors);

}  // namespace fat32_recovery
