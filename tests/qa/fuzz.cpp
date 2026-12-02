#include "../../src/carving/internal.hpp"
#include "../../src/directory/internal.hpp"
#include "../../src/fat32/internal.hpp"
#include "fat32_recovery/cli.hpp"
#include "fat32_recovery/reporting/reporting.hpp"

#include <algorithm>
#include <chrono>
#include <fstream>
#include <iostream>
#include <random>
#include <sstream>

#include "corpus.hpp"

namespace {
using namespace fat32_recovery;
using Bytes = std::vector<std::uint8_t>;
constexpr std::uint32_t seed = 0xFA320009;
constexpr unsigned iterations = 10000;
constexpr std::size_t max_input = 2048;

void mutate(Bytes& data, std::mt19937& random, unsigned iteration) {
    const auto pos = data.empty() ? 0 : random() % data.size();
    const auto byte = static_cast<std::uint8_t>(random());
    const auto where = data.begin() + static_cast<std::ptrdiff_t>(pos);
    switch (iteration % 8) {
    case 0: if (!data.empty()) data[pos] ^= static_cast<std::uint8_t>(1U << (byte % 8)); break;
    case 1: if (!data.empty()) data[pos] = byte; break;
    case 2: if (data.size() < max_input) data.insert(where, byte); break;
    case 3: if (!data.empty()) data.erase(where); break;
    case 4: data.resize(pos); break;
    case 5: if (data.size() < max_input && !data.empty()) data.insert(where, data[pos]); break;
    case 6:
        if (data.size() - pos >= 4) {
            std::fill_n(where, 4, static_cast<std::uint8_t>(byte % 2 ? 0 : 255));
        }
        break;
    case 7:
        data.resize(byte);
        for (auto& value : data) value = static_cast<std::uint8_t>(random());
        break;
    }
}

template <std::size_t N>
Bytes bytes(const std::array<std::uint8_t, N>& data) {
    return Bytes(data.begin(), data.end());
}

bool validate_carving(const Bytes& data, carving::Type type, bool expect_valid) {
    using namespace carving::detail;
    const auto read = [&data](std::uint64_t offset, std::uint8_t* output, std::size_t size) {
        if (offset > data.size() || size > data.size() - offset) {
            return fat32::Error{fat32::ErrorCode::read_failure, "test read outside corpus"};
        }
        std::copy_n(data.data() + static_cast<std::size_t>(offset), size, output);
        return fat32::Error{};
    };
    std::uint64_t budget = data.size();
    Cursor cursor{read, 0, data.size(), max_input, budget};
    const auto result = validate(type, cursor);
    using carving::Validation;
    if (expect_valid && (result.status != Validation::valid || cursor.position() != data.size())) return false;
    if (result.status == Validation::read_failure || cursor.position() > data.size()) return false;

    Cursor inverted{read, 12, 3, max_input, budget};
    std::uint8_t value{};
    const auto previous_budget = budget;
    return !inverted.read(&value, 1) && !inverted.read(nullptr, 0) &&
           inverted.status() == Validation::malformed && inverted.position() == 12 &&
           budget == previous_budget;
}

bool timestamp_valid(const std::optional<directory::Timestamp>& value) {
    return !value || (value->date.year >= 1980 && value->date.year <= 2107 &&
                      value->date.month >= 1 && value->date.month <= 12 &&
                      value->date.day >= 1 && value->date.day <= 31 &&
                      value->hour < 24 && value->minute < 60 && value->second < 60);
}

bool fuzz_cli(const Bytes& data, unsigned iteration) {
    using Native = std::filesystem::path::string_type;
    using Char = Native::value_type;
    const auto native = [](std::string_view text) { return Native(text.begin(), text.end()); };
    Native unknown = native("mutated:");
    for (const auto byte : data) unknown += static_cast<Char>(1U + byte % 126);
    const std::array<Native, 8> commands{native("--help"), native("--version"), native("info"),
        native("list"), native("deleted"), native("verify"), native("recover"), native("carve")};
    const auto program = native("fat32-recovery");
    const auto& command = commands[iteration % commands.size()];
    std::ostringstream output, errors;
    const Char* argv[]{program.c_str(), unknown.c_str()};
    if (run_cli(2, argv, output, errors) != 2) return false;
    const Char* bad_options[]{program.c_str(), command.c_str(), unknown.c_str(), unknown.c_str()};
    if (run_cli(4, bad_options, output, errors) != 2) return false;
    const Char* minimal[]{program.c_str(), command.c_str()};
    return run_cli(2, minimal, output, errors) == (iteration % commands.size() < 2 ? 0 : 2);
}

bool fuzz_json(const Bytes& data) {
    const std::string input(data.begin(), data.end());
    const auto value = reporting::Value{input};
    const auto json = reporting::render(value, reporting::Format::json);
    const auto text = reporting::render(value, reporting::Format::text);
    if (!json || json != text || json->size() < 3 || json->front() != '"' ||
        json->compare(json->size() - 2, 2, "\"\n") != 0) return false;
    for (std::size_t i = 1; i < json->size() - 2; ++i) {
        const auto ch = static_cast<unsigned char>((*json)[i]);
        if (ch < 32 || ch == 127 || ch == '"') return false;
        if (ch == '\\') {
            if (++i >= json->size() - 2) return false;
            const auto escaped = (*json)[i];
            if (escaped != '\\' && escaped != '"' && escaped != 'u') return false;
            if (escaped == 'u') {
                for (int digit = 0; digit < 4; ++digit) {
                    if (++i >= json->size() - 2 ||
                        std::string_view{"0123456789abcdef"}.find((*json)[i]) == std::string_view::npos) return false;
                }
            }
        }
    }
    return true;
}

bool fuzz(std::string_view target, Bytes data, unsigned iteration) {
    if (target == "boot") {
        std::array<std::uint8_t, fat32::detail::boot_bytes> header{};
        std::copy_n(data.begin(), std::min(data.size(), header.size()), header.begin());
        fat32::BootSector boot{};
        if (fat32::detail::parse_boot(header, boot)) return iteration != 0;
        fat32::Geometry geometry{};
        constexpr std::uint64_t image_size = 34089472;
        if (fat32::detail::validate_geometry(boot, image_size, geometry)) return iteration != 0;
        return geometry.volume_bytes <= image_size && geometry.first_data_sector < geometry.total_sectors;
    }
    if (target == "fat") {
        std::uint32_t raw{};
        for (std::size_t i = 0; i < std::min<std::size_t>(4, data.size()); ++i) {
            raw |= static_cast<std::uint32_t>(data[i]) << (8U * static_cast<unsigned>(i));
        }
        using namespace fat32;
        using detail::entry_state;
        constexpr std::uint32_t max = 65526;
        return entry_state(raw, max) == entry_state(raw ^ 0xF0000000U, max) &&
               entry_state(0, max) == EntryState::free && entry_state(1, max) == EntryState::reserved &&
               entry_state(max, max) == EntryState::next && entry_state(max + 1, max) == EntryState::invalid &&
               entry_state(0xFFFFFF7U, max) == EntryState::bad && entry_state(0xFFFFFF8U, max) == EntryState::end_of_chain;
    }
    if (target == "entry" || target == "timestamp") {
        const auto entry = directory::parse_entry(data.data(), data.size());
        if (target == "timestamp") return timestamp_valid(entry.created) && timestamp_valid(entry.modified);
        return data.size() >= 32 || entry.type == directory::EntryType::malformed;
    }
    if (target == "lfn") {
        directory::detail::LongName name;
        std::array<std::uint8_t, 11> short_name{'A',' ',' ',' ',' ',' ',' ',' ','T','X','T'};
        data.resize((data.size() + 31) / 32 * 32);
        for (std::size_t pos = 0; pos < data.size(); pos += 32) name.push(data.data() + pos);
        const auto decoded = name.decode(short_name);
        if (iteration == 0 && (!decoded || *decoded != "Alpha.txt")) return false;
        if (decoded && (decoded->empty() || decoded->size() > 1020)) return false;
        name.reset();
        return !name.observed() && !name.decode(short_name);
    }
    if (target == "jpeg" || target == "png") {
        return validate_carving(data, target == "jpeg" ? carving::Type::jpeg : carving::Type::png, iteration == 0);
    }
    if (target == "cli") return fuzz_cli(data, iteration);
    if (target == "sha") {
        integrity::Sha256 whole, chunks;
        const auto split = data.size() / 2;
        if (!whole.update(data.data(), data.size()) || !chunks.update(data.data(), split)) return false;
        if (!data.empty() && !chunks.update(data.data() + split, data.size() - split)) return false;
        const auto expected = whole.finalize();
        return chunks.finalize() == expected && chunks.finalize() == expected &&
               !chunks.update(data.data(), data.size());
    }
    return target == "json" && fuzz_json(data);
}

Bytes initial(std::string_view target) {
    if (target == "boot") return bytes(boot_seed);
    if (target == "jpeg") return bytes(jpeg_seed);
    if (target == "png") return bytes(png_seed);
    if (target == "lfn") return bytes(lfn_seed);
    if (target == "entry" || target == "timestamp") return bytes(entry_seed);
    return {'"', 's', 'y', 'n', 't', 'h', 'e', 't', 'i', 'c', '"', 0, 27, 255};
}
} // namespace

