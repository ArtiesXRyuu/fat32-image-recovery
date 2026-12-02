# Architecture plan

## Baseline decision

Preserve the byte-exact university source and cite its entry point and listing loop. Reassess recovery options if the missing four C files, three headers and Linux build definition become available with provenance. The roadmap below describes the bounded FAT32 design if the user explicitly approves implementation of missing components. The archived Visual Studio files are historical evidence with external paths.

## Responsibilities and data flow

| Proposed file | Responsibility |
|---|---|
| `src/cli.cpp` | Validate one operation and its arguments. Render info, listings, candidate decisions and diagnostic statuses. Keep legacy option meanings as reference for the future CLI. |
| `src/image_reader.{hpp,cpp}` | Open and verify a regular read-only file. Use exact binary reads with a 64-bit length, representability checks for stream offsets and explicit seek/short-read errors. Limit allocations by reading bounded ranges. |
| `src/fat32.{hpp,cpp}` | Decode little-endian BPB fields and directory records from bytes, validate geometry and FAT capacities, select the active FAT and bound all traversal. Return typed values or diagnostic errors. |
| `src/recovery.{hpp,cpp}` | Assess selected candidate bounds, eligibility and uncertainty, then stream allowed bytes to safe output with an evidence record. |
| `CMakeLists.txt`, `tests/` | Compile the portable core and CLI separately from the historical source. Exercise units and CLI against synthetic inputs through CTest. |

The CLI opens an image through the reader. Parsed geometry, FAT state and directory entries provide the candidate plan. Only explicit export invokes the output writer. The writer never receives a writable handle to the input.

### Parsing and traversal

Validate all lengths before reading. Decode fixed-width integers without struct overlays. Use checked addition and multiplication, then check `offset <= length` and `size <= length - offset`. Validate BPB consistency, FAT32 cluster count and table capacity before computing data offsets. Honor BPB mirroring and active FAT selection. Reject contradictory required mirrored FAT entries instead of silently blending copies. Mask FAT32 entries to 28 bits. Distinguish free, reserved, bad and EOC values and bound traversal with a visited set and a volume-derived limit. Iterate complete 32-byte entries and apply the name-byte end marker before attribute decisions.

### Export and portability

Check a candidate's complete extent and current allocation before copying any payload. Keep output names independent of on-image text. Open outputs exclusively in a dedicated approved directory, reject aliases and redirected targets, and commit only a complete copy using a no-clobber strategy supported by the platform. Verify input file type at open time and use a small platform adapter where needed for handle validation or safe output publication. A standard binary stream is sufficient for bounded portable reads when the opened-file guarantees can be maintained. Keep the FAT parser independent of operating-system APIs.

Use C++17 with an explicit required standard and extensions disabled. Proposed verification starts on Windows x64 with MSVC and Linux x64 with GCC on supported installations. CMake 3.21 is a proposed feature floor for the VS 2022 generator, with actual installed versions to be pinned and recorded before support claims. Prefer the standard library and CTest. Use platform hash tools for fixture evidence initially and avoid bundling external recovery software. See the [decision references](references.md).

## Stage 02.1 baseline decision

The earlier plan remains the preferred portable design. The submissions differ in entry point, API and provenance. Preserve `src/proje_2.cpp` as the first-party historical reference. The CMake C99 submission uses a hello-world entry and separate TestDisk/PhotoRec-derived code with media-write capabilities. Do not adopt that tree as the application baseline. The capstone's module map and the older report's examples can inform independent design and fixture coverage.

If original dependencies become available, compare their interfaces and provenance and preserve eligible behavior. Otherwise proceed only after the user authorizes implementing the missing image-reader, parser and export layers. Keep read failures explicit through the export pipeline. Any short read must prevent final publication, including after previous complete chunks. Static comparison (workspace record)

## Part 01 approved architecture direction

