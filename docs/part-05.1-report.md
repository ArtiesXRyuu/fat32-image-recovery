# Part 05.1 runtime validation and Windows compatibility report

**Date** 2026-11-30\
**Status** WINDOWS RUNTIME VERIFIED — LINUX VERIFICATION PENDING for the Windows scenarios executed. Live Windows link rejection is NOT RUN.\
**Part 06** BLOCKED — PRE-RECOVERY VALIDATION REQUIRED

Part 01 remains ACCEPTED WITH EXCEPTIONS. Parts 02–05 previously awaited runtime verification. This follow-up covered the existing CLI, secure reader, FAT32 parser and directory analysis. It adds no recovery features.

## Environment and process startup

Visual Studio Community 2026 18.12.1 initialized with `VsDevCmd.bat -arch=amd64 -host_arch=amd64` (exit 0). Clean CMake configure identified MSVC 19.52.37029.0 (v145, x64) and SDK 10.0.26100.0. MSBuild reported 18.12.3.55912. CMake and CTest reported 4.3.1-msvc1. CTest used Python 3.14.4.

Before changing source, direct Debug and Release launches of `--help` and `--version` started, returned application exit 0 and produced empty stderr. Help printed eight lines of usage, including `info`, `list` and `deleted`. Version printed `fat32-recovery 0.1.0-dev`. The previous WinError 4551 launch block was not observed. The Smart App Control change was user-managed, and this task made no Windows security changes.

## Baseline and regression suite

The baseline used `cmake --preset windows-vs2026 --fresh` and `cmake --build --preset windows-debug --clean-first` and `cmake --build --preset windows-release --clean-first`. The final regression used `cmake --preset windows-vs2026` and both build presets after the changes. Configure and all four builds exited 0 with no compiler warnings. Both test passes used `ctest --preset windows-debug --output-on-failure -V` and `ctest --preset windows-release --output-on-failure -V`.

| Run | Registered | PASS | FAIL | BLOCKED at launch | NOT RUN | CTest exit | Wall time |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Baseline Debug | 20 | 11 | 8 | 0 | 1 | 8 | 35.94 s |
| Baseline Release | 20 | 11 | 8 | 0 | 1 | 8 | 32.65 s |
| Final Debug | 20 | 19 | 0 | 0 | 1 | 0 | 47.74 s |
| Final Release | 20 | 19 | 0 | 0 | 1 | 0 | 47.88 s |

| Existing CTest cases | Baseline Debug and Release | Final Debug and Release |
| --- | --- | --- |
| `cli.help`, `cli.version`, `cli.invalid_argument`, `cli.unknown_command`, `cli.missing_command`, `cli.extra_argument`, `cli.conflicting_options` | PASS | PASS |
| `unit.checked_arithmetic`, `unit.endian` | PASS | PASS |
| `unit.image_reader.regular`, `unit.image_reader.sparse` | FAIL, native error 87 | PASS |
| `unit.image_reader.links` | NOT RUN, setup skipped | NOT RUN, setup returned Win32 1314 |
| `fat32.fixtures`, `directory.fixtures` | PASS | PASS |
| `fat32.core`, `fat32.cli_valid`, `fat32.cli_invalid` | FAIL, image open | PASS |
| `directory.core`, `directory.cli_list`, `directory.cli_deleted` | FAIL, image open | PASS |

All eight baseline failures ran and hit the reader error pathway. They are recorded as application failures. CTest reports a passing exit while omitting the skipped link case from its pass percentage. The counts above enumerate actual scenarios.

## Windows error 87

An isolated C++17 diagnostic copy instrumented the reader and opened a local eight-byte synthetic file with a relative path. It used the same root handle validation, no-reparse per-component lookup and post-open verification as the baseline. It logged the operation and numeric status without names. The first intermediate directory call in `src/io/image_reader_windows.cpp:100` failed. Direct comparison on the same fixture changed only `CreateOptions`.

