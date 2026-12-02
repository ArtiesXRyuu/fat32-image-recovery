#include "internal.hpp"

#include <algorithm>
#include <chrono>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string_view>
#include <vector>

namespace {
namespace rec = fat32_recovery::recovery;
namespace detail = rec::detail;
namespace fs = std::filesystem;
using rec::Status;

void require(bool ok, const char* message) {
    if (!ok) throw std::runtime_error(message);
}

class Sink final : public detail::Output {
public:
    explicit Sink(std::string_view mode) : mode_{mode} {}
    detail::WriteResult write_some(const std::uint8_t* data, std::size_t size) override {
        if (mode_ == "write") return {0, {Status::write_failure, "injected write"}};
        if (mode_ == "stall") return {};
        const auto count = std::min<std::size_t>(size, 8191);
        bytes.insert(bytes.end(), data, data + count);
        return {count, {}};
    }
    rec::Failure prepare(std::uint64_t expected) override {
        require(expected == bytes.size(), "unexpected staged byte count");
        return mode_ == "flush" ? rec::Failure{Status::write_failure, "injected flush"} : rec::Failure{};
    }
    rec::Failure read_back(std::uint64_t offset, std::uint8_t* data, std::size_t size) override {
        require(offset <= bytes.size() && size <= bytes.size() - offset, "invalid staging read");
        if (mode_ == "reread") return {Status::write_failure, "injected reread failure"};
        std::copy_n(bytes.data() + static_cast<std::size_t>(offset), size, data);
        if (mode_ == "corrupt" && size != 0) data[0] ^= 1;
        return {};
    }
    rec::Failure publish() override {
        if (mode_ == "publish") return {Status::publication_failure, "injected publication"};
        published = true;
        return {};
    }
    rec::Failure close() noexcept override {
        ++closed;
        return mode_ == "cleanup" || mode_ == "read-and-cleanup"
            ? rec::Failure{Status::cleanup_failure, "injected cleanup"} : rec::Failure{};
    }
    std::vector<std::uint8_t> bytes;
    unsigned closed{};
    bool published{};
private:
    std::string_view mode_;
};

void transfer_faults() {
    constexpr std::uint64_t length = 128 * 1024 + 19;
    for (const auto& [mode, status] : std::initializer_list<std::pair<std::string_view, Status>>{
        {"ok", Status::exported}, {"initial-read", Status::read_failure},
        {"short-read", Status::read_failure}, {"write", Status::write_failure},
        {"stall", Status::write_failure}, {"flush", Status::write_failure},
        {"reread", Status::write_failure}, {"corrupt", Status::write_failure},
        {"input-changed", Status::input_changed}, {"publish", Status::publication_failure},
        {"cleanup", Status::cleanup_failure}, {"read-and-cleanup", Status::read_failure}}) {
        Sink sink{mode};
        rec::Result result;
        result.plan.first_byte = 512;
        result.plan.file_size = length;
        unsigned reads = 0;
        detail::transfer(result, sink, [&](auto offset, auto* buffer, auto count) -> rec::Failure {
            require(offset == (reads == 0 ? 512ULL : 512ULL + 128 * 1024), "wrong read position");
            ++reads;
            if (mode == "initial-read" || mode == "read-and-cleanup" || (mode == "short-read" && reads == 2)) {
                return {Status::read_failure, "injected premature EOF"};
            }
            std::fill_n(buffer, count, static_cast<std::uint8_t>(reads));
            return {};
        }, [mode]() -> rec::Failure {
            return mode == "input-changed" ? rec::Failure{Status::input_changed, "injected metadata change"}
                                            : rec::Failure{};
        });
        const bool published = mode == "ok" || mode == "cleanup";
        require(sink.closed == 1 && result.error.status == status &&
                result.published == published && sink.published == published &&
                result.exported_bytes == (published ? length : 0), "transaction result mismatch");
        if (mode == "read-and-cleanup") require(static_cast<bool>(result.cleanup), "lost cleanup error");
        if (mode == "short-read") require(sink.bytes.size() == 128 * 1024, "no successful prefix");
        if (published) {
            require(sink.bytes.size() == length && sink.bytes[0] == 1 && sink.bytes.back() == 2,
                    "partial-write loop did not preserve the stream");
            using namespace fat32_recovery::integrity;
            Sha256 reference;
            require(reference.update(sink.bytes.data(), sink.bytes.size()) && result.stream_integrity.digest &&
                    reference.finalize() == *result.stream_integrity.digest &&
                    result.staging_integrity.state == State::match, "partial writes were double counted");
        }
        if (mode == "corrupt") {
            require(result.staging_integrity.state == fat32_recovery::integrity::State::mismatch,
                    "corrupted staging data did not report mismatch");
        }
    }
}

void native_cleanup() {
    const auto folder = fs::current_path();
    require(detail::open_output(folder, "../escape.bin").error.status == Status::unsafe_output_path,
            "accepted an unsafe basename");
    const auto stage = detail::open_output(folder, "test-output.bin");
    if (!stage.output) {
        std::cerr << stage.error.detail << " (native " << stage.error.native.value() << ")\n";
        throw std::runtime_error("could not create native staging object");
    }
    rec::Result result;
    result.plan.file_size = 128 * 1024 + 1;
    unsigned reads = 0;
    detail::transfer(result, *stage.output, [&](auto, auto* data, auto count) -> rec::Failure {
        if (++reads == 2) return {Status::read_failure, "injected short read"};
        std::fill_n(data, count, std::uint8_t{42});
        return {};
    }, [] { return rec::Failure{}; });
    require(result.error.status == Status::read_failure && !result.cleanup &&
            !result.published && fs::is_empty(folder), "failed native stream left a final or staged file");
}

void native_input_change() {
    const auto folder = fs::current_path();
    const auto source = folder / "mutable-input.bin";
    std::ofstream(source, std::ios::binary).put('A');
    auto input = fat32_recovery::ImageReader::open(source);
    require(static_cast<bool>(input), "cannot open mutable synthetic input");
    const auto initial = input.reader->snapshot();
    require(!initial.error && initial.size == 1, "cannot snapshot synthetic input");
    const auto stage = detail::open_output(folder, "changed-input.bin");
    require(static_cast<bool>(stage.output), "cannot stage change detection test");
    rec::Result result;
    result.plan.file_size = initial.size;
    detail::transfer(result, *stage.output, [&](auto offset, auto* bytes, auto count) -> rec::Failure {
        require(!input.reader->read_exact(offset, bytes, count), "cannot read synthetic input");
        return {};
    }, [&]() -> rec::Failure {
        const auto time = fs::last_write_time(source);
        std::ofstream(source, std::ios::binary).put('B');
        fs::last_write_time(source, time + std::chrono::seconds{2});
        const auto current = input.reader->snapshot();
        require(!current.error && current.size == initial.size && current.stamp != initial.stamp,
                "native file snapshot did not report a same-size change");
        return {Status::input_changed, "test source changed before publication"};
    });
    require(result.error.status == Status::input_changed && !result.published && !result.cleanup,
            "changed input did not prevent publication");
    input.reader.reset();
    require(fs::remove(source) && fs::is_empty(folder), "change detection left a staging or final artifact");
}
}  // namespace

int main() {
    try {
        transfer_faults();
        native_cleanup();
        native_input_change();
        std::cout << "Fault injection and native staging cleanup passed.\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