This design implements the v1.0.0 scope in the [binding ten-part plan](implementation-roadmap.md#binding-ten-part-plan). The historical narrow plans above describe earlier proposals. The preserved `src/proje_2.cpp` stays in place as an archival reference and is excluded from all compilation targets. The independent implementation uses modern filenames and types.

| Boundary | Planned responsibility |
|---|---|
| CLI and results | Parse one explicit command, route image analysis, enumeration, candidate recovery, carving or verification, and serialize one stable result. Validate invocation before opening any file. Keep paths and binary detail out of default machine diagnostics where unnecessary. |
| Native input and byte decoding | Read one validated regular file through an RAII native handle. Have platform adapters for opened-object checks and exact positioned reads. Decode unsigned LE/BE values from bounded byte views. |
| FAT32 volume and directories | Derive validated geometry once. Traverse FAT chains and directories with cycle checks and volume-derived work limits. Decode SFN and validated UTF-16 LFN to UTF-8. Emit typed directory metadata and data extents separate from display paths. |
| Recovery plans | For metadata recovery, build a checked allocation-aware contiguous extent using the deleted record and file size. For carving, stream over the data region and validate JPEG/PNG structures without requiring directory entries or former FAT chains. Report both kinds of evidence distinctly. |
| Output transaction | Accept only prevalidated read extents and generated basenames. Open and validate a dedicated output directory. Create a unique staging file exclusively and publish same-directory without replacement after a successful exact copy. Reject input aliases, redirecting path components, target collisions and incomplete writes. |
| Integrity and reporting | Incrementally hash image/extent bytes as required by the command and stream output alongside validation. Compare an expected SHA-256 only when supplied. Generate deterministic text and UTF-8 JSON from a shared data model. |
| Tests | Generate local, deterministic regular-file fixtures and known-payload manifests. Keep reusable parser tests independent of native I/O, and exercise native file safety and the CLI end to end. |

The normal data flow is CLI → validated file handle → checked volume/byte reader → enumerator, recovery planner or format scanner → optional output transaction → report. The output code has no writable input handle. Linux can use directory descriptors, no-follow opens, file identity checks and a no-replace publish operation. Windows can use ordinary file paths, `CreateFileW` with explicit access and creation modes, opened-file identity and reparse checks and a same-directory no-replace rename. The exact platform primitive and its guarantees are verified during Parts 03 and 06. Reject raw paths before native open and test device-like strings without opening a device.

Use checked 64-bit range arithmetic before platform narrowing conversions and before each buffer allocation. Bound scan windows and candidate lengths, preserve cross-window signatures and reject declared lengths that exceed the validated region. JPEG parsing tracks marker framing and entropy-scan boundaries. PNG validates chunk bounds, type ordering and CRC. Structural checks are separate from full pixel decoding or identity verification. Filesystem-derived names are display data. Report formatting escapes untrusted strings and never uses them to construct output paths. Use native x64 Windows and Linux qualification and keep first-release runtime dependencies limited to standard-library and platform facilities.

## Part 02 implementation boundary

The independent `fat32-recovery` process entry point is `src/main.cpp`. It passes arguments and stdout/stderr to the `fat32_recovery_cli` library through `include/fat32_recovery/cli.hpp`. The dispatcher exposes help and version and returns usage errors with exit 2. Future info, list, deleted, recover, carve and report commands can extend the dispatcher as their independently authorized parts arrive.

The executable and CLI library are explicit C++17 targets. Tests are registered separately through CTest and exercise the actual executable. The historical `src/proje_2.cpp` remains excluded. See the [Part 02 structure and build decisions](part-02-report.md#delivered-structure-and-build-decisions).

## Part 03 reader boundary

The independent `fat32_recovery_io` static library contains the shared `ImageReader` API and one selected native adapter. The library accepts validated regular-file paths through native opened-handle checks and exposes only captured file size and exact read into caller-owned buffers. Numeric and endian utilities are header-only. FAT32 geometry will consume this interface in Part 04. The CLI keeps the Part 02 connection points. [API, error codes and platform limitations](image-reader.md)

## Part 04 core parsing boundary

`fat32_recovery_fat32` depends on `fat32_recovery_io`. The core owns one verified image reader and exposes immutable boot and geometry data, bounded reads, FAT entries and chain results. The boot, geometry, FAT and auxiliary modules keep concerns separate. Only the CLI renders text. Future directory traversal can use validated cluster offsets and a completed chain. [API and policy](fat32-core.md)

## Part 05 directory analysis boundary

`fat32_recovery_directory` consumes the validated volume API. The FAT walker accepts an optional visitor and distinguishes a deliberate stop from EOC, a resource limit or a fault. Directory analysis uses that visitor to respect the logical end marker without traversing successors. Slot parsing, LFN validation, traversal and deleted candidate classification feed structured entries and scan statuses to the CLI. [Directory API and limits](directory-analysis.md)

## Part 06 recovery layer

`fat32_recovery_recovery` depends on the directory and Volume APIs. Planning revalidates the ID, raw slot, cluster extent and active ownership. Orchestration compares native input snapshots and drives an exact streaming transaction through Windows and Linux output implementations. The CLI only parses the request and formats the result. [Recovery API](recovery-engine.md) · [Output security](output-security.md)

## Part 07 carving layer

`fat32_recovery_carving` is independent of the CLI. A bounded scanner feeds a cached extent cursor and separate JPEG and PNG validators. A typed batch result records candidates and publication outcomes. Export reuses the Part 06 directory validation, snapshot comparison, staging and publication boundaries. [Carving design](carving-engine.md) · [Output boundary](output-security.md)

## Part 08 integrity and report layer

`fat32_recovery_integrity` owns portable SHA-256 and uses the read-only reader for extent hashing. The shared output transaction records an accepted-stream hash and rereads the staging handle before atomic publication. `fat32_recovery_reporting` maps structured operation results to bounded JSON and text using a single tree. The CLI keeps prior defaults. [Integrity design](integrity-engine.md) · [Reporting design](reporting.md)
