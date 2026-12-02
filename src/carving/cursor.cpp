#include "internal.hpp"

#include <algorithm>
#include <cstring>
#include <utility>

namespace fat32_recovery::carving::detail {

Cursor::Cursor(const fat32::Volume& volume, std::uint64_t start, std::uint64_t end,
               std::uint64_t size_limit, std::uint64_t& budget)
    : Cursor([&volume](auto offset, auto* data, auto count) {
          return volume.read_volume(offset, data, count);
      }, start, end, size_limit, budget) {}

Cursor::Cursor(Read read, std::uint64_t start, std::uint64_t end,
               std::uint64_t size_limit, std::uint64_t& budget)
    : read_{std::move(read)}, position_{start},
      bound_{end < start ? start : start + std::min(size_limit, end - start)},
      capped_{bound_ < end}, budget_{budget} {
    if (end < start) {
        status_ = Validation::malformed;
        reason_ = "inverted candidate bounds";
    }
}

bool Cursor::read(std::uint8_t* output, std::size_t size) {
    if (status_ != Validation::valid) return false;
    if (size > bound_ - position_) {
        status_ = capped_ ? Validation::limited : Validation::truncated;
        reason_ = capped_ ? "candidate byte limit" : "structure crosses available data";
        return false;
    }
    while (size != 0) {
        if (position_ < cache_start_ || position_ - cache_start_ >= cached_) {
            const auto count = static_cast<std::size_t>(
                std::min({static_cast<std::uint64_t>(cache_.size()), bound_ - position_, budget_}));
            if (!count) {
                status_ = Validation::limited;
                reason_ = "aggregate validation byte limit";
                return false;
            }
            budget_ -= count;
            io_error_ = read_(position_, cache_.data(), count);
            if (io_error_) {
                status_ = Validation::read_failure;
                reason_ = "cannot read candidate bytes";
                return false;
            }
            cache_start_ = position_;
            cached_ = count;
        }
        const auto index = static_cast<std::size_t>(position_ - cache_start_);
        const auto count = std::min(size, cached_ - index);
        std::memcpy(output, cache_.data() + index, count);
        output += count;
        size -= count;
        position_ += count;
    }
    return true;
}

Structure validate(Type type, Cursor& cursor) {
    const auto result = type == Type::jpeg ? validate_jpeg(cursor) : validate_png(cursor);
    return cursor.status() == Validation::valid ? result : Structure{cursor.status(), cursor.reason()};
}

} // namespace fat32_recovery::carving::detail
