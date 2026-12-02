#include "fat32_recovery/util/endian.hpp"

#include <array>
#include <limits>

namespace {
using namespace fat32_recovery;

constexpr bool vectors() {
    constexpr std::array<std::uint8_t, 9> bytes{
        0x00, 0xEF, 0xCD, 0xAB, 0x89, 0x67, 0x45, 0x23, 0x81
    };
    return read_le16(bytes.data(), bytes.size(), 1).value_or(0) == 0xCDEF &&
           read_le32(bytes.data(), bytes.size(), 1).value_or(0) == 0x89ABCDEF &&
           read_le64(bytes.data(), bytes.size(), 1).value_or(0) == 0x8123456789ABCDEFULL &&
           !read_le16(bytes.data(), 1) && !read_le32(bytes.data(), 3) &&
           !read_le64(bytes.data(), 7) && !read_le64(bytes.data(), bytes.size(), 2) &&
           !read_le32(bytes.data(), bytes.size(), std::numeric_limits<std::size_t>::max()) &&
           !read_le16(nullptr, 2);
}

static_assert(vectors());
}  // namespace

int main() {
    return vectors() ? 0 : 1;
}
