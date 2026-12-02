# Read-only image reader

Part 03 introduces the independent `fat32_recovery_io` C++17 static library. Its public header is `include/fat32_recovery/io/image_reader.hpp`. The CLI continues to provide help and version only.

## API contract

| Operation | Contract |
|---|---|
| `ImageReader::validate_path(path)` | Performs syntax checks without opening the path. A successful result permits an attempt to open and verify a file. |
| `ImageReader::open(path)` | Opens an existing, verified regular file with read-only access. Returns an optional move-only reader plus a typed error on failure. Relative paths are interpreted against the current directory at open time. |
| `size()` | Returns the verified 64-bit file length captured at open. |
| `read_exact(offset, buffer, length)` | Reads exactly the requested bytes into caller-owned storage. The caller provides at least `length` writable bytes, with a maximum of 1 MiB per call. A zero-byte request succeeds from offset zero through the recorded end of file and may use a null pointer. A positive request ending past the recorded EOF fails before I/O. |
| Move and close | Move transfers ownership. Destruction releases the handle. A moved-from reader reports I/O failure for reads. Serialize calls on each reader instance. |

Check the returned error before consuming the buffer. A failed physical read can leave a partially filled prefix. A short read indicates premature EOF after the initial range validation. The reader has no write, creation, truncation or deletion operations. Another process can change a regular file in place, so a captured size and bounded reads cannot establish an immutable snapshot or detection of all same-size edits. Work on authorized, stable image copies.

`checked_arithmetic.hpp` exposes unsigned 64-bit checked addition and multiplication, subtraction-based range testing and explicit checked integral conversions across signed and unsigned types. Arithmetic and conversion failures return typed `NumericError` values. `endian.hpp` exposes `read_le16`, `read_le32` and `read_le64` with an optional result. Each validates the available span and accumulates individual bytes with shifts. The caller owns the underlying storage.

### Read errors

| Code | Meaning |
|---|---|
| `file_not_found` | A component or target could not be found. |
| `permission_denied` | Native access or sharing was refused. |
| `unsupported_file_type` | An opened object failed file, link, reparse, local-volume or analogous validation. |
| `invalid_path` | The path syntax is prohibited or the platform rejected the name. |
| `invalid_offset` | Offset exceeds the captured size, including for a zero-byte request. |
| `out_of_bounds` | The requested bytes exceed the available range from a valid offset. |
| `integer_overflow` | A required arithmetic operation or native type conversion cannot be represented. |
| `short_read` | EOF was encountered before a validated positive-length request completed. |
| `io_failure` | A different native operation failed, or the reader handle is unavailable. |
| `invalid_buffer_size` | The request exceeds the per-call cap or supplies a null pointer with positive length. |

`ReaderError::native` carries an available platform error code. Semantic checks can return an empty native code.

## Platform boundaries

**Windows.** Accepts ordinary drive-rooted paths and relative paths under a supported local drive. The syntax guard rejects UNC/device namespaces, alternate data streams, drive-relative paths, DOS device aliases and parent components. The adapter opens the drive root as a directory and verifies a disk handle and volume GUID root. Each subsequent segment is opened relative to the existing directory handle through the Windows SDK's `NtCreateFile`, with reparse prevention and `FILE_OPEN_NO_RECALL`. It checks the opened handle's file type, directory state and reparse tag. Symlinks, junctions, redirected root aliases, nonregular inputs, offline entries and reparse-tagged leaf files are rejected. Resident Microsoft Cloud Files directory tags are permitted as intermediate directory handles because lookup remains anchored to the already opened object. A provider that refuses relative no-reparse traversal causes a failed open. This native behavior, including Cloud Files traversal, remains pending runtime verification. Windows uses a signed checked seek and synchronous `ReadFile`. [Windows object attributes](https://learn.microsoft.com/en-us/windows/win32/api/ntdef/ns-ntdef-_object_attributes) · [Reparse tags](https://learn.microsoft.com/en-us/windows-hardware/drivers/ifs/reparse-point-tags) · [Win32 file positioning](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-setfilepointerex)

**Linux.** Rejects parent components, Windows-like namespace syntax and literal top-level `/dev`, `/proc` and `/sys` paths. The adapter walks one segment at a time using directory descriptors and `O_NOFOLLOW`. The leaf is first acquired with `O_PATH | O_NOFOLLOW` and checked with `fstat` before any data open. This rejects symlinks, FIFOs, sockets, devices and directories as leaf inputs without opening them for data. It also rejects procfs and sysfs leaf mounts. To avoid a second lookup of the user path, the adapter reopens the vetted inode read-only via its kernel-owned descriptor reference in `/proc/self/fd`. It verifies procfs and rechecks device/inode identity and regular-file type. Missing or inaccessible procfs causes a failed open. Reads use checked conversion to `off_t` and `pread` with `EINTR` retry. Linux builds and runtime remain unverified. [Linux open and O_PATH](https://man7.org/linux/man-pages/man2/open.2.html) · [Linux positioned I/O](https://man7.org/linux/man-pages/man2/pread.2.html)

On both platforms the initial syntax check is preliminary. Descriptor-relative lookup and opened-object checks reduce path-substitution exposure. The adapters rely on the operating system, mounted filesystem and trusted system namespace. They do not authenticate a file's origin, enforce containment within an authorized directory, or detect hard-link provenance. The API accepts regular files irrespective of their contents. FAT32 format validation belongs to Part 04.

## Part 05.1 Windows compatibility

Intermediate directory opens use `FILE_OPEN_REPARSE_POINT | FILE_OPEN_NO_RECALL | FILE_SYNCHRONOUS_IO_NONALERT`. The earlier additional `FILE_DIRECTORY_FILE` flag produced `STATUS_INVALID_PARAMETER` on `NtCreateFile`. The existing handle-based type, availability and reparse-tag checks enforce the directory and regular-file roles. Handle-relative lookup, `OBJ_DONT_REPARSE`, read-only access, RAII and read limits are retained. The CLI forwards native UTF-16 Windows paths through `wmain`. Debug and Release tests passed for resident files, Unicode paths, EOF, short reads and a sparse offset above 2 GiB. Windows live reparse denial and cloud-only placeholder behavior remain unverified. [Diagnosis and observed results](part-05.1-report.md#windows-error-87)