| Observation | Baseline probe | Probe without `FILE_DIRECTORY_FILE` |
| --- | --- | --- |
| Desired access (`ACCESS_MASK`) | `0x00100081` | Same |
| `OBJECT_ATTRIBUTES.Attributes` (`ULONG`) | `0x00001040` | Same |
| Share flags and disposition (`ULONG`) | Read, write and delete sharing, `FILE_OPEN` | Same |
| `CreateOptions` (`ULONG`) for intermediate directory | `0x00600021` | `0x00600020` |
| Result | Returned `NTSTATUS 0xC000000D` and `RtlNtStatusToDosError` mapped it to `87`. Probe exit 1. | Eight intermediate components and the leaf opened. Captured size 8. Probe exit 0. |

`NtCreateFile` receives a `PHANDLE`, `POBJECT_ATTRIBUTES` with a directory `HANDLE` and relative `UNICODE_STRING`, and `PIO_STATUS_BLOCK`. The failing status was captured from its return value and converted immediately. The diagnostic captured `GetLastError` only at the failure of an instrumented Win32 call. No such Win32 call produced the original error. Microsoft's compatible options table excludes the reparse/no-recall flags from the `FILE_DIRECTORY_FILE` set. The production fix removes the redundant type option and keeps the opened-handle type test. [Microsoft NtCreateFile](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ntifs/nf-ntifs-ntcreatefile) · [Microsoft error 87](https://learn.microsoft.com/en-us/windows/win32/debug/system-error-codes--0-499)

## Defect review and corrections

| Location | Severity | Root cause and correction | Regression evidence |
| --- | --- | --- | --- |
| `src/io/image_reader_windows.cpp:97–107` | High | Incompatible options rejected regular images during intermediate directory lookup. Drop `FILE_DIRECTORY_FILE` and keep read-only handle-relative opens, `OBJ_DONT_REPARSE`, `FILE_OPEN_REPARSE_POINT`, no recall, opened-handle type and tag checks, and RAII. | Diagnostic comparison, `unit.image_reader.regular`, sparse, FAT32 and directory suites. |
| `src/main.cpp:6`, `src/cli/cli.cpp:11` and `include/fat32_recovery/cli.hpp:8` | Medium | Narrow Windows CRT arguments could lose code points before path validation. Use `wmain` and the native path character type. The Linux entry point keeps byte arguments. | `fat32.cli_valid` compares successful relative and absolute Unicode paths containing spaces and Turkish and Japanese characters. It checks missing-image stderr and exit independently. |
| `tests/unit/image_reader_fixtures.cmake:57`, `tests/unit/image_reader_tests.cpp:129` | Medium | The reader fixture wrapper could print matched hashes after a failed process launch. Link setup skipped for every creation error. Require a process exit code before post-run evidence and skip only recognized permission or support errors. | Executed both Windows configurations. Link setup reported code 1314 explicitly. Regular reading verified the independent expected truncation bytes and immutable fixtures. |
| `tests/fat32/core_tests.cpp:163` | Verification gap | The 65,536-step hard cap lacked a boundary-size regression. Add a deterministic valid 65,537-cluster image and check the resource-limit classification, prefix and EOC. | `fat32.core` passed in Debug, Release and ASan. |

The source review covered fixed-size reads, checked arithmetic and range validation, signed conversions, native error and handle lifetime, the FAT region and data boundaries, LFN ordinal and UTF-16 bounds, bounded directory traversal, candidate-ID scope and terminal-safe output. The executed core cases covered the FAT32 65,525-cluster threshold, reserved entries, the 28-bit mask, FAT mirroring and selection, cycles, FSInfo, backup sectors and malformed or truncated volumes. The directory cases covered attribute 0x00 as a regular file, a fully populated final cluster, invalid LFN fallback, an LFN across clusters, timestamps, nested noncontiguous traversal, data bounds, cycles, cross-links, deleted directory exclusion and stable metadata-only candidate IDs. No additional production defect was confirmed by the review.

## Windows filesystem and CLI behavior

