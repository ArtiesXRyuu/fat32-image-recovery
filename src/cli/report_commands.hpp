#pragma once

#include "fat32_recovery/reporting/reporting.hpp"

#include <iosfwd>

namespace fat32_recovery {

using NativeView = std::basic_string_view<std::filesystem::path::value_type>;
using NativeArg = std::filesystem::path::value_type;

bool ascii_equal(NativeView native, std::string_view ascii);
std::optional<reporting::Format> output_format(NativeView value);
int emit_report(const reporting::Report& report, reporting::Format format, std::ostream& output,
                std::ostream& errors);
int run_report(int argc, const NativeArg* const argv[], reporting::Metadata operation,
               std::ostream& output, std::ostream& errors);
int run_verify(int argc, const NativeArg* const argv[], std::ostream& output, std::ostream& errors);

} // namespace fat32_recovery
