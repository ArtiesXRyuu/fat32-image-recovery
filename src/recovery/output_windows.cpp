#include "internal.hpp"
#include "../io/image_reader_native.hpp"
#include "../io/windows_handles.hpp"

#include <bcrypt.h>

#include <array>
#include <cstring>
#include <new>
#include <utility>

// The user-mode SDK omits the native prototype. Its information class is a 32-bit value.
extern "C" NTSYSAPI NTSTATUS NTAPI NtSetInformationFile(
    HANDLE, PIO_STATUS_BLOCK, PVOID, ULONG, ULONG);

namespace fat32_recovery::recovery::detail {
namespace {

namespace fs = std::filesystem;
namespace win = fat32_recovery::detail::windows;

Failure failed(Status status, const char* detail, DWORD code = GetLastError()) noexcept {
    return {status, detail, {static_cast<int>(code), std::system_category()}};
}

struct Directory {
    win::Handle handle;
    FILE_ID_INFO identity{};
    Failure error;
};

Directory open_directory(const fs::path& path) {
    auto parent = win::open_root(path);
    if (parent.error) {
        return {nullptr, {}, {Status::invalid_output_directory, "cannot verify output volume root",
                              parent.error.native}};
    }
    const auto relative = path.relative_path();
    if (relative.empty()) {
        return {nullptr, {}, {Status::unsafe_output_path, "choose a directory below the volume root"}};
    }
    for (auto it = relative.begin(); it != relative.end();) {
        const auto name = it->native();
        ++it;
        const bool last = it == relative.end();
        parent = win::open_child(parent.handle.get(), name, true, last ? FILE_ADD_FILE : 0,
            last ? FILE_SHARE_READ | FILE_SHARE_WRITE : FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
            !last);
        if (parent.error) {
            const auto type = parent.error.code == ReaderErrc::unsupported_file_type
                            ? Status::unsafe_output_path : Status::invalid_output_directory;
            return {nullptr, {}, {type, "cannot verify output directory component", parent.error.native}};
        }
    }
    FILE_ID_INFO id{};
    if (!GetFileInformationByHandleEx(parent.handle.get(), FileIdInfo, &id, sizeof(id))) {
        return {nullptr, {}, failed(Status::invalid_output_directory, "cannot identify output directory")};
    }
    return {std::move(parent.handle), id, {}};
}

bool same_identity(const FILE_ID_INFO& a, const FILE_ID_INFO& b) noexcept {
    return a.VolumeSerialNumber == b.VolumeSerialNumber &&
           std::memcmp(a.FileId.Identifier, b.FileId.Identifier, sizeof(a.FileId.Identifier)) == 0;
}

class WindowsOutput final : public Output {
public:
    WindowsOutput(Directory directory, fs::path path, const std::string& name)
        : directory_{std::move(directory)}, path_{std::move(path)}, name_{name.begin(), name.end()} {}

    ~WindowsOutput() override { (void)close(); }

    Failure start() {
        std::array<unsigned char, 16> random{};
        const auto rng = BCryptGenRandom(nullptr, random.data(), static_cast<ULONG>(random.size()),
                                         BCRYPT_USE_SYSTEM_PREFERRED_RNG);
        if (rng < 0) {
            return failed(Status::write_failure, "cannot generate staging name", RtlNtStatusToDosError(rng));
        }
        std::wstring staging = L".fat32-stage-";
        constexpr wchar_t hex[] = L"0123456789abcdef";
        for (const auto byte : random) {
            staging.push_back(hex[byte >> 4U]);
            staging.push_back(hex[byte & 15U]);
        }
        const auto bytes = static_cast<USHORT>(staging.size() * sizeof(wchar_t));
        UNICODE_STRING name{bytes, bytes, staging.data()};
        OBJECT_ATTRIBUTES attributes{};
        InitializeObjectAttributes(&attributes, &name, OBJ_CASE_INSENSITIVE | OBJ_DONT_REPARSE,
                                   directory_.handle.get(), nullptr);
        IO_STATUS_BLOCK io{};
        HANDLE handle{};
        const auto status = NtCreateFile(&handle, FILE_READ_DATA | FILE_WRITE_DATA | FILE_READ_ATTRIBUTES |
            DELETE | SYNCHRONIZE,
            &attributes, &io, nullptr, FILE_ATTRIBUTE_NORMAL, FILE_SHARE_READ, FILE_CREATE,
            FILE_OPEN_REPARSE_POINT | FILE_OPEN_NO_RECALL | FILE_SYNCHRONOUS_IO_NONALERT, nullptr, 0);
        if (status < 0) {
            return failed(Status::write_failure, "cannot exclusively create staging file",
                          RtlNtStatusToDosError(status));
        }
        stage_.reset(handle);
        return check_stage(0);
    }