| Check | Result |
| --- | --- |
| Resident synthetic inputs in the OneDrive workspace, regular and empty files, missing and directory paths | PASS in Debug and Release. |
| Relative and absolute nested paths, spaces, Unicode and Turkish characters | PASS through both ImageReader and the actual CLI. |
| EOF and boundary checks, 1 MiB request bound, move lifetime, expected short read, checked seek above 2 GiB | PASS. The large-offset case used a marked sparse synthetic file. |
| Raw device, namespace, named-pipe, ADS and unsupported path spellings | PASS via the syntax guard. Tests did not open devices or pipe endpoints. |
| Live symbolic link and junction rejection | NOT RUN. Link fixture creation returned 1314. A project-local junction setup probe returned access denied. No settings or privileges were changed. |
| Cloud-only placeholder rejection and other backing providers | NOT RUN. Resident file compatibility was tested in the existing workspace. |

Direct final Debug CLI samples supplement the same expected outputs checked in both CTest configurations.

| Command | Application exit | Observed output |
| --- | ---: | --- |
| `--help` | 0 | Usage and five command entries, empty stderr. |
| `--version` | 0 | `fat32-recovery 0.1.0-dev`, empty stderr. |
| `info normal.img` | 0 | 34,089,472 image and declared volume bytes, root cluster 2, empty stderr. |
| `list normal.img` | 0 | `Scan status: complete`, 30 active entries, empty stderr. |
| `deleted normal.img` | 0 | Two entries, `Recoverability: unknown`, empty stderr. |
| `list cycle.img` | 1 | Incomplete scan on stdout and a FAT cycle error on stderr. |
| `info missing.img` | 1 | Empty stdout and `error: cannot open image: file not found`. |
| `--unexpected`, `unknown` | 2 each | Empty stdout and usage diagnostics on stderr. |

CTest also verified invalid boot signature rejection, unsupported usage, malformed directory metadata and safe handling of image-derived control characters. Directory metadata remains separate from file contents.

## AddressSanitizer and Linux

