#pragma once

#include "fat32_recovery/carving/carving.hpp"

#include <utility>
#include <variant>

namespace fat32_recovery::reporting {

enum class Format { json, text };
enum class Metadata { info, list, deleted, report };
enum class HashMode { none, image, volume };

struct Value {
    using Array = std::vector<Value>;
    using Object = std::vector<std::pair<std::string, Value>>;
    std::variant<std::monostate, bool, std::string, Array, Object> data;
    Value() = default;
    Value(bool b) : data{b} {}
    Value(const char* text) : data{std::string(text)} {}
    Value(std::string text) : data{std::move(text)} {}
    Value(Array values) : data{std::move(values)} {}
    Value(Object values) : data{std::move(values)} {}
};

struct Report {
    Value::Object fields;
    int exit_code{};
    std::string diagnostic;
    std::filesystem::path source_path;
    std::optional<ImageSnapshot> snapshot;
};

std::optional<std::string> render(const Value& value, Format format);
Report inspect(const std::filesystem::path& path, Metadata operation, HashMode hash_mode = HashMode::none);
Report verify(const std::filesystem::path& path, std::optional<std::string_view> expected = {},
              std::optional<std::pair<std::uint64_t,std::uint64_t>> range = {});
Report recovery_result(const std::filesystem::path& path, const recovery::Result& result);
Report carving_result(const std::filesystem::path& path, const carving::Result& result);
recovery::Result publish(const Report& report, const std::filesystem::path& directory, Format format);

} // namespace fat32_recovery::reporting
