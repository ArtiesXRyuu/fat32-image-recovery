#include "fat32_recovery/integrity/sha256.hpp"

#include <algorithm>
#include <cstring>

namespace fat32_recovery::integrity {
namespace {

constexpr std::array<std::uint32_t,64> constants{
    0x428a2f98U,0x71374491U,0xb5c0fbcfU,0xe9b5dba5U,0x3956c25bU,0x59f111f1U,0x923f82a4U,0xab1c5ed5U,
    0xd807aa98U,0x12835b01U,0x243185beU,0x550c7dc3U,0x72be5d74U,0x80deb1feU,0x9bdc06a7U,0xc19bf174U,
    0xe49b69c1U,0xefbe4786U,0x0fc19dc6U,0x240ca1ccU,0x2de92c6fU,0x4a7484aaU,0x5cb0a9dcU,0x76f988daU,
    0x983e5152U,0xa831c66dU,0xb00327c8U,0xbf597fc7U,0xc6e00bf3U,0xd5a79147U,0x06ca6351U,0x14292967U,
    0x27b70a85U,0x2e1b2138U,0x4d2c6dfcU,0x53380d13U,0x650a7354U,0x766a0abbU,0x81c2c92eU,0x92722c85U,
    0xa2bfe8a1U,0xa81a664bU,0xc24b8b70U,0xc76c51a3U,0xd192e819U,0xd6990624U,0xf40e3585U,0x106aa070U,
    0x19a4c116U,0x1e376c08U,0x2748774cU,0x34b0bcb5U,0x391c0cb3U,0x4ed8aa4aU,0x5b9cca4fU,0x682e6ff3U,
    0x748f82eeU,0x78a5636fU,0x84c87814U,0x8cc70208U,0x90befffaU,0xa4506cebU,0xbef9a3f7U,0xc67178f2U
};
constexpr std::uint32_t rotr(std::uint32_t value, unsigned bits) noexcept {
    return (value >> bits) | (value << (32U - bits));
}
constexpr char hex[] = "0123456789abcdef";

int nibble(char ch) noexcept {
    if (ch >= '0' && ch <= '9') return ch - '0';
    if (ch >= 'a' && ch <= 'f') return ch - 'a' + 10;
    if (ch >= 'A' && ch <= 'F') return ch - 'A' + 10;
    return -1;
}

} // namespace

void Sha256::compress(const std::uint8_t* input) noexcept {
    std::array<std::uint32_t,64> w{};
    for (std::size_t i = 0; i < 16; ++i) {
        for (std::size_t j = 0; j < 4; ++j) w[i] = (w[i] << 8U) | input[4*i+j];
    }
    for (std::size_t i = 16; i < 64; ++i) {
        const auto x = w[i-15], y = w[i-2];
        w[i] = w[i-16] + (rotr(x,7) ^ rotr(x,18) ^ (x >> 3U)) + w[i-7]
             + (rotr(y,17) ^ rotr(y,19) ^ (y >> 10U));
    }
    auto [a,b,c,d,e,f,g,h] = state_;
    for (std::size_t i = 0; i < 64; ++i) {
        const auto t1 = h + (rotr(e,6) ^ rotr(e,11) ^ rotr(e,25)) + ((e & f) ^ (~e & g))
                        + constants[i] + w[i];
        const auto t2 = (rotr(a,2) ^ rotr(a,13) ^ rotr(a,22)) + ((a & b) ^ (a & c) ^ (b & c));
        h = g; g = f; f = e; e = d + t1; d = c; c = b; b = a; a = t1 + t2;
    }
    const std::array<std::uint32_t,8> work{a,b,c,d,e,f,g,h};
    for (std::size_t i = 0; i < state_.size(); ++i) state_[i] += work[i];
}

bool Sha256::update(const std::uint8_t* data, std::size_t size) noexcept {
    static_assert(sizeof(std::size_t) <= sizeof(std::uint64_t));
    if (finalized_ || (size != 0 && !data) || !can_append(bytes_, size)) return false;
    bytes_ += size;
    if (used_ && size) {
        const auto count = std::min(size, block_.size() - used_);
        std::memcpy(block_.data()+used_, data, count);
        used_ += count;
        data += count;
        size -= count;
        if (used_ == block_.size()) {
            compress(block_.data());
            used_ = 0;
        }
    }
    while (size >= block_.size()) {
        compress(data);
        data += block_.size();
        size -= block_.size();
    }
    if (size) {
        std::memcpy(block_.data(), data, size);
        used_ = size;
    }
    return true;
}

Digest Sha256::finalize() noexcept {
    if (finalized_) return digest_;
    block_[used_++] = 0x80;
    std::fill(block_.begin()+static_cast<std::ptrdiff_t>(used_), block_.end(), std::uint8_t{0});
    if (used_ > 56) {
        compress(block_.data());
        block_.fill(0);
    }
    const auto bits = bytes_ * 8;
    for (unsigned i = 0; i < 8; ++i) block_[63-i] = static_cast<std::uint8_t>(bits >> (8U*i));
    compress(block_.data());
    for (std::size_t i = 0; i < state_.size(); ++i) {
        for (unsigned j = 0; j < 4; ++j) digest_[4*i+j] = static_cast<std::uint8_t>(state_[i] >> (24U-8U*j));
    }
    finalized_ = true;
    return digest_;
}

std::string hex_digest(const Digest& digest) {
    std::string text(digest.size()*2, '0');
    for (std::size_t i = 0; i < digest.size(); ++i) {
        text[2*i] = hex[digest[i] >> 4U];
        text[2*i+1] = hex[digest[i] & 15U];
    }
    return text;
}

bool parse_digest(std::string_view text, Digest& digest) noexcept {
    if (text.size() != digest.size()*2) return false;
    Digest candidate{};
    for (std::size_t i = 0; i < candidate.size(); ++i) {
        const auto hi = nibble(text[2*i]), lo = nibble(text[2*i+1]);
        if (hi < 0 || lo < 0) return false;
        candidate[i] = static_cast<std::uint8_t>(hi*16+lo);
    }
    digest = candidate;
    return true;
}
} // namespace fat32_recovery::integrity