int main(int argc, char* argv[]) {
    if (argc < 2 || argc > 3) return 2;
    const std::string_view target{argv[1]};
    const std::array<std::string_view, 10> targets{"boot","fat","entry","lfn","timestamp","jpeg","png","cli","sha","json"};
    const auto found = std::find(targets.begin(), targets.end(), target);
    if (found == targets.end()) return 2;
    const auto target_seed = seed + static_cast<std::uint32_t>(found - targets.begin());
    const auto start = std::chrono::steady_clock::now();
    const auto original = initial(target);
    std::mt19937 random(target_seed);
    const auto selected = argc == 3 ? std::stoul(argv[2]) : iterations;
    if (selected > iterations) return 2;
    std::cout << target << " seed=" << target_seed << std::endl;
    for (unsigned iteration = 0; iteration < iterations; ++iteration) {
        auto data = original;
        if (iteration != 0) {
            const auto count = 1U + random() % 5U;
            for (unsigned i = 0; i < count; ++i) mutate(data, random, iteration + i);
        }
        if (selected != iterations && selected != iteration) continue;
        if (!fuzz(target, data, iteration)) {
            const auto path = std::string(target) + "-failure.bin";
            std::ofstream failure(path, std::ios::binary);
            if (!data.empty()) failure.write(reinterpret_cast<const char*>(data.data()), data.size());
            std::cerr << target << " unexpected outcome at iteration=" << iteration << " saved=" << path << '\n';
            return 1;
        }
    }
    const std::chrono::duration<double> duration = std::chrono::steady_clock::now() - start;
    std::cout << target << " executed=" << (selected == iterations ? iterations : 1)
              << " seconds=" << duration.count() << " unexpected=0\n";
}
