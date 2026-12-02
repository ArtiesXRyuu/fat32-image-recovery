# Part 07 file carving and post-format recovery

**Date** 2026-11-30\
**Status** WINDOWS RUNTIME VERIFIED — LINUX VERIFICATION PENDING\
**Next part** Part 08 requires separate authorization. Linux Parts 06–07 and Windows live-link and cloud-only checks remain open.

## Baseline and delivery

Part 01 remains ACCEPTED WITH EXCEPTIONS. Prior independently verified Linux evidence covers Parts 02–05. Part 06 remains WINDOWS RUNTIME VERIFIED — LINUX VERIFICATION PENDING. The Part 06 archive matched SHA-256 `24b455795b83885f7336b8ac6343ef4163eae61b621b2491d5fb753850a58c82`. Its 69 payload hashes verified and all 49 non-document entries matched the unmodified Part 07 baseline. This verification is a file comparison. No new Linux runtime evidence came from the archive.

Added `include/fat32_recovery/carving/`, `src/carving/` and `tests/carving/`. Updated both CMake lists, the CLI and its help expectation. Extracted the shared output-path resolver and image snapshot comparison from `src/recovery/recovery.cpp`, and exposed ordinary-directory preflight through both existing native output backends. Continued using the original staging, stream loop, flush, cleanup and no-replace publication implementations. README, ROADMAP, requirements, architecture, implementation roadmap, test plan, environment, references, provenance, runtime procedure, output and recovery documents contain Part 07 follow-ups. [Carving contract](carving-engine.md) · [Output security](output-security.md)

## Implementation and review

| Area | Design and evidence |
| --- | --- |
| Scanner | 64 KiB blocks, 64-bit rolling window, arbitrary offsets, one visit per signature and explicit bounded partial results. JPEG and PNG signatures crossed block boundaries. |
| JPEG | Independent ITU-T T.81 baseline SOF0 parser checks SOI, APP/COM lengths, DQT, DHT, SOF0, SOS, DRI, stuffing, restarts, supported multiple scans and EOI. Progressive and other coding modes report UNSUPPORTED. |
| PNG | Checks signature, big-endian chunk lengths, IHDR options, PLTE rules, consecutive IDAT, IEND and CRC-32 on accepted chunks. Unknown critical chunks are unsupported. The incremental known-answer vector is CBF43926 for ASCII 123456789. |
| Candidate | Stable type/offset key, exclusive end and length for validated ranges, reason, warning and current FAT context. Earlier valid selected extents suppress overlaps and visible nested candidates are marked OVERLAPPING. Current FAT state gives no ownership claim. |
| Output | Uses the Part 06 exact-byte transaction. Requires a verified existing directory even for empty batches, checks source snapshots and revalidates the full structural extent before publication. Existing destinations remain in place. Batch failures preserve earlier publications. |
| Bounded work | Defaults are 256 MiB scan range, 16 MiB per candidate, 1,024 signatures, 128 MiB validation I/O and 128 MiB attempted export. The 1,025-signature fixture and lowered-cap tests exercised incomplete scans and aggregate caps. A PNG chunk has a separate 8 MiB limit. |

