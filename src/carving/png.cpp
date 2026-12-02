#include "internal.hpp"

#include <algorithm>

namespace fat32_recovery::carving::detail {
namespace {

bool valid_header(const std::array<std::uint8_t, 13>& h) {
    const auto width = be32(h.data());
    const auto height = be32(h.data() + 4);
    if (width == 0 || width > 0x7FFFFFFFU || height == 0 || height > 0x7FFFFFFFU ||
        h[10] != 0 || h[11] != 0 || h[12] > 1) return false;
    const auto depth = h[8];
    switch (h[9]) {
    case 0: return depth == 1 || depth == 2 || depth == 4 || depth == 8 || depth == 16;
    case 3: return depth == 1 || depth == 2 || depth == 4 || depth == 8;
    case 2:
    case 4:
    case 6: return depth == 8 || depth == 16;
    default: return false;
    }
}
} // namespace

Structure validate_png(Cursor& cursor) {
    std::array<std::uint8_t, 8> signature{};
    if (!cursor.read(signature.data(), signature.size())) return {};
    if (signature != png_signature) return {Validation::malformed, "wrong PNG signature"};
    std::array<std::uint8_t, 13> ihdr{};
    std::array<std::uint8_t, 4096> data{};
    bool header = false, palette = false, idat = false, data_ended = false, nonempty = false;

    for (;;) {
        std::array<std::uint8_t, 8> chunk{};
        if (!cursor.read(chunk.data(), chunk.size())) return {};
        const auto length = be32(chunk.data());
        const auto* type = chunk.data() + 4;
        const auto is = [type](const char* tag) { return std::equal(type, type + 4, tag); };
        if (!std::all_of(type, type + 4, [](std::uint8_t ch) {
                return (ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z');
            }) || (type[2] & 32U) != 0 || length > 0x7FFFFFFFU) {
            return {Validation::malformed, "invalid PNG chunk type or encoded length"};
        }
        constexpr std::uint32_t max_chunk = 8U * 1024 * 1024;
        if (length > max_chunk) return {Validation::limited, "PNG chunk exceeds 8 MiB"};
        const bool is_header = is("IHDR");
        const bool is_palette = is("PLTE");
        const bool is_data = is("IDAT");
        const bool is_end = is("IEND");
        if ((!header && !is_header) || (is_header && (header || length != ihdr.size()))) {
            return {Validation::malformed, "invalid IHDR order or length"};
        }
        if (is_palette && (palette || idat || length == 0 || length > 768 || length % 3 != 0 ||
            ihdr[9] == 0 || ihdr[9] == 4 || (ihdr[9] == 3 && length / 3 > (1U << ihdr[8])))) {
            return {Validation::malformed, "invalid PLTE size, order or color type"};
        }
        if (is_data && (data_ended || (ihdr[9] == 3 && !palette))) {
            return {Validation::malformed, "IDAT is nonconsecutive or missing required PLTE"};
        }
        if (is_end && (length != 0 || !idat || !nonempty)) {
            return {Validation::malformed, "invalid IEND or missing image data"};
        }
        auto crc = crc_update(0xFFFFFFFFU, type, 4);
        for (auto remaining = length; remaining != 0;) {
            const auto count = std::min<std::size_t>(remaining, data.size());
            if (!cursor.read(data.data(), count)) return {};
            crc = crc_update(crc, data.data(), count);
            if (is_header) std::copy_n(data.begin(), ihdr.size(), ihdr.begin());
            remaining -= static_cast<std::uint32_t>(count);
        }
        std::array<std::uint8_t, 4> expected{};
        if (!cursor.read(expected.data(), expected.size())) return {};
        if ((crc ^ 0xFFFFFFFFU) != be32(expected.data())) {
            return {Validation::malformed, "PNG CRC-32 mismatch", true};
        }
        if (is_header && !valid_header(ihdr)) return {Validation::malformed, "unsupported or invalid IHDR fields"};
        if (is_end) return {};
        if (!is_header && !is_palette && !is_data && (type[0] & 32U) == 0) {
            return {Validation::unsupported, "unknown critical PNG chunk"};
        }
        header |= is_header;
        palette |= is_palette;
        data_ended |= idat && !is_data;
        idat |= is_data;
        nonempty |= is_data && length != 0;
    }
}
} // namespace fat32_recovery::carving::detail
