#include "image_reader_native.hpp"
#include "fat32_recovery/util/checked_arithmetic.hpp"

#include <cerrno>
#include <fcntl.h>
#include <linux/magic.h>
#include <string>
#include <sys/stat.h>
#include <sys/vfs.h>
#include <unistd.h>
#include <utility>

namespace fat32_recovery::detail {
namespace {

class Descriptor {
public:
    explicit Descriptor(int value) noexcept : value_{value} {}
    ~Descriptor() { if (value_ >= 0) ::close(value_); }
    Descriptor(const Descriptor&) = delete;
    Descriptor& operator=(const Descriptor&) = delete;
    Descriptor(Descriptor&& other) noexcept : value_{other.release()} {}
    Descriptor& operator=(Descriptor&& other) noexcept {
        Descriptor incoming{std::move(other)};
        std::swap(value_, incoming.value_);
        return *this;
    }
    int get() const noexcept { return value_; }
    int release() noexcept { return std::exchange(value_, -1); }

private:
    int value_;
};

ReaderError posix_error(int value) noexcept {
    const auto error = std::error_code{value, std::generic_category()};
    switch (value) {
    case ENOENT: return {ReaderErrc::file_not_found, error};
    case EACCES:
    case EPERM: return {ReaderErrc::permission_denied, error};
    case ELOOP:
    case ENOTDIR:
    case EISDIR: return {ReaderErrc::unsupported_file_type, error};
    case EINVAL:
    case ENAMETOOLONG: return {ReaderErrc::invalid_path, error};
    case EOVERFLOW: return {ReaderErrc::integer_overflow, error};
    default: return {ReaderErrc::io_failure, error};
    }
}

}  // namespace

NativeOpenResult open_native(const std::filesystem::path& absolute_path) {
    constexpr int directory_flags = O_PATH | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC;
    Descriptor node{::open("/", directory_flags)};
    if (node.get() < 0) {
        return {-1, 0, posix_error(errno)};
    }
    const auto relative = absolute_path.relative_path();
    for (auto component = relative.begin(); component != relative.end();) {
        const auto name = component->native();
        ++component;
        const int flags = component == relative.end()
                            ? O_PATH | O_NOFOLLOW | O_CLOEXEC : directory_flags;
        Descriptor next{::openat(node.get(), name.c_str(), flags)};
        if (next.get() < 0) {
            return {-1, 0, posix_error(errno)};
        }
        node = std::move(next);
    }

    struct stat verified{};
    if (::fstat(node.get(), &verified) < 0) {
        return {-1, 0, posix_error(errno)};
    }
    if (!S_ISREG(verified.st_mode)) {
        return {-1, 0, {ReaderErrc::unsupported_file_type}};
    }
    struct statfs source_filesystem{};
    if (::fstatfs(node.get(), &source_filesystem) < 0) {
        return {-1, 0, posix_error(errno)};
    }
    if (source_filesystem.f_type == PROC_SUPER_MAGIC || source_filesystem.f_type == SYSFS_MAGIC) {
        return {-1, 0, {ReaderErrc::unsupported_file_type}};
    }

    // A procfs descriptor reference reopens the pinned inode, not the input name.
    const auto descriptor_name = std::to_string(node.get());
    Descriptor process_fds{::open("/proc/self/fd", O_RDONLY | O_DIRECTORY | O_CLOEXEC)};
    if (process_fds.get() < 0) {
        return {-1, 0, {ReaderErrc::io_failure, posix_error(errno).native}};
    }
    struct statfs filesystem{};
    if (::fstatfs(process_fds.get(), &filesystem) < 0) {
        return {-1, 0, posix_error(errno)};
    }
    if (filesystem.f_type != PROC_SUPER_MAGIC) {
        return {-1, 0, {ReaderErrc::unsupported_file_type}};
    }
    Descriptor file{::openat(process_fds.get(), descriptor_name.c_str(),
                             O_RDONLY | O_NONBLOCK | O_CLOEXEC)};
    if (file.get() < 0) {
        return {-1, 0, posix_error(errno)};
    }
    struct stat reopened{};
    if (::fstat(file.get(), &reopened) < 0) {
        return {-1, 0, posix_error(errno)};
    }
    if (!S_ISREG(reopened.st_mode) || reopened.st_dev != verified.st_dev ||
        reopened.st_ino != verified.st_ino) {
        return {-1, 0, {ReaderErrc::unsupported_file_type}};
    }
    const auto length = checked_integer_cast<std::uint64_t>(reopened.st_size);
    if (!length) {
        return {-1, 0, {ReaderErrc::integer_overflow}};
    }
    return {file.release(), length.value, {}};
}

void close_native(std::intptr_t handle) noexcept {
    ::close(static_cast<int>(handle));
}

ImageSnapshot snapshot_native(std::intptr_t handle) noexcept {
    struct stat info{};
    if (::fstat(static_cast<int>(handle), &info) < 0) {
        return {{}, 0, posix_error(errno)};
    }
    using U = std::uint64_t;
    return {{static_cast<U>(info.st_dev), static_cast<U>(info.st_ino),
             static_cast<U>(info.st_mtim.tv_sec), static_cast<U>(info.st_mtim.tv_nsec),
             static_cast<U>(info.st_ctim.tv_sec), static_cast<U>(info.st_ctim.tv_nsec)},
            static_cast<U>(info.st_size), {}};
}

ReaderError read_native(std::intptr_t handle, std::uint64_t offset, std::uint8_t* buffer,
                        std::size_t length) noexcept {
    if (!checked_integer_cast<ssize_t>(length)) {
        return {ReaderErrc::integer_overflow};
    }
    std::size_t complete = 0;
    while (complete < length) {
        const auto absolute = checked_add(offset, static_cast<std::uint64_t>(complete));
        if (!absolute) {
            return {ReaderErrc::integer_overflow};
        }
        const auto position = checked_integer_cast<off_t>(absolute.value);
        if (!position) {
            return {ReaderErrc::integer_overflow};
        }

        const auto remaining = length - complete;
        const auto count = ::pread(static_cast<int>(handle), buffer + complete, remaining,
                                    position.value);
        if (count < 0) {
            const int error = errno;
            if (error == EINTR) {
                continue;
            }
            return posix_error(error);
        }
        if (count == 0) {
            return {ReaderErrc::short_read};
        }
        const auto copied = static_cast<std::size_t>(count);
        if (copied > remaining) {
            return {ReaderErrc::io_failure};
        }
        complete += copied;
    }
    return {};
}

}  // namespace fat32_recovery::detail
