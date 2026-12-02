#include "internal.hpp"
#include "fat32_recovery/util/endian.hpp"

#include <algorithm>
#include <string_view>

namespace fat32_recovery::directory::detail {
namespace {

unsigned short_checksum(const std::array<std::uint8_t, 11>& name) noexcept {
    unsigned sum = 0;
    for (const auto byte : name) {
        const unsigned rotated = (sum >> 1U) | ((sum & 1U) << 7U);
        sum = (rotated + byte) & 0xFFU;
    }
    return sum;
}

bool forbidden(std::uint32_t code) {
    constexpr std::string_view invalid = "\"*/:<>?\\|";
    return code < 0x20 || (code < 0x80 && invalid.find(static_cast<char>(code)) != invalid.npos) ||
           code == 0xFFFE || code == 0xFFFF;
}

bool escape_for_display(std::uint32_t code) noexcept {
    return (code >= 0x7F && code <= 0x9F) || code == 0x061C ||
           (code >= 0x200B && code <= 0x200F) || (code >= 0x2028 && code <= 0x202E) ||
           (code >= 0x2060 && code <= 0x206F) || code == 0xFEFF;
}

void append_utf8(std::string& text, std::uint32_t code) {
    const auto tail = [&text](std::uint32_t value) {
        text.push_back(static_cast<char>(0x80U | (value & 0x3FU)));
    };
    if (escape_for_display(code)) {
        constexpr char hex[] = "0123456789ABCDEF";
        text += "\\u";
        for (unsigned shift : {12U, 8U, 4U, 0U}) {
            text.push_back(hex[(code >> shift) & 15U]);
        }
    } else if (code <= 0x7F) {
        text.push_back(static_cast<char>(code));
    } else if (code <= 0x7FF) {
        text.push_back(static_cast<char>(0xC0U | (code >> 6)));
        tail(code);
    } else if (code <= 0xFFFF) {
        text.push_back(static_cast<char>(0xE0U | (code >> 12)));
        tail(code >> 6);
        tail(code);
    } else {
        text.push_back(static_cast<char>(0xF0U | (code >> 18)));
        tail(code >> 12);
        tail(code >> 6);
        tail(code);
    }
}

}  // namespace

bool LongName::push(const std::uint8_t* slot) {
    const unsigned flags = slot[0];
    const unsigned ordinal = flags & 0x1FU;
    const bool last = (flags & 0x40U) != 0;
    const bool displaced = observed_ && last;
    observed_ = true;
    const bool shape = (flags & 0xA0U) == 0 && ordinal >= 1 && ordinal <= 20 &&
                       slot[11] == 0x0F && slot[12] == 0 &&
                       *read_le16(slot, slot_size, 26) == 0;
    if (last) {
        entries_ = ordinal;
        remaining_ = ordinal;
        checksum_ = slot[13];
        valid_ = shape;
    }
    if (!shape || !valid_ || ordinal != remaining_ || slot[13] != checksum_) {
        valid_ = false;
        return displaced;
    }

    constexpr std::array<unsigned, 13> offsets{1, 3, 5, 7, 9, 14, 16, 18, 20, 22, 24, 28, 30};
    const auto start = (ordinal - 1U) * offsets.size();
    for (std::size_t i = 0; i < offsets.size(); ++i) {
        units_[start + i] = *read_le16(slot, slot_size, offsets[i]);
    }
    --remaining_;
    return displaced;
}

std::optional<std::string> LongName::decode(const std::array<std::uint8_t, 11>& short_name) const {
    if (!valid_ || remaining_ != 0 || checksum_ != short_checksum(short_name)) {
        return std::nullopt;
    }
    const auto end = units_.begin() + entries_ * 13U;
    const auto terminator = std::find(units_.begin(), end, 0);
    const auto length = static_cast<std::size_t>(terminator - units_.begin());
    if (length == 0 || length > 255 || length <= (entries_ - 1U) * 13U ||
        (terminator != end &&
         !std::all_of(terminator + 1, end, [](std::uint16_t pad) { return pad == 0xFFFF; }))) {
        return std::nullopt;
    }

    std::string text;
    for (std::size_t index = 0; index < length; ++index) {
        std::uint32_t code = units_[index];
        if (code >= 0xD800 && code <= 0xDBFF) {
            if (index + 1 == length || units_[index + 1] < 0xDC00 || units_[index + 1] > 0xDFFF) {
                return std::nullopt;
            }
            code = 0x10000 + ((code - 0xD800) << 10) + (units_[++index] - 0xDC00);
        } else if (code >= 0xDC00 && code <= 0xDFFF) {
            return std::nullopt;
        }
        if (forbidden(code)) {
            return std::nullopt;
        }
        append_utf8(text, code);
    }
    return text;
}

}  // namespace fat32_recovery::directory::detail
