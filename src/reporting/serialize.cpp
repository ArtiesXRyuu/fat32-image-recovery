#include "fat32_recovery/reporting/reporting.hpp"

#include <algorithm>
#include <string_view>

namespace fat32_recovery::reporting {
namespace {

constexpr std::size_t max_bytes = 8 * 1024 * 1024;
constexpr std::size_t max_depth = 24;
struct InvalidDocument {};

class Writer {
public:
    explicit Writer(Format format) : json_{format == Format::json} {}
    std::string write(const Value& value) {
        emit(value, 0);
        append("\n");
        return std::move(text_);
    }
private:
    void append(std::string_view text) {
        if (text.size() > max_bytes - text_.size()) throw InvalidDocument{};
        text_.append(text);
    }

    void escape(unsigned code) {
        constexpr char hex[] = "0123456789abcdef";
        const char bytes[]{'\\','u',hex[(code>>12U)&15U],hex[(code>>8U)&15U],
                                    hex[(code>>4U)&15U],hex[code&15U]};
        append(std::string_view{bytes, sizeof(bytes)});
    }

    void string(std::string_view text) {
        append("\"");
        for (std::size_t i = 0; i < text.size();) {
            const auto lead = static_cast<unsigned char>(text[i]);
            if (lead < 128) {
                if (lead == '"' || lead == '\\') append("\\");
                if (lead < 32 || lead == 127) escape(lead);
                else append(text.substr(i,1));
                ++i;
                continue;
            }
            const std::size_t count = lead >= 0xC2 && lead <= 0xDF ? 2 :
                                      lead >= 0xE0 && lead <= 0xEF ? 3 :
                                      lead >= 0xF0 && lead <= 0xF4 ? 4 : 0;
            if (count == 0 || count > text.size()-i) {
                escape(0xFFFD);
                ++i;
                continue;
            }
            unsigned code = lead & (0x7FU >> count);
            bool valid = true;
            for (std::size_t j = 1; j < count; ++j) {
                const auto byte = static_cast<unsigned char>(text[i+j]);
                if ((byte & 0xC0U) != 0x80U) {
                    valid = false;
                    break;
                }
                code = (code << 6U) | (byte & 63U);
            }
            const unsigned minimum = count == 2 ? 0x80U : count == 3 ? 0x800U : 0x10000U;
            if (!valid || code < minimum || code > 0x10FFFF || (code >= 0xD800 && code <= 0xDFFF)) {
                escape(0xFFFD);
                ++i;
                continue;
            }
            if ((code >= 0x80 && code <= 0x9F) || code == 0x061C ||
                (code >= 0x200B && code <= 0x200F) || (code >= 0x2028 && code <= 0x202E) ||
                (code >= 0x2060 && code <= 0x206F) || code == 0xFEFF) escape(code);
            else append(text.substr(i,count));
            i += count;
        }
        append("\"");
    }

    void indent(std::size_t depth) {
        append("\n");
        for (std::size_t i = 0; i < depth; ++i) append("  ");
    }

    void emit(const Value& value, std::size_t depth) {
        if (depth > max_depth) throw InvalidDocument{};
        if (const auto* node = std::get_if<Value::Object>(&value.data)) {
            if (node->size() > 64) throw InvalidDocument{};
            if (json_) append("{");
            else if (node->empty()) append("{}");
            for (auto it = node->begin(); it != node->end(); ++it) {
                const auto& key = it->first;
                if (key.empty() || !std::all_of(key.begin(), key.end(), [](char c) {
                        return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_';
                    }) || std::any_of(node->begin(), it, [&](const auto& item) { return item.first == key; })) {
                    throw InvalidDocument{};
                }
                if (json_) {
                    if (it != node->begin()) append(",");
                    string(key);
                    append(":");
                } else {
                    if (depth != 0 || it != node->begin()) indent(depth);
                    append(key);
                    append(": ");
                }
                emit(it->second, depth+1);
            }
            if (json_) append("}");
        } else if (const auto* list = std::get_if<Value::Array>(&value.data)) {
            if (list->size() > 2048) throw InvalidDocument{};
            if (json_) append("[");
            else if (list->empty()) append("[]");
            for (auto it = list->begin(); it != list->end(); ++it) {
                if (json_) {
                    if (it != list->begin()) append(",");
                } else {
                    indent(depth);
                    append("- ");
                }
                emit(*it, depth+1);
            }
            if (json_) append("]");
        } else if (const auto* text = std::get_if<std::string>(&value.data)) {
            string(*text);
        } else if (const auto* value_bool = std::get_if<bool>(&value.data)) {
            append(*value_bool ? "true" : "false");
        } else {
            append("null");
        }
    }

    bool json_;
    std::string text_;
};
} // namespace

std::optional<std::string> render(const Value& value, Format format) {
    try {
        return Writer{format}.write(value);
    } catch (const InvalidDocument&) {
        return std::nullopt;
    }
}
} // namespace fat32_recovery::reporting
