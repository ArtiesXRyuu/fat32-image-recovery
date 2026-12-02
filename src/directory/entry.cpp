#include "internal.hpp"
#include "fat32_recovery/util/endian.hpp"

#include <algorithm>
#include <string_view>

namespace fat32_recovery::directory {
namespace {

constexpr char hex[] = "0123456789ABCDEF";
constexpr std::string_view forbidden_sfn = "\"*+,./:;<=>?[\\]|";

bool invalid_sfn_byte(std::uint8_t byte) {
    return byte < 0x20 || byte == 0x7F ||
           (byte < 0x80 && forbidden_sfn.find(static_cast<char>(byte)) != std::string_view::npos);
}

void append_name_part(Entry& entry, unsigned start, unsigned length, bool lowercase) {
    while (length != 0 && entry.raw_short[start + length - 1] == ' ') {
        --length;
    }
    for (unsigned i = start; i < start + length; ++i) {
        auto byte = entry.raw_short[i];
        if (i == 0 && entry.deleted) {
            entry.short_name.push_back('?');
            continue;
        }
        if (i == 0 && byte == 0x05) {
            byte = detail::deleted_marker;
        }
        const bool invalid = invalid_sfn_byte(byte) || (byte == ' ' && entry.type != EntryType::volume_label);
        if (invalid) {
            detail::warn(entry, Warning::short_name);
        }
        if (invalid || byte >= 0x80) {
            entry.short_name += "\\x";
            entry.short_name.push_back(hex[byte >> 4]);
            entry.short_name.push_back(hex[byte & 0x0F]);
        } else {
            if (lowercase && byte >= 'A' && byte <= 'Z') {
                byte = static_cast<std::uint8_t>(byte + ('a' - 'A'));
            }
            entry.short_name.push_back(static_cast<char>(byte));
        }
    }
}

bool is_dot_name(const std::array<std::uint8_t, 11>& bytes) {
    if (bytes[0] != '.') return false;
    auto suffix = bytes.begin() + (bytes[1] == '.' ? 2 : 1);
    return std::all_of(suffix, bytes.end(), [](std::uint8_t byte) { return byte == ' '; });
}

std::optional<Date> decode_date(std::uint16_t bits) {
    const Date date{1980U + (bits >> 9U), (bits >> 5U) & 15U, bits & 31U};
    constexpr std::array<unsigned, 12> month_days{31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (date.month == 0 || date.month > month_days.size() || date.day == 0) {
        return std::nullopt;
    }
    const bool leap = date.year % 4 == 0 && (date.year % 100 != 0 || date.year % 400 == 0);
    const auto last = month_days[date.month - 1] + (date.month == 2 && leap ? 1U : 0U);
    return date.day <= last ? std::optional<Date>{date} : std::nullopt;
}

std::optional<Timestamp> decode_timestamp(std::uint16_t date_bits, std::uint16_t time,
                                          std::uint8_t fine) {
    const auto date = decode_date(date_bits);
    const unsigned hour = time >> 11U;
    const unsigned minute = (time >> 5U) & 63U;
    const unsigned second_pair = time & 31U;
    if (!date || hour > 23 || minute > 59 || second_pair > 29 || fine > 199) {
        return std::nullopt;
    }
    return Timestamp{*date, hour, minute, second_pair * 2 + fine / 100U, fine % 100U};
}

}  // namespace

Entry parse_entry(const std::uint8_t* bytes, std::size_t size) {
    Entry result{};
    if (bytes == nullptr || size < detail::slot_size) {
        return result;
    }
    if (bytes[0] == 0) {
        result.type = EntryType::end;
        return result;
    }

    result.attributes = bytes[11];
    result.deleted = bytes[0] == detail::deleted_marker;
    if (result.attributes == 0x0F) {
        result.type = EntryType::long_slot;
        return result;
    }
    std::copy_n(bytes, result.raw_short.size(), result.raw_short.begin());
    const bool dot = is_dot_name(result.raw_short);
    if ((result.attributes & 0xC0U) != 0 ||
        ((result.attributes & 0x08U) != 0 && result.attributes != 0x08U) ||
        (dot && (result.attributes & 0x10U) == 0)) {
        detail::warn(result, Warning::attributes);
        return result;
    }
    if (dot) {
        result.type = EntryType::dot;
        return result;
    }
    result.type = result.attributes == 0x08 ? EntryType::volume_label
                  : (result.attributes & 0x10U) != 0 ? EntryType::directory : EntryType::file;
    result.nt_flags = bytes[12];
    result.creation_fine = bytes[13];
    if ((result.nt_flags & 0xE7U) != 0) {
        detail::warn(result, Warning::nt_flags);
    }

    const auto word = [bytes, size](std::size_t offset) { return *read_le16(bytes, size, offset); };
    result.cluster_high = word(20);
    result.cluster_low = word(26);
    result.first_cluster = (static_cast<std::uint32_t>(result.cluster_high) << 16) |
                           result.cluster_low;
    result.size = *read_le32(bytes, size, 28);

    const auto creation_time = word(14);
    const auto creation_date = word(16);
    const auto access_date = word(18);
    const auto write_time = word(22);
    const auto write_date = word(24);
    result.created = decode_timestamp(creation_date, creation_time, result.creation_fine);
    result.modified = decode_timestamp(write_date, write_time, 0);
    result.accessed = decode_date(access_date);
    if ((!result.created && (creation_date || creation_time || result.creation_fine)) ||
        (!result.modified && (write_date || write_time)) || (!result.accessed && access_date)) {
        detail::warn(result, Warning::timestamp);
    }

    if (result.type == EntryType::volume_label) {
        append_name_part(result, 0, 11, false);
    } else {
        append_name_part(result, 0, 8, (result.nt_flags & 0x08U) != 0);
        if (result.short_name.empty()) {
            detail::warn(result, Warning::short_name);
        }
        if (std::any_of(result.raw_short.begin() + 8, result.raw_short.end(),
                        [](std::uint8_t byte) { return byte != ' '; })) {
            result.short_name.push_back('.');
            append_name_part(result, 8, 3, (result.nt_flags & 0x10U) != 0);
        }
    }
    result.display_name = result.short_name;
    return result;
}

}  // namespace fat32_recovery::directory
