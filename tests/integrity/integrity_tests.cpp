#include "internal.hpp"
#include "fat32_recovery/integrity/sha256.hpp"

#include <algorithm>
#include <iostream>
#include <locale>
#include <stdexcept>

namespace {
namespace iv = fat32_recovery::integrity;
namespace report = fat32_recovery::reporting;

void check(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

void known_answers() {
    iv::Sha256 empty;
    check(empty.update(nullptr, 0), "zero-byte update");
    check(iv::hex_digest(empty.finalize()) ==
          "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855", "empty NIST vector");
    iv::Sha256 abc;
    const std::uint8_t data[]{'a','b','c'};
    check(abc.update(data, 1) && !abc.update(nullptr, 3) && abc.update(data+1, 2), "incremental update");
    const auto small = abc.finalize();
    check(iv::hex_digest(small) ==
          "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad", "abc NIST vector");
    check(!abc.update(data, 3) && !abc.update(nullptr, 0) && abc.finalize() == small, "sealed context");
    std::array<std::uint8_t,1000> block{};
    block.fill('a');
    iv::Sha256 million;
    for (int i=0; i<1000; ++i) check(million.update(block.data(), block.size()), "million vector update");
    check(iv::hex_digest(million.finalize()) ==
          "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0", "million NIST vector");
    check(iv::Sha256::can_append(iv::Sha256::max_bytes-1, 1) &&
          !iv::Sha256::can_append(iv::Sha256::max_bytes, 1) &&
          !iv::Sha256::can_append(iv::Sha256::max_bytes+1, 0), "length overflow guard");
    iv::Digest decoded{};
    check(iv::parse_digest("BA7816BF8F01CFEA414140DE5DAE2223B00361A396177A9CB410FF61F20015AD", decoded) &&
          decoded == small && !iv::parse_digest("abc", decoded) && decoded == small, "parse exact digest");
}

void padding_chunks() {
    std::array<std::uint8_t,513> bytes{};
    for (std::size_t i=0; i<bytes.size(); ++i) bytes[i] = static_cast<std::uint8_t>((i*97)%256);
    for (const std::size_t length : {0U,1U,55U,56U,63U,64U,65U,127U,128U,511U,513U}) {
        iv::Sha256 once;
        check(once.update(bytes.data(), length), "one-shot");
        const auto expected = once.finalize();
        for (const std::size_t chunk : {1U,3U,7U,56U,63U,64U,65U}) {
            iv::Sha256 mixed;
            for (std::size_t pos=0; pos<length;) {
                const auto count = std::min(chunk,length-pos);
                check(mixed.update(bytes.data()+pos, count), "boundary update");
                pos+=count;
            }
            check(mixed.finalize() == expected, "chunk boundary changed SHA-256");
        }
    }
}

class Grouping final : public std::numpunct<char> {
    char do_thousands_sep() const override { return '_'; }
    std::string do_grouping() const override { return "\3"; }
};

void encoding() {
    const auto previous = std::locale::global(std::locale(std::locale::classic(), new Grouping));
    constexpr char quoted[] = "quote\" slash\\ esc\x1b cr\r nl\n nul\0 end";
    const auto data = report::Value::Object{
        {"quoted", std::string(quoted, sizeof(quoted)-1)},
        {"utf8", "\xf0\x9f\x98\x80"}, {"invalid", "\xc0\xaf\xed\xa0\x80"},
        {"bidi", "\xe2\x80\xae"},
        {"offset", report::detail::decimal(18446744073709551615ULL)}, {"empty", report::Value{}},
        {"boolean", true}};
    const auto json = report::render(data, report::Format::json);
    const auto text = report::render(data, report::Format::text);
    std::locale::global(previous);
    check(json && text && json->find('\x1b') == std::string::npos &&
          text->find('\x1b') == std::string::npos, "unsafe control survived");
    check(report::render(data, report::Format::json) == json, "locale influenced serialization");
    check(!report::render(report::Value::Object{{"dup", "first"}, {"dup", "second"}},
                          report::Format::json), "duplicate key");
    check(!report::render(report::Value{std::string(8*1024*1024,'x')}, report::Format::json), "byte cap");
    std::cout << *json;
}
} // namespace

int main() {
    try {
        known_answers();
        padding_chunks();
        encoding();
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
