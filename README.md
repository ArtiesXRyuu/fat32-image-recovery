# FAT32 Image Recovery

A Windows-first C++17 command-line application for read-only FAT32 volume-image analysis, conservative deleted-file recovery, baseline JPEG/PNG file carving, SHA-256 integrity verification and structured JSON/text reporting.

**Current source candidate:** 1.0.0-rc.1 (Windows x64). The [recorded Windows CI run](https://github.com/ArtiesXRyuu/fat32-image-recovery/actions/runs/47731908100) passed Debug and Release validation and candidate archive checks at commit `386de53cfbeae45e39c20c99646af4616db5f046`. The source repository is public; no stable v1.0.0 release or distribution approval for excluded material is implied. Linux x86-64 remains experimental.

## Features

- Checked 64-bit read-only image I/O and FAT32 boot-sector, geometry, allocation and chain analysis.
- Recursive directory listing, SFN/LFN decoding and deleted regular-file candidate identification.
- Conservative contiguous recovery with active/deleted extent conflict checks.
- Bounded baseline JPEG and PNG carving, PNG CRC-32 and synthetic quick-format recovery.
- Streaming SHA-256 for files, ranges and volumes; comparison with a caller-supplied digest.
- Versioned JSON/text reports; staging readback and atomic no-replace output publication.

## Build and run on Windows

Use the x64 Visual Studio 2026 C++ toolchain, CMake 4.2+ for its generator, and Python 3.8+ for fixture tests. From the repository root:

```powershell
cmake --preset windows-vs2026
cmake --build --preset windows-release
ctest --preset windows-release --output-on-failure
& .\build\windows-vs2026\Release\fat32-recovery.exe --version
```

See the [user guide](docs/user-guide.md) for Debug builds, reproducible synthetic demonstrations, commands and exit codes. Linux build instructions are in [runtime validation](docs/runtime-validation.md); they do not establish current Linux support.

## CLI

The following examples assume an authorized, resident, regular FAT32 volume image starting at byte zero and existing trusted output directories. The executable is shown as `fat32-recovery` for brevity.

| Command | Purpose |
|---|---|
| `info sample.img` | Inspect volume geometry and warnings |
| `list sample.img` | List active entries |
| `deleted sample.img` | List deleted candidates |
| `recover sample.img --id CANDIDATE_ID --output recovered/` | Export an eligible inferred contiguous extent |
| `carve sample.img --type all --output recovered/` | Export structurally validated JPEG/PNG extents |
| `verify recovered.bin --expected-sha256 DIGEST` | Compare with a supplied reference digest |
| `verify recovered.bin --offset 64 --length 256` | Hash a selected file range |
| `report sample.img --format json --hash-volume` | Analyze metadata and hash the validated volume |
| `report sample.img --format json --output reports/` | Save a report without replacing an existing file |

Use `--type jpeg` or `--type png` for a single carving format. Use `--hash-image` for the entire image including trailing bytes. Recovery and carving support `--format json|text`. Exit codes: 0 completed, 1 operation error, 2 invalid usage, 3 incomplete/resource-limited result, 4 digest mismatch. See [reporting](docs/reporting.md) for details.

## Architecture

```mermaid
flowchart TD
    CLI[CLI dispatcher] --> IO[Read-only ImageReader]
    IO --> FAT[FAT32 volume and FAT parser]
    FAT --> DIR[Directory and candidate analysis]
    DIR --> REC[Contiguous recovery]
    FAT --> CAR[JPEG and PNG carving]
    IO --> HASH[SHA-256 integrity]
    REC --> TX[Secure output transaction]
    CAR --> TX
    HASH --> REP[JSON and text reporting]
    DIR --> REP
    REC --> REP
    CAR --> REP
    REP --> TX
    TX --> NATIVE[Windows or experimental Linux adapter]
```

[Architecture](docs/architecture.md) · [Recovery](docs/recovery-engine.md) · [Carving](docs/carving-engine.md) · [Integrity](docs/integrity-engine.md) · [Report schema](docs/report-schema.md)

## Quality and performance

Historical Windows Part 09 evidence, associated with the source baseline published as commit `b1ad478aa59eb8da9079b4d815d7fddd6d3cde00`:

| Measure | Recorded result |
|---|---|
| Debug, Release and ASan | Each: 44 PASS, 0 FAIL, 3 NOT RUN (47 registered) |
| Line / function coverage | 90.7% / 99.4%; branch coverage not measured |
| Fixed-seed mutation | 100,000 small cases and 64 full-image cases per configuration |
| Eligible contiguous deleted files | 6/6 exact bytes and SHA-256 |
| Synthetic quick-format JPEG/PNG | 8/8 exact bytes and SHA-256 |
| 256 MiB data-region signature scan | Median 478.94 ms; 534.51 MiB/s |
| Full-image SHA-256 | Median 1133.47 ms; 229.40 MiB/s |
| 1 MiB CLI recovery | Median 45.59 ms |

These are controlled synthetic/sparse-file measurements, not general recovery rates or physical disk performance. They are not new measurements of the release candidate. See [Part 09 report](docs/part-09-report.md), [coverage](docs/code-coverage.md), [fuzzing](docs/fuzzing.md), [benchmarks](docs/benchmark-results.md) and [accuracy](docs/recovery-accuracy.md).

## Security and limitations

Read-only regular images, no device access, and output to a trusted existing directory. Source and destination must remain stable. Existing output names are not replaced. Staging SHA-256 equality verifies the accepted export stream, not the original historical file. JPEG/PNG structural validation is not full pixel decoding. No guarantees for fragmented, overwritten or discarded data. No partition discovery, disk repair/formatting, in-place recovery, NTFS/exFAT, FAT12/16, progressive JPEG, raw-image carving or GUI. Native Windows link/placeholder exceptions and Linux validation remain open.

[Security policy](SECURITY.md) · [Threat model](docs/threat-model.md) · [Output security](docs/output-security.md) · [Release gate](docs/release-readiness.md)

## Provenance and license

Independently reimplemented C++17 application following an incomplete university prototype. TestDisk and PhotoRec are research references, not bundled code. Original project sources are preserved separately. The license scope below distinguishes original material from third-party rights.

[Source provenance](docs/source-provenance.md) · [References](docs/references.md) · [Roadmap](ROADMAP.md) · [Changelog](CHANGELOG.md) · [Part 10 report](docs/part-10-report.md)

## License

[MIT License](LICENSE). Independently authored FAT32 application, tests and original documentation only. Historical university materials and TestDisk/PhotoRec are excluded. See [license scope](LICENSE-SCOPE.md). All third-party terms remain applicable.
