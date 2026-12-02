# FAT32 Image Recovery

FAT32 Image Recovery is a C++17 command-line application for read-only analysis of FAT32 volume images. It inspects volumes, lists active and deleted entries, exports eligible contiguous deleted data, and carves baseline JPEG and PNG structures, including from synthetic quick-format fixtures. It verifies SHA-256, emits JSON and text reports, and uses transactional output with atomic no-replace publication. The development version is 0.1.0-dev.

**Platform policy — WINDOWS-FIRST, CROSS-PLATFORM-READY.** Windows x64 is the primary supported platform. Linux x86-64 support is experimental. Independent Linux evidence applies to the earlier Parts 02–05 baseline. Current Linux validation remains outstanding.

## Build and test

Build from the development directory. Windows uses the x64 Visual Studio 2026 developer prompt and CMake 4.2 or newer for its generator.

```sh
cmake --preset windows-vs2026
cmake --build --preset windows-debug
cmake --build --preset windows-release
ctest --preset windows-debug
ctest --preset windows-release
```

Linux uses CMake 3.21 or newer, Make, and a C++17-capable GCC or Clang. Select the compiler from a clean Linux build directory using the normal CMake compiler selection. Use `linux-release` in all three commands for a Release build.

```sh
cmake --preset linux-debug
cmake --build --preset linux-debug
ctest --preset linux-debug
```

Part 09 historical evidence covers 47 CTest scenarios. Windows Debug, Release and AddressSanitizer each recorded 44 PASS and three native link scenarios NOT RUN. Mutation fuzzing and static analysis are documented alongside those results. [Part 09 evidence](docs/part-09-report.md) · [Linux validation](docs/runtime-validation.md)

## CLI interface

Where execution is permitted, use one of the following invocations. The Windows executable is under `build/windows-vs2026/<configuration>/`, and the Linux executable is directly under the selected preset's binary directory.

| Option | Expected behavior |
|---|---|
| `--help` | Print usage to stdout and exit 0. |
| `--version` | Print the development version to stdout and exit 0. |
| `info <image>` | Report FAT32 volume geometry. An image open or validation error exits 1. |
| `list <image>` | Recursively list active FAT32 files and directories. |
| `deleted <image>` | Recursively list deleted regular file candidates and their metadata. |

Invalid usage reports a diagnostic on stderr and exits 2. The directory commands exit 0 for a complete scan, 1 for image open, validation, chain or read errors, and 3 for a resource-limited scan. [Directory behavior and limits](docs/directory-analysis.md) · [Roadmap](ROADMAP.md)

The application uses independently implemented source. Historical project material is kept in a separate local archive. [Source provenance](docs/source-provenance.md)

Use synthetic regular FAT32 images starting at byte zero. Physical disks, live partitions, user data, NTFS, exFAT, FAT12, FAT16, partition-table discovery, GUI, progressive JPEG and fragmented-file reconstruction are outside scope. Synthetic recovery counts describe the fixtures only. [Requirements](docs/requirements.md) · [Architecture](docs/architecture-plan.md) · [Test plan](docs/test-plan.md)

## Part 03 reader library

The reusable `fat32_recovery_io` target provides read-only regular-file access, checked 64-bit reads and byte-decoding utilities. [Reader API and security boundaries](docs/image-reader.md) · [Historical Part 03 evidence](docs/part-03-report.md)

## Part 04 FAT32 inspection

Part 04 added `fat32-recovery info sample.img` for a read-only byte-zero FAT32 volume image. It reports BPB and volume geometry, FAT selection, root cluster, FSInfo, backup boot status and validation warnings. [Core API](docs/fat32-core.md) · [Part 04 evidence and follow-up](docs/part-04-report.md)

## Part 05.1 Windows runtime verification

The Windows runtime tests exercised the CLI, reader, FAT32 parser and directory engine in Debug and Release. The native reader now opens supported resident regular files in the OneDrive workspace, including Unicode paths. Live Windows link rejection and the mandatory Linux checkpoint remain open. [Part 05.1 evidence](docs/part-05.1-report.md) · [Linux checkpoint](docs/runtime-validation.md)

## Part 06 contiguous recovery

Use `fat32-recovery recover sample.img --id <candidate-id> --output recovered/` with the ID emitted by `deleted` and an existing trusted directory. The engine verifies the current directory slot, scans active ownership and checks every required FAT cluster before exporting the recorded byte count. It publishes through an exclusive no-clobber transaction. [Recovery engine](docs/recovery-engine.md) · [Output security](docs/output-security.md) · [Part 06 evidence](docs/part-06-report.md)

## Part 07 JPEG and PNG carving

Use `fat32-recovery carve sample.img --type all --output recovered/` to carve supported contiguous JPEG and PNG byte ranges from a validated FAT32 image. `--type jpeg` and `--type png` select one format. Use an existing output directory. The command reports byte offsets, structural status and actual published output. [Carving contract](docs/carving-engine.md) · [Part 07 evidence](docs/part-07-report.md)

## Part 08 SHA-256 and structured reports

`fat32-recovery verify recovered.bin --expected-sha256 <digest>` compares a regular file with a caller-supplied reference. `fat32-recovery report sample.img --format json` is read-only metadata analysis. `--hash-image` and `--hash-volume` request explicit hashing. `--output reports/` saves a report through the verified no-overwrite transaction. [Reporting usage](docs/reporting.md) · [Part 08 evidence](docs/part-08-report.md)


## Part 09 quality assurance

Use the [Part 09 report](docs/part-09-report.md) to interpret test counts, sanitizer and static analyzer results, fuzzing, and measured performance. The [portable Linux procedure](docs/runtime-validation.md#part-09-current-platform-gate) applies to the exact current source manifest. See the [release gate](docs/release-readiness.md) for open native checks and licensing decisions.
