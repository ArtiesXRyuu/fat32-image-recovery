#pragma once

#include <filesystem>
#include <iosfwd>

namespace fat32_recovery {

int show_directory(const std::filesystem::path& path, bool deleted, std::ostream& output,
                   std::ostream& errors);

}  // namespace fat32_recovery