The installed MSVC AddressSanitizer ran a separate `RelWithDebInfo` build in `build/part051-78a5190d/asan`. Configure used the Windows preset with an isolated `-B`, `-DCMAKE_CXX_FLAGS=\"/DWIN32 /D_WINDOWS /GR /EHsc /fsanitize=address\"` and `-DCMAKE_EXE_LINKER_FLAGS_RELWITHDEBINFO=\"/DEBUG /INCREMENTAL:NO\"`. Build used `cmake --build <asan-tree> --config RelWithDebInfo`. The final build was warning-free. Earlier ASan build attempts passed their selected tests but exposed missing debug symbols or exception flags. The final flags restored both. The configure, build and filtered CTest commands exited 0. CTest ran 9 selected cases in 7.83 s, covering reader regular, arithmetic, endian, FAT32 core/CLI and directory core/CLI. It reported no sanitizer findings. [Microsoft ASan build limitations](https://learn.microsoft.com/en-us/cpp/sanitizers/asan-known-issues)

`wsl --list --quiet` exited 1 and reported WSL unavailable. Linux configuration, both builds, procfs checks, symlink denial and CTest were **NOT RUN**. Run the [Linux checkpoint](runtime-validation.md) on the authorized Linux computer. Linux results cannot establish Windows-specific reparse behavior.

## Integrity

The 29 established synthetic fixtures were regenerated. The FAT32 core generated one additional hard-cap fixture and compared the hashes of all 27 immutable core fixtures after the parser executed. The directory harness compared the three immutable directory fixtures after actual core and CLI analysis. The direct CLI replay matched both image hashes before and after the command sequence. Reader fixtures and the sparse image also matched. The expected reader truncation `01234567` to `01` produced SHA-256 `938db8c9f82c8cb58d3f3ef4fd250036a48d26a712753d2fde5abd03a85cabf4`. The FAT32 mutation retained exactly the initial 16,392 bytes, with SHA-256 `aa2d4e1801868b4db59f0850eee765938783057893df285bcc1ff0a667fc3c30`.

| Sample immutable fixture | Observed SHA-256 |
| --- | --- |
| Primary FAT32 image | `d6b8c7a15dc0597d25557e4ce16ee01547178f7edd01b9e245f587112318f49f` |
| Directory normal image | `9d2f0d1d7f277db46d8a8b2706d2f286d1202865f12dd73350f4ee78b6b07efe` |
| Directory cycle image | `59cfe259b3e80aa9aa97c50d5fa8564929770acffaaff852ca60a5b1eb1adef5` |
| Directory cross-link image | `0072a9fd299db590b1eeb45e45457cf8636eb4aab1639a6c0eac7798166ea643` |
| Sparse reader image | `5c9c68ebd5c6c634f6866d66fb6de60367f772b6ffce9355778e9ac621df01de` |

Beginning and final checks matched the relative paths, lengths and SHA-256 of all 308 original files, across 36 directories and 72,562,597 bytes. The preserved `src/proje_2.cpp` remains 4,450 bytes and has SHA-256 `4FAFDA2408C07C76C7F457509EA6AC98FB02A9F01C98DFF52F3068FFD1543739`. Generated Visual Studio targets exclude it. The backup remains USER CONFIRMED — NOT INDEPENDENTLY VERIFIED and is nonblocking. No TestDisk or PhotoRec code was used and no Git or GitHub operations were performed.

## Acceptance

| Criterion | Result | Evidence |
| --- | --- | --- |
| VAL-01 | PASS | Direct Debug and Release process launches and correct exit 0 for help and version. |
| VAL-02 | PASS | Error 87 isolated to `NtCreateFile` and reproduced with the original option set. |
| VAL-03 | PASS | Option corrected while retaining the existing safety checks. Live Windows reparse behavior remains a separate unexecuted test. |
| VAL-04 | PASS | Final Windows Debug build exit 0. |
| VAL-05 | PASS | Final Windows Release build exit 0. |
| VAL-06 | NOT RUN for the link check | Debug ran 19 successful cases with zero failures. Link rejection could not be exercised. |
| VAL-07 | NOT RUN for the link check | Release ran 19 successful cases with zero failures. Link rejection could not be exercised. |
| VAL-08 | PASS | CLI outputs, usage, malformed metadata and negative image paths verified. |
| VAL-09 | PASS | FAT32 and directory regressions passed in both configurations. |
| VAL-10 | PASS | Immutable input SHA-256 matched after analysis and intentional mutations matched expected bytes. |
| VAL-11 | PASS | Original source inventory and preserved copy matched before and after. |
| VAL-12 | PASS | Linux availability checked and runtime reported as NOT RUN. |
| VAL-13 | PASS | Technical documents and historical report follow-ups updated. |
| VAL-14 | PASS for gate evaluation | Part 06 remains BLOCKED. Shared Linux Debug and Release execution and separate authorization are outstanding. |

## Files and evidence

Production changes are in `include/fat32_recovery/cli.hpp`, `src/main.cpp`, `src/cli/cli.cpp` and `src/io/image_reader_windows.cpp`. Regression changes are in `tests/unit/image_reader_tests.cpp`, `tests/unit/image_reader_fixtures.cmake`, `tests/fat32/core_tests.cpp` and `tests/fat32/fixtures.py`. The README, roadmap, environment, test plan, provenance, ImageReader, FAT32 core, directory analysis, runtime procedure, references and Part 02–05 reports received append-only validation updates.

Project-local evidence is under `build/part051-78a5190d/`, including `baseline-*-ctest.log`, `regression-*-ctest.log`, `baseline-direct-cli.log`, `final-direct-cli.log` and `asan-final-ctest.log`. Native link rejection and cloud-only placeholders still require Windows evidence. No Part 06 development began.

## External Linux baseline closure

User-provided independent validation reported Linux Debug 20/20 and Release 20/20 with 57/57 manifest matches. Before Part 06 implementation, the local source archive's SHA-256 matched `42912d6aa88f540724dc08425b6845937668120cbfc8058f328f3074aa5c20f4`, and all 40 non-document files matched the workspace byte for byte. Differences in nine files were isolated to documented changes in the packaged Markdown copies. The separate Linux evidence ZIP was unavailable. The shared Parts 02–05 runtime checkpoint is accepted for this baseline. Windows-specific exceptions remain documented. [Checkpoint details](runtime-validation.md)
