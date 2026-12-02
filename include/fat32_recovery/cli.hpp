#pragma once

#include <filesystem>
#include <iosfwd>

namespace fat32_recovery {

int run_cli(int argc, const std::filesystem::path::value_type* const argv[],
            std::ostream& output, std::ostream& errors);

}  // namespace fat32_recovery
