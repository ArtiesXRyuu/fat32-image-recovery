# Part 05 directory and file analysis report

**Date** 2026-11-29\
**Part 05** IMPLEMENTED — RUNTIME VERIFICATION PENDING\
**Part 06 readiness** BLOCKED pending the shared Linux runtime checkpoint and separate authorization.

The handoff retained Part 01 as ACCEPTED WITH EXCEPTIONS and Parts 02–04 as IMPLEMENTED — RUNTIME VERIFICATION PENDING. Part 05 reused the read-only ImageReader, checked arithmetic, endian helpers, and validated FAT32 volume and FAT walker.

## Delivered work

- `include/fat32_recovery/directory/analysis.hpp` and `src/directory/` implement typed 32-byte entry metadata, display-safe SFN, checked LFN, timestamps, breadth-first directory analysis and deleted regular candidates.
- `include/fat32_recovery/fat32/volume.hpp` and `src/fat32/fat_table.cpp` add visitor-based deliberate chain termination while preserving full-chain callers.
- `src/cli/cli.cpp`, `src/cli/directory_scan.*` and `src/cli/info.*` integrate the recursive `list` and `deleted` commands and reuse existing reader diagnostics. `CMakeLists.txt` integrates the directory library.
- `tests/directory/analysis_tests.cpp`, `tests/directory/directory_fixtures.py`, `tests/CMakeLists.txt` and `tests/cli_smoke.cmake` add four registered scenarios and extend the existing help expectation. The other original scenarios and the 26-image FAT32 corpus were retained.
- `scripts/verify-runtime.sh` and `docs/runtime-validation.md` define the clean Linux Debug and Release checkpoint. The README, roadmap, requirements, architecture, environment, references, provenance and test plan record the changes. `docs/directory-analysis.md` documents the CLI, limits and candidate contract.

The scanner retains LFN fragments across directory cluster boundaries and falls back to SFN on failure. Timestamps retain unknown time-zone semantics. Directory traversal detects cycles and cross-links and caps depth, examined slots and visited clusters. The metadata-only deleted scan reports unknown recoverability and samples only the recorded first cluster. Candidate IDs bind a validated volume context, physical slot and raw metadata. Part 06 must revalidate those fields on the authorized input. [Implementation contract](directory-analysis.md)

## Windows verification

The installed x64 Visual Studio Community 2026 18.12.1 environment selected Windows SDK 10.0.26100.0. The project uses the v145 toolset and generated `stdcpp17` targets. MSBuild reported 18.12.3-1.26559.12+8df097b6f. CMake and CTest were 4.3.1-msvc1. CTest used Python 3.14.4.

| Executed command | Exit | Evidence |
| --- | ---: | --- |
| `VsDevCmd.bat -arch=amd64 -host_arch=amd64` | 0 | PASS. Developer shell initialized. |
| `cmake --preset windows-vs2026` | 0 | PASS. Configure and generate completed. |
| `cmake --build --preset windows-debug` | 0 | PASS. Final build emitted no warnings. |
| `cmake --build --preset windows-release` | 0 | PASS. Final build emitted no warnings. |
| `ctest --preset windows-debug -N` and `ctest --preset windows-release -N` | 0 each | PASS. Twenty scenarios listed in each configuration. |
| `ctest --preset windows-debug -R '^(fat32\|directory)\.fixtures$' -V` | 0 | PASS. Both Python fixture suites independently verified 26 existing and 3 new images. |
| `ctest --preset windows-debug -R '^directory\.core$' -V` | 8 | FAIL. The C++ child executed and returned 1. Its direct 32-byte slot assertions completed. The existing ImageReader failed to open `normal.img` with native Windows error 87 (ERROR_INVALID_PARAMETER), before any fixture parsing. The exact failing Windows API call remains unisolated. |
| `ctest --preset windows-debug -R '^(cli\.\|unit\.(checked_arithmetic\|endian\|image_reader\.regular)$)' --output-on-failure` | 8 | Arithmetic PASS. Seven CLI cases, endian and regular ImageReader were BLOCKED at launch. CTest or its wrappers reported an unknown launch error and no child exit code. Prior parts recorded WinError 4551 for comparable launch attempts. |
| `wsl --list --quiet` | 1 | WSL reported it was unavailable. Linux configure, build and CTest are NOT RUN. |

The initial MSVC C4244 warning in a test initializer was fixed by giving the fill value the destination byte type. The initial analysis test used an absolute path. Retrying with a relative fixture name in a project-local fixture directory exposed the same failure with native error 87. Windows CLI `info`, `list` and `deleted`, FAT32 core, ImageReader links and sparse scenarios, and Release execution are NOT RUN in this part. CTest registration and the Python fixture cases cover the build integration. The Git for Windows Bash syntax-check attempt failed during Bash startup with access denied. The script was confirmed to use LF line endings. Its runtime is pending on Linux.

## Integrity and outstanding verification

The 308 original files matched the Stage 02.1 inventory by relative path, size and SHA-256 before and after. The inventory contained 36 directories and 72,562,597 bytes. The 4,450-byte preserved `src/proje_2.cpp` matched SHA-256 `4FAFDA2408C07C76C7F457509EA6AC98FB02A9F01C98DFF52F3068FFD1543739`. Generated Visual Studio projects had no reference to the preserved file. The implementation uses no TestDisk or PhotoRec code. Backup remains USER CONFIRMED — NOT INDEPENDENTLY VERIFIED and is not a development blocker.

The following fixture SHA-256 values matched around the Windows child process that returned an image-open failure. This records the state of the synthetic fixtures during that attempt. Immutability during successful directory parsing remains unverified.

| Fixture | SHA-256 |
| --- | --- |
| `normal.img` | `9d2f0d1d7f277db46d8a8b2706d2f286d1202865f12dd73350f4ee78b6b07efe` |
| `cycle.img` | `59cfe259b3e80aa9aa97c50d5fa8564929770acffaaff852ca60a5b1eb1adef5` |
| `crosslink.img` | `0072a9fd299db590b1eeb45e45457cf8636eb4aab1639a6c0eac7798166ea643` |

The next gate is a clean run of all 20 shared CTest cases in both Linux configurations, including passing synthetic image digest checks after parser execution. Windows-specific file access still needs Windows verification. Unknown OEM bytes remain escaped, and deleted LFN fragments remain evidence without a proposed long name. Part 06 development and Git/GitHub operations did not take place. [Runtime procedure](runtime-validation.md)

## Part 05.1 runtime follow-up

Windows x64 Debug and Release passed `directory.core`, `directory.cli_list` and `directory.cli_deleted`. The image-open error was fixed through a minimal adjustment to `NtCreateFile` options. Fixture hashes matched after executed scans. The Linux gate remains mandatory. [Current results](part-05.1-report.md)
