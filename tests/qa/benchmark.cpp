#include "../../src/carving/internal.hpp"
#include "corpus.hpp"
#include "fat32_recovery/directory/analysis.hpp"
#include "fat32_recovery/integrity/integrity.hpp"
#include "fat32_recovery/reporting/reporting.hpp"

#include <algorithm>
#include <chrono>
#include <cstring>
#include <iostream>
#include <stdexcept>

#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#include <psapi.h>
#else
#include <sys/resource.h>
#endif

namespace {
using namespace fat32_recovery;
using Clock = std::chrono::steady_clock;
namespace fs = std::filesystem;

void require(bool success) {
    if (!success) throw std::runtime_error("benchmark operation failed");
}

std::uint64_t peak_working_set() noexcept {
#ifdef _WIN32
    PROCESS_MEMORY_COUNTERS memory{};
    const auto size = static_cast<DWORD>(sizeof(memory));
    memory.cb = size;
    return K32GetProcessMemoryInfo(GetCurrentProcess(), &memory, size)
        ? static_cast<std::uint64_t>(memory.PeakWorkingSetSize) : 0;
#else
    rusage metrics{};
    return getrusage(RUSAGE_SELF, &metrics) == 0 && metrics.ru_maxrss > 0
        ? static_cast<std::uint64_t>(metrics.ru_maxrss) * 1024 : 0;
#endif
}

template<class Operation>
void measure(const char* name, const Operation& operation) {
    operation();
    for (int index = 0; index < 3; ++index) {
        const auto start = Clock::now();
        const std::uint64_t bytes = operation();
        const auto ns = std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - start).count();
        std::cout << name << ',' << bytes << ',' << ns << '\n';
    }
}

fat32::Volume volume(const fs::path& image) {
    auto reader = ImageReader::open(image);
    require(static_cast<bool>(reader));
    auto result = fat32::Volume::open(std::move(*reader.reader));
    require(result.volume.has_value());
    return std::move(*result.volume);
}

template<std::size_t Size>
std::uint64_t validate(const std::array<std::uint8_t, Size>& seed, carving::Type type) {
    const auto read = [&seed](std::uint64_t offset, std::uint8_t* output, std::size_t count) {
        require(offset <= seed.size() && count <= seed.size() - offset);
        std::memcpy(output, seed.data() + static_cast<std::size_t>(offset), count);
        return fat32::Error{};
    };
    for (int i = 0; i < 10000; ++i) {
        std::uint64_t budget = seed.size();
        carving::detail::Cursor cursor{read, 0, seed.size(), seed.size(), budget};
        require(carving::detail::validate(type, cursor).status == carving::Validation::valid);
        require(cursor.position() == seed.size());
    }
    return 10000 * seed.size();
}
} // namespace

int main() {
    try {
        const fs::path image{"benchmark.img"};
        const auto open = ImageReader::open(image);
        require(static_cast<bool>(open));
        const auto& reader = *open.reader;
        const auto parsed = volume(image);
        std::vector<std::uint8_t> buffer(ImageReader::max_read_size);
        measure("sequential-read", [&] {
            for (std::uint64_t offset = 0; offset < reader.size();) {
                const auto count = static_cast<std::size_t>(std::min<std::uint64_t>(reader.size() - offset, buffer.size()));
                require(!reader.read_exact(offset, buffer.data(), count));
                offset += count;
            }
            return reader.size();
        });
        measure("fat32-open", [&] {
            require(volume(image).geometry().cluster_count == parsed.geometry().cluster_count);
            return 0;
        });
        measure("directory-and-deleted", [&] {
            const auto result = directory::scan(parsed);
            require(result.status == directory::ScanStatus::complete && result.entries.size() == 1 &&
                    result.entries.front().candidate.has_value());
            return 0;
        });
        measure("signature-scan", [&] {
            const auto result = carving::scan(parsed, carving::Selection::all);
            require(!result.error && result.candidates.size() == 2);
            return result.scanned;
        });
        measure("jpeg-validation", [&] { return validate(jpeg_seed, carving::Type::jpeg); });
        measure("png-validation", [&] { return validate(png_seed, carving::Type::png); });
        measure("sha256", [&] {
            const auto result = integrity::hash(reader, integrity::Scope::file, 0, reader.size());
            require(result.state == integrity::State::computed && result.digest.has_value());
            return result.processed;
        });
        const auto report = reporting::inspect(image, reporting::Metadata::report);
        require(report.exit_code == 0);
        measure("json", [&] {
            const auto text = reporting::render(reporting::Value{report.fields}, reporting::Format::json);
            require(text.has_value());
            return text->size();
        });
        std::cout << "peak-working-set," << peak_working_set() << ",0\n";
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
