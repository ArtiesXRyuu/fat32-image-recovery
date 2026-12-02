#pragma once

#include "fat32_recovery/fat32/volume.hpp"
#include "fat32_recovery/recovery/recovery.hpp"

#include <functional>
#include <memory>

namespace fat32_recovery::recovery::detail {

Failure make_plan(const fat32::Volume& volume, std::string_view id, Plan& plan);
bool same_stamp(const ImageSnapshot& a, const ImageSnapshot& b) noexcept;
Failure resolve_output_path(const std::filesystem::path& requested, const std::filesystem::path& current,
                            std::filesystem::path& absolute);
Failure verify_output_directory(const std::filesystem::path& absolute);

struct WriteResult {
    std::size_t count{};
    Failure error;
};

class Output {
public:
    virtual ~Output() = default;
    virtual WriteResult write_some(const std::uint8_t* data, std::size_t size) = 0;
    virtual Failure prepare(std::uint64_t expected_size) = 0;
    virtual Failure read_back(std::uint64_t offset, std::uint8_t* data, std::size_t size) = 0;
    // A successful return means the final name was atomically published.
    virtual Failure publish() = 0;
    virtual Failure close() noexcept = 0;
};

struct OutputResult {
    std::unique_ptr<Output> output;
    Failure error;
    Failure cleanup{};
};

OutputResult open_output(const std::filesystem::path& absolute_directory, const std::string& name);
OutputResult open_output_native(const std::filesystem::path& absolute_directory, const std::string& name);
using Read = std::function<Failure(std::uint64_t, std::uint8_t*, std::size_t)>;
using Revalidate = std::function<Failure()>;
void transfer(Result& result, Output& output, const Read& read, const Revalidate& revalidate);

}  // namespace fat32_recovery::recovery::detail
