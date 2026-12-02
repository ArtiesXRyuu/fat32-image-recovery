#include "internal.hpp"

#include <algorithm>
#include <vector>

namespace fat32_recovery::carving::detail {
namespace {

using Bytes = std::vector<std::uint8_t>;
struct Component {
    std::uint8_t id{}, quant{}, sampling{};
    bool seen{};
};

struct Frame {
    std::array<Component, 4> components{};
    std::size_t count{};
    unsigned quant{};
    unsigned huffman{};
    unsigned restart_interval{};
};

bool frame_header(Frame& frame, const Bytes& bytes) {
    if (frame.count != 0 || bytes.size() < 6 || bytes[0] != 8 ||
        be16(bytes.data() + 1) == 0 || be16(bytes.data() + 3) == 0 ||
        bytes[5] == 0 || bytes[5] > 4 || bytes.size() != 6U + bytes[5] * 3U) return false;
    frame.count = bytes[5];
    for (std::size_t i = 0; i < frame.count; ++i) {
        const auto* p = bytes.data() + 6 + i * 3;
        const auto h = p[1] >> 4U;
        const auto v = p[1] & 15U;
        if (h == 0 || h > 4 || v == 0 || v > 4 || p[2] > 3) return false;
        for (std::size_t j = 0; j < i; ++j) if (frame.components[j].id == p[0]) return false;
        frame.components[i] = {p[0], p[2], static_cast<std::uint8_t>(h * v), false};
    }
    return true;
}

bool quant_tables(Frame& frame, const Bytes& bytes) {
    if (bytes.empty() || bytes.size() % 65 != 0) return false;
    for (std::size_t i = 0; i < bytes.size(); i += 65) {
        if (bytes[i] > 3 || std::any_of(bytes.data() + i + 1, bytes.data() + i + 65,
                                      [](auto value) { return value == 0; })) return false;
        frame.quant |= 1U << bytes[i];
    }
    return true;
}

bool huffman_tables(Frame& frame, const Bytes& bytes) {
    if (bytes.empty()) return false;
    std::size_t pos = 0;
    while (pos < bytes.size()) {
        if (bytes.size() - pos < 17) return false;
        const unsigned table = bytes[pos++];
        const auto kind = table >> 4U;
        const auto id = table & 15U;
        if (kind > 1 || id > 3) return false;
        int available = 1;
        std::size_t symbols = 0;
        for (int depth = 0; depth < 16; ++depth) {
            const auto count = bytes[pos++];
            available = available * 2 - count;
            if (available <= 0) return false;
            symbols += count;
        }
        if (symbols == 0 || symbols > 256 || symbols > bytes.size() - pos) return false;
        std::array<bool, 256> seen{};
        for (std::size_t i = 0; i < symbols; ++i) {
            const auto symbol = bytes[pos++];
            const auto size = symbol & 15U;
            if (seen[symbol] || (kind == 0 ? symbol > 11 :
                (size > 10 || (size == 0 && symbol != 0 && symbol != 0xF0)))) return false;
            seen[symbol] = true;
        }
        frame.huffman |= 1U << (kind * 4 + id);
    }
    return true;
}

bool scan_header(Frame& frame, const Bytes& bytes) {
    if (frame.count == 0 || bytes.empty()) return false;
    const std::size_t count = bytes[0];
    if (count == 0 || count > frame.count || bytes.size() != count * 2 + 4 ||
        bytes[bytes.size() - 3] != 0 || bytes[bytes.size() - 2] != 63 || bytes.back() != 0) return false;
    unsigned blocks = 0;
    const auto end = frame.components.begin() + static_cast<std::ptrdiff_t>(frame.count);
    for (std::size_t i = 0; i < count; ++i) {
        const auto id = bytes[1 + 2 * i];
        const unsigned selectors = bytes[2 + 2 * i];
        const auto component = std::find_if(frame.components.begin(), end,
            [id](const auto& item) { return item.id == id; });
        if (component == end || component->seen || (selectors & 0xCCU) != 0 ||
            (frame.quant & (1U << component->quant)) == 0 ||
            (frame.huffman & (1U << (selectors >> 4U))) == 0 ||
            (frame.huffman & (1U << (4U + (selectors & 15U)))) == 0) return false;
        component->seen = true;
        blocks += component->sampling;
    }
    return count == 1 || blocks <= 10;
}

bool marker(Cursor& cursor, std::uint8_t& value) {
    if (!cursor.byte(value) || value != 255) return false;
    do { if (!cursor.byte(value)) return false; } while (value == 255);
    return value != 0;
}

bool entropy(Cursor& cursor, unsigned interval, std::uint8_t& next) {
    unsigned restart = 0;
    bool data = false;
    std::uint8_t value{};
    while (cursor.byte(value)) {
        if (value != 255) {
            data = true;
            continue;
        }
        if (!cursor.byte(value)) return false;
        const bool fill = value == 255;
        while (value == 255) if (!cursor.byte(value)) return false;
        if (value == 0) {
            if (fill) return false;
            data = true;
        } else if (value >= 0xD0 && value <= 0xD7) {
            if (!interval || !data || value != 0xD0U + restart) return false;
            restart = (restart + 1) % 8;
            data = false;
        } else {
            next = value;
            return data;
        }
    }
    return false;
}

bool unsupported_frame(std::uint8_t code) {
    return code >= 0xC1 && code <= 0xCF && code != 0xC4;
}
} // namespace

Structure validate_jpeg(Cursor& cursor) {
    std::array<std::uint8_t, 2> soi{};
    if (!cursor.read(soi.data(), soi.size())) return {};
    if (be16(soi.data()) != 0xFFD8) return {Validation::malformed, "wrong SOI"};
    Frame frame;
    std::uint8_t code{};
    bool pending = false;
    Bytes segment;
    for (;;) {
        if (!pending && !marker(cursor, code)) return {Validation::malformed, "invalid JPEG marker boundary"};
        pending = false;
        if (code == 0xD9) {
            const auto end = frame.components.begin() + static_cast<std::ptrdiff_t>(frame.count);
            if (!frame.count || !std::all_of(frame.components.begin(), end,
                                              [](const auto& component) { return component.seen; })) {
                return {Validation::malformed, "EOI precedes complete component scans"};
            }
            return {};
        }
        if (unsupported_frame(code)) return {Validation::unsupported, "JPEG coding process is outside baseline SOF0"};
        if (!(code == 0xC0 || code == 0xC4 || code == 0xDB || code == 0xDD ||
              code == 0xDA || code == 0xFE || (code >= 0xE0 && code <= 0xEF))) {
            return {Validation::malformed, "unexpected JPEG marker"};
        }
        std::array<std::uint8_t, 2> length{};
        if (!cursor.read(length.data(), length.size())) return {};
        const auto size = be16(length.data());
        if (size < 2) return {Validation::malformed, "invalid JPEG segment length"};
        segment.resize(size - 2U);
        if (!cursor.read(segment.data(), segment.size())) return {};
        bool valid = true;
        switch (code) {
        case 0xC0: valid = frame_header(frame, segment); break;
        case 0xDB: valid = quant_tables(frame, segment); break;
        case 0xC4: valid = huffman_tables(frame, segment); break;
        case 0xDD:
            valid = segment.size() == 2;
            if (valid) frame.restart_interval = be16(segment.data());
            break;
        case 0xDA:
            if (!scan_header(frame, segment)) return {Validation::malformed, "invalid baseline SOS"};
            if (!entropy(cursor, frame.restart_interval, code)) {
                return {Validation::malformed, "invalid JPEG stuffing, restart or empty scan"};
            }
            pending = true;
            break;
        default: break;
        }
        if (!valid) return {Validation::malformed, "invalid JPEG frame, table or restart interval"};
    }
}

} // namespace fat32_recovery::carving::detail
