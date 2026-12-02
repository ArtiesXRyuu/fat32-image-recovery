#pragma once

#include "fat32_recovery/reporting/reporting.hpp"

namespace fat32_recovery::reporting::detail {

Value decimal(std::uint64_t value);
Value optional_number(std::optional<std::uint64_t> value);
Value digest_fields(const integrity::Result& value);
Value error_fields(const recovery::Failure& error);
Value strings(const std::vector<std::string>& values);
Report base(const std::filesystem::path& path, const char* operation);
void source_size(Report& report, std::optional<std::uint64_t> size);
void operation_error(Report& report, const recovery::Failure& error);
void append_cleanup(Report& report, const recovery::Failure& error, const recovery::Failure& primary);

} // namespace fat32_recovery::reporting::detail