    WriteResult write_some(const std::uint8_t* data, std::size_t size) override {
        DWORD count{};
        if (!WriteFile(stage_.get(), data, static_cast<DWORD>(size), &count, nullptr)) {
            return {0, failed(Status::write_failure, "cannot write staging file")};
        }
        return {count, {}};
    }

    Failure prepare(std::uint64_t size) override {
        if (const auto error = check_stage(size)) return error;
        if (!FlushFileBuffers(stage_.get())) {
            return failed(Status::write_failure, "cannot flush staging file");
        }
        size_ = size;
        return {};
    }

    Failure read_back(std::uint64_t offset, std::uint8_t* bytes, std::size_t size) override {
        const auto error = fat32_recovery::detail::read_native(
            reinterpret_cast<std::intptr_t>(stage_.get()), offset, bytes, size);
        return error ? Failure{Status::write_failure, "cannot reread staging handle", error.native} : Failure{};
    }

    Failure publish() override {
        const auto current = open_directory(path_);
        if (current.error || !same_identity(current.identity, directory_.identity)) {
            return {Status::unsafe_output_path, "output directory identity changed", current.error.native};
        }
        if (const auto error = check_stage(size_)) return error;
        alignas(FILE_RENAME_INFO) std::array<unsigned char, sizeof(FILE_RENAME_INFO) + 200 * sizeof(wchar_t)> raw{};
        auto* info = ::new (raw.data()) FILE_RENAME_INFO{};
        info->ReplaceIfExists = FALSE;
        // A bare name with a null root renames within the staging handle's own directory.
        info->RootDirectory = nullptr;
        info->FileNameLength = static_cast<DWORD>(name_.size() * sizeof(wchar_t));
        constexpr auto name_offset = offsetof(FILE_RENAME_INFO, FileName);
        std::memcpy(raw.data() + name_offset, name_.data(), info->FileNameLength);
        constexpr ULONG file_rename_information = 10;
        IO_STATUS_BLOCK io{};
        const auto status = NtSetInformationFile(stage_.get(), &io, raw.data(),
            static_cast<ULONG>(name_offset + info->FileNameLength), file_rename_information);
        if (status < 0) {
            const DWORD code = RtlNtStatusToDosError(status);
            return failed(code == ERROR_ALREADY_EXISTS || code == ERROR_FILE_EXISTS
                          ? Status::output_exists : Status::publication_failure,
                          "cannot rename staging handle without replacement", code);
        }
        published_ = true;
        return {};
    }

    Failure close() noexcept override {
        Failure error{};
        const auto handle = stage_.release();
        if (!handle) return error;
        if (!published_) {
            FILE_DISPOSITION_INFO disposition{TRUE};
            if (!SetFileInformationByHandle(handle, FileDispositionInfo, &disposition, sizeof(disposition))) {
                error = failed(Status::cleanup_failure, "cannot mark owned staging file for removal");
            }
        }
        if (!CloseHandle(handle) && !error) {
            error = failed(Status::cleanup_failure, "cannot close staging handle");
        }
        return error;
    }

private:
    Failure check_stage(std::uint64_t size) const noexcept {
        if (const auto error = win::inspect_handle(stage_.get(), false)) {
            return {Status::write_failure, "cannot verify staging object type", error.native};
        }
        FILE_STANDARD_INFO info{};
        FILE_ID_INFO id{};
        if (!GetFileInformationByHandleEx(stage_.get(), FileStandardInfo, &info, sizeof(info)) ||
            !GetFileInformationByHandleEx(stage_.get(), FileIdInfo, &id, sizeof(id))) {
            return failed(Status::write_failure, "cannot inspect staging handle");
        }
        if (id.VolumeSerialNumber != directory_.identity.VolumeSerialNumber || info.NumberOfLinks != 1 ||
            info.DeletePending || info.EndOfFile.QuadPart < 0 ||
            static_cast<std::uint64_t>(info.EndOfFile.QuadPart) != size) {
            return {Status::write_failure, "staging identity, links or size is inconsistent"};
        }
        return {};
    }

    Directory directory_;
    fs::path path_;
    std::wstring name_;
    win::Handle stage_;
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
    auto stage = std::make_unique<WindowsOutput>(std::move(directory), path, name);
    if (const auto error = stage->start()) return {nullptr, error, stage->close()};
    return {std::move(stage), {}};
}

}  // namespace fat32_recovery::recovery::detail