The code review checked unsigned offset arithmetic and cursor bounds, marker and chunk length handling, fixed maximum allocation, CRC transitions, short reads, native path validation, source identity and transaction cleanup. The scanner and cursor separate declared volume bounds from the physical image length. The trailing-byte rejection fixture checks that unrelated trailing bytes cannot complete an otherwise truncated candidate. PNG framing consumes length-delimited data and checks its CRC. JPEG recognizes byte stuffing and length-delimited marker-like payloads without treating them as terminators. The Part 06 output review found no reproduced inherited defect that required a platform rewrite. The Linux backend still uses linkable `O_TMPFILE` without `O_EXCL`, verified procfs descriptor resolution and no-replace `linkat`. Its support under an unprivileged Linux runtime remains untested. [JPEG details](jpeg-validation.md) · [PNG details](png-validation.md) · [References](references.md#part-07-format-and-publication-references)

Full entropy or pixel decoding, PNG IDAT decompression, progressive JPEG, raw-image fallback and fragmented reconstruction remain outside the implementation. Structural results describe an accepted byte range. Source metadata and structural rechecks cannot detect every same-size or concurrent alteration. The original input must remain unchanged and the output directory must be trusted.

## Build and runtime

The x64 Visual Studio Community 2026 environment initialized with `VsDevCmd.bat -arch=amd64 -host_arch=amd64`. MSVC v145, SDK 10.0.26100.0, CMake/CTest 4.3.1-msvc1 and Python 3.14.4 were used. `cmake --preset windows-vs2026` and `cmake --build --preset windows-debug` and `cmake --build --preset windows-release` exited 0. No final compiler warnings were recorded. Both Windows suites used `ctest --preset windows-<configuration> --output-on-failure -V` and returned 0.

| Suite | Registered or selected | PASS | FAIL | NOT RUN | Wall time |
| --- | ---: | ---: | ---: | ---: | ---: |
| Windows Debug | 29 | 27 | 0 | 2 | 42.65 s |
| Windows Release | 29 | 27 | 0 | 2 | 38.57 s |
| Windows MSVC ASan | 17 | 17 | 0 | 0 | 18.12 s |

The ASan build used the Windows generator in a separate tree, `RelWithDebInfo`, `/fsanitize=address /EHsc`, symbols and no incremental linking. Configure, build and filtered CTest exited 0. No sanitizer findings were recorded. It ran all four carving scenarios and selected recovery, FAT32, directory and reader scenarios. The two Windows skips are the reader live-link case and recovery native-link setup (hard link denied, symbolic links unavailable and junction setup denied). Cloud-only placeholder behavior remains NOT RUN. No Windows setting was changed.

`carving.rejection` checked truncated JPEG and PNG, unsupported SOF coding, false EOI/IEND, malformed lengths, stuffing/restart failures, invalid IHDR/PLTE/IEND, missing and nonconsecutive IDAT, oversized chunks, CRC mismatch, fully overwritten signatures and altered or discontiguous ranges. The actual CLI preserved an existing JPEG output while publishing the following PNG. Two concurrent publishers produced one success and one collision, with expected final bytes. `carving.unit` checked CRC, range, signature, per-candidate, total validation and export caps, current free versus allocated sectors, a native same-size metadata change and an injected short-read case. The shared recovery fault suite covered partial and stalled writes, source mutation, flush, publication and cleanup failures. The controlled scanner short-read fixture was deliberately truncated and checked against its independent expected remaining prefix. [Testing inventory](test-plan.md)

## Quick-format fixture and exact outputs

The generator placed known valid images in regular synthetic FAT32 data regions. It removed metadata by clearing allocation entries and the root directory while retaining the FAT reserved header and root EOC. The original two active entries appeared before reset. After reset the actual `list` and `deleted` commands each reported zero entries. The actual `carve` command exported the eight verified original spans. Source SHA-256 was unchanged before and after execution at `0e9351d8444aecc27a5b9da52ce8919d50e3432919cca66a84c5f316a7d80fb8`.

| Format | Start byte | Bytes | SHA-256 after export |
| --- | ---: | ---: | --- |
| JPEG | 590848 | 188 | `71ca50bf70142ce739cd1361780bbd4e33ba039b899d60aa393fd1c9fe4626c9` |
| PNG | 596480 | 70 | `4ff6ab670a58c14270e034e2090d9a432caa263a14e0a25785386b0c12f880b5` |
| JPEG, restart | 606207 | 197 | `cb544a89d28aa667a9ba260193e7f6967fc758140b7ea27736335bef7c2bf810` |
| PNG, signature boundary | 671741 | 5104 | `58e5f9dc9617cc7bd85ef46d716915b531fda9e81bfffc24f69aca660b1fbd44` |
| JPEG, stuffed byte | 737297 | 191 | `3937ea93c7a49706c8eb2eb65a1110aa81c9e47b05b6b1f55973678393a767f6` |
| JPEG, multiple scans | 802835 | 216 | `2ffdd7e261f8a02ebbb8770fe1d47e5e8658ff9675321b0bf451e4822ed2c228` |
| PNG, chunk boundary | 866352 | 5104 | `58e5f9dc9617cc7bd85ef46d716915b531fda9e81bfffc24f69aca660b1fbd44` |
| PNG, exact volume end | 34089402 | 70 | `4ff6ab670a58c14270e034e2090d9a432caa263a14e0a25785386b0c12f880b5` |

Every exported byte matched the independently generated payload. A separate Windows System.Drawing check decoded the four positive JPEG forms and the PNG fixture and matched expected dimensions and pixel values. The production carver performs framing and CRC checks without the decoder. The synthetic metadata reset models preserved data only. Real full formatting, TRIM/discard, secure erase and subsequent writes may destroy original content. [Post-format model](post-format-recovery.md)

## Preservation, Linux and package

All 308 original files matched by path, size and SHA-256 before and after Part 07. The preserved 4,450-byte `src/proje_2.cpp` retained SHA-256 `4FAFDA2408C07C76C7F457509EA6AC98FB02A9F01C98DFF52F3068FFD1543739` and remained excluded from builds. Immutable synthetic inputs were checked around actual application execution. The backup remains USER CONFIRMED — NOT INDEPENDENTLY VERIFIED. No GitHub operations or device access took place.

WSL availability check returned exit 1. No authorized local Linux environment was available. Part 06 and Part 07 Linux builds, runtime and optional sanitizers remain NOT RUN. Extract `FAT32-Image-Recovery-Part07-Validation.zip`, verify its manifest with `sha256sum -c MANIFEST.sha256` and run `bash scripts/verify-runtime.sh` on a supported Linux filesystem. Package configuration, registration and synthetic fixture generation were also checked on Windows. Reported archive size and external digest are delivery evidence. [Linux procedure](runtime-validation.md)

## Acceptance

| Criterion | Status | Evidence |
| --- | --- | --- |
| CAR-01 Scanner | PASS | Bounded scan and read-failure propagation. |
| CAR-02 Alignment | PASS | Both signature boundaries and an internal chunk boundary. |
| CAR-03 JPEG | PASS | SOF0, stuffing, restart, multiple scans and final EOI. |
| CAR-04 PNG | PASS | Required structure, palette, data and endpoint. |
| CAR-05 CRC-32 | PASS | Incremental known answer plus independent zlib fixture CRCs. |
| CAR-06 Rejection | PASS | Malformed, truncated, unsupported, oversized and corrupted cases. |
| CAR-07 Limits | PASS | Dense signatures, lowered range/read/export/size limits. |
| CAR-08 Offsets and lengths | PASS | Eight exact expected extents. |
| CAR-09 Shared output | PASS on Windows | Existing atomic transaction, Linux runtime NOT RUN. |
| CAR-10 No overwrite | PASS on Windows | Existing file and concurrent collision tests. |
| CAR-11 JPEG bytes and digest | PASS | Exact known fixture payloads. |
| CAR-12 PNG bytes and digest | PASS | Exact known fixture payloads. |
| CAR-13 Post-format | PASS | Metadata no longer lists entries and eight payloads match. |
| CAR-14 Limitations | PASS | Overwrite and fragmented controls and explicit scope documentation. |
| CAR-15 Builds | PASS | Windows Debug and Release exit 0. |
| CAR-16 Regression | PASS with documented skips | Windows 27 of 29 executed and passed in each configuration. |
| CAR-17 Sanitizer | PASS | 17 Windows cases, no findings. |
| CAR-18 Linux status | PASS for reporting | Linux execution NOT RUN. |
| CAR-19 Integrity | PASS | 308 originals, preserved copy and immutable synthetic inputs verified. |
| CAR-20 Docs and package | PASS | Technical record and verified portable manifest. |
| CAR-21 Readiness assessment | PASS | Part 08 remains unstarted and requires separate authorization. Linux and Windows live-link limitations carry forward. |
