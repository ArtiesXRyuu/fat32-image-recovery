#include "internal.hpp"
#include "../io/image_reader_native.hpp"

#include <cerrno>
#include <fcntl.h>
#include <linux/magic.h>
#include <sys/stat.h>
#include <sys/vfs.h>
#include <unistd.h>
#include <utility>

namespace fat32_recovery::recovery::detail {
namespace {

namespace fs = std::filesystem;

Failure failed(Status status, const char* detail, int code = errno) noexcept {
    return {status, detail, {code, std::generic_category()}};
}

class Fd {
public:
    explicit Fd(int fd = -1) noexcept : fd_{fd} {}
    ~Fd() { if (fd_ >= 0) ::close(fd_); }
    Fd(Fd&& other) noexcept : fd_{other.release()} {}
    Fd& operator=(Fd&& other) noexcept {
        Fd incoming{std::move(other)};
        std::swap(fd_, incoming.fd_);
        return *this;
    }
    int get() const noexcept { return fd_; }
    int release() noexcept { return std::exchange(fd_, -1); }
private:
    int fd_;
};

struct Directory {
    Fd fd;
    struct stat info{};
    Failure error;
};

Directory open_directory(const fs::path& path) {
    constexpr int flags = O_PATH | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC;
    Directory result{Fd{::open("/", flags)}, {}, {}};
    if (result.fd.get() < 0) {
        result.error = failed(Status::invalid_output_directory, "cannot open filesystem root");
        return result;
    }
    for (const auto& part : path.relative_path()) {
        Fd child{::openat(result.fd.get(), part.c_str(), flags)};
        if (child.get() < 0) {
            const int code = errno;
            const auto type = (code == ENOTDIR || code == ELOOP)
                            ? Status::unsafe_output_path : Status::invalid_output_directory;
            result.error = failed(type, "cannot open output directory component without following links", code);
            return result;
        }
        result.fd = std::move(child);
    }
    // Reopen the pinned directory itself for the post-publication directory sync.
    Fd ready{::openat(result.fd.get(), ".", O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC)};
    if (ready.get() < 0) {
        result.error = failed(Status::invalid_output_directory, "cannot acquire output directory");
        return result;
    }
    struct statfs filesystem{};
    if (::fstat(ready.get(), &result.info) < 0 || ::fstatfs(ready.get(), &filesystem) < 0) {
        result.error = failed(Status::invalid_output_directory, "cannot inspect output directory");
        return result;
    }
    if (!S_ISDIR(result.info.st_mode) || filesystem.f_type == PROC_SUPER_MAGIC ||
        filesystem.f_type == SYSFS_MAGIC) {
        result.error = {Status::unsafe_output_path, "unsupported output filesystem object"};
        return result;
    }
    result.fd = std::move(ready);
    return result;
}

class LinuxOutput final : public Output {
public:
    LinuxOutput(Directory directory, fs::path path, std::string name)
        : directory_{std::move(directory)}, path_{std::move(path)}, name_{std::move(name)} {}

    Failure start() {
        Fd proc{::open("/proc/self/fd", O_RDONLY | O_DIRECTORY | O_CLOEXEC)};
        struct statfs filesystem{};
        if (proc.get() < 0 || ::fstatfs(proc.get(), &filesystem) < 0) {
            return failed(Status::unsafe_output_path, "cannot open trusted procfs descriptor directory");
        }
        if (filesystem.f_type != PROC_SUPER_MAGIC) {
            return {Status::unsafe_output_path, "descriptor directory is not procfs"};
        }
        proc_ = std::move(proc);
        // O_EXCL is intentionally absent: an O_TMPFILE inode must be linkable later.
        const int fd = ::openat(directory_.fd.get(), ".", O_TMPFILE | O_RDWR | O_CLOEXEC, 0600);
        if (fd < 0) return failed(Status::write_failure, "cannot create unnamed staging file");
        stage_ = Fd{fd};
        return check_stage(0);
    }

    WriteResult write_some(const std::uint8_t* data, std::size_t size) override {
        ssize_t count;
        do {
            count = ::write(stage_.get(), data, size);
        } while (count < 0 && errno == EINTR);
        if (count < 0) return {0, failed(Status::write_failure, "cannot write staging file")};
        return {static_cast<std::size_t>(count), {}};
    }

    Failure prepare(std::uint64_t size) override {
        if (const auto error = check_stage(size)) return error;
        if (::fsync(stage_.get()) < 0) {
            return failed(Status::write_failure, "cannot flush staging file");
        }
        size_ = size;
        return {};
    }

    Failure read_back(std::uint64_t offset, std::uint8_t* bytes, std::size_t size) override {
        const auto error = fat32_recovery::detail::read_native(stage_.get(), offset, bytes, size);
        return error ? Failure{Status::write_failure, "cannot reread staging descriptor", error.native} : Failure{};
    }

    Failure publish() override {
        const auto current = open_directory(path_);
        if (current.error || current.info.st_dev != directory_.info.st_dev ||
            current.info.st_ino != directory_.info.st_ino) {
            return {Status::unsafe_output_path, "output directory identity changed", current.error.native};
        }
        if (const auto error = check_stage(size_)) return error;
        const auto descriptor = std::to_string(stage_.get());
        if (::linkat(proc_.get(), descriptor.c_str(), directory_.fd.get(), name_.c_str(),
                     AT_SYMLINK_FOLLOW) < 0) {
            const int code = errno;
            return failed(code == EEXIST ? Status::output_exists : Status::publication_failure,
                          "cannot publish staging inode without replacement", code);
        }
        published_ = true;
        return {};
    }

    Failure close() noexcept override {
        Failure error{};
        const int file = stage_.release();
        // Linux close releases the descriptor even when it reports EINTR. Never retry it.
        if (file >= 0 && ::close(file) < 0) {
            error = failed(Status::cleanup_failure, "cannot close staging file");
        }
        if (published_ && ::fsync(directory_.fd.get()) < 0 && !error) {
            error = failed(Status::cleanup_failure, "output published but directory sync failed");
        }
        return error;
    }

private:
    Failure check_stage(std::uint64_t size) const noexcept {
        struct stat info{};
        if (::fstat(stage_.get(), &info) < 0) {
            return failed(Status::write_failure, "cannot verify staging file");
        }
        if (!S_ISREG(info.st_mode) || info.st_nlink != 0 || info.st_dev != directory_.info.st_dev ||
            info.st_size < 0 || static_cast<std::uint64_t>(info.st_size) != size) {
            return {Status::write_failure, "staging type, identity, link count or size is inconsistent"};
        }
        return {};
    }

    Directory directory_;
    fs::path path_;
    std::string name_;
    Fd stage_;
    Fd proc_;
    std::uint64_t size_{};
    bool published_{};
};

}  // namespace

Failure verify_output_directory(const fs::path& path) {
    return open_directory(path).error;
}

OutputResult open_output_native(const fs::path& path, const std::string& name) {
    auto directory = open_directory(path);
    if (directory.error) return {nullptr, directory.error};
    auto stage = std::make_unique<LinuxOutput>(std::move(directory), path, name);
    if (const auto error = stage->start()) return {nullptr, error, stage->close()};
    return {std::move(stage), {}};
}

}  // namespace fat32_recovery::recovery::detail
