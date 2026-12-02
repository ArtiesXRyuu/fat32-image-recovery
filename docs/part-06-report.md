# Part 06 deleted file recovery implementation and validation

**Date** 2026-11-30\
**Status** WINDOWS RUNTIME VERIFIED — LINUX VERIFICATION PENDING\
**Next part** Part 07 requires separate authorization. Carry Linux recovery validation and the Windows live-link exceptions into the testing plan.

## Previous verification and source baseline

Part 01 remains ACCEPTED WITH EXCEPTIONS. Parts 02, 04 and 05 are WINDOWS AND LINUX RUNTIME VERIFIED. Part 03 is WINDOWS AND LINUX RUNTIME VERIFIED — DOCUMENTED EXCEPTIONS for Windows live links, junctions and cloud-only placeholders.

The source package `FAT32-Image-Recovery-Part05.1-Linux-Validation.zip` matched SHA-256 `42912d6aa88f540724dc08425b6845937668120cbfc8058f328f3074aa5c20f4`. Its 57 manifest entries verified and its 40 non-document entries matched the pre-change workspace byte for byte. The nine differences are the previously sanitized Markdown copies. The separate `FAT32-Part05.2-Linux-Validation-Evidence.zip` was absent. The user independently reported Linux x86-64, GCC 14.2.0, CMake and CTest 3.31.6, Python 3.13.5, Debug 20/20 in 12.34 s, Release 20/20 in 14.61 s, and 57/57 matching manifest entries before and after. The single script invocation reached its time limit, then the Release commands completed separately. This closes the pre-Part-06 checkpoint for the matched baseline. No Part 06 results were inferred from this run. [Checkpoint record](runtime-validation.md)

## Delivery and code review

- Added `include/fat32_recovery/recovery/recovery.hpp` and `src/recovery/` for candidate validation, safe extent planning, allocation and active ownership checks, exact streaming, typed results and native output transactions.
- Added `src/io/windows_handles.hpp` to reuse the existing handle-relative Windows checks. Extended the reader and Volume APIs with native identity, size and timestamp snapshots and preserved their read-only behavior.
- Extended `src/cli/cli.cpp`, both CMake lists and the help fixture. Added two recovery test files under `tests/recovery/`.
- Updated README, ROADMAP, requirements, architecture, implementation roadmap, test plan, environment, references, provenance and runtime-validation documents, and appended the independent Linux record to the Part 05.1 report. Added the [recovery contract](recovery-engine.md) and [output security record](output-security.md).

The engine rescans and rereads the candidate slot, requires a complete namespace, checks every inferred cluster against the selected FAT and records inactive-copy differences. A separate complete chain walk checks the root, subdirectories and active file allocations, including directory clusters beyond a logical end marker. Cross-links, corrupted active allocations, other plausible overlapping deleted extents and resource exhaustion fail closed. The current cap is 65,536 clusters for the candidate and 65,536 across active allocation inspection. Streaming uses 128 KiB reads and exact byte counts. The engine repeats candidate and conflict checks and verifies native input identity before the final publication step. [Algorithm and separate platform guarantees](recovery-engine.md) · [Native output transaction](output-security.md)

| Review finding | Location | Correction and evidence |
| --- | --- | --- |
| High. Windows pathname publication returned native 206 on the long test path. The native rename prototype with an explicit target directory returned 6 on this host. | `src/recovery/output_windows.cpp:126–147` | Use the native handle-based same-directory rename with a bare basename, null root and no replacement. Long Unicode output, no-clobber and concurrent publisher tests passed. |
| Medium. The first Windows CLI implementation narrowed native UTF-16 command arguments with implicit conversion and emitted C4244. | `src/cli/cli.cpp:37–47` | Validate ASCII ID units before explicit conversion. Leave the image and output paths native. Invalid token and Unicode directory tests passed. |
| High. The directory scanner historically stops at the logical end marker. Recovery needs all allocated directory clusters for overlap checks. | `src/recovery/plan.cpp:22–62` | Walk complete chains separately for recovery. The root-after-marker fixture rejects an overlapping candidate. Existing listing behavior is preserved. |
| Medium. An image can change length between opening it and obtaining its first identity snapshot. | `src/recovery/recovery.cpp:101–107` | Require captured and current lengths to agree, repeat metadata checks, and reopen the same path before publication. A native same-size mutation was detected by the snapshot regression and prevented the fault-test publication. |

The review covered checked addressing, bounds, handle lifetime, partial I/O, publication races, existing path aliases, safe cleanup and native path validation. The staged object is kept open through publication. A cleanup or durability error after a successful publication is reported separately from the published state. Concurrent same-size changes that evade native metadata, provider guarantees and checks at the final publication boundary remain limitations. Use an unchanged input and an output directory controlled by the caller.

## Build and actual execution

The x64 Visual Studio Community 2026 18.12.1 environment was initialized with `VsDevCmd.bat -arch=amd64 -host_arch=amd64` (exit 0). The Windows SDK was 10.0.26100.0 and MSVC v145 was used. CMake/CTest 4.3.1-msvc1 and Python 3.14.4 were used.

- `cmake --preset windows-vs2026`, `cmake --build --preset windows-debug` and `cmake --build --preset windows-release` each exited 0. No final compiler warnings were recorded.
- `ctest --preset windows-debug --output-on-failure -V` and the equivalent `windows-release` invocation each exited 0.
- AddressSanitizer was built in a separate tree via the Windows preset with `-B`, `/fsanitize=address /EHsc`, symbols and disabled incremental linking. `cmake --build <asan-tree> --config RelWithDebInfo` and the filtered `ctest --test-dir <asan-tree> -C RelWithDebInfo --output-on-failure -V` exited 0. The filter ran the recovery success, rejection, security and fault cases, FAT32 and directory runtime tests, arithmetic, endian and the regular reader case. No sanitizer findings were recorded.

| Suite | Registered or selected | PASS | FAIL | NOT RUN | Seconds |
| --- | ---: | ---: | ---: | ---: | ---: |
| Windows Debug | 25 | 23 | 0 | 2 | 42.64 |
| Windows Release | 25 | 23 | 0 | 2 | 39.83 |
| Windows MSVC ASan filtered | 13 | 13 | 0 | 0 | 11.02 |

The Windows link fixtures were skipped before the live rejection assertions. The existing reader symlink case lacked privileges, and the recovery link fixture reported hard-link setup denial (13), symlink setup denial (1314), and junction setup exit 1. Cloud-only placeholder behavior was NOT RUN. Existing output collision, path syntax, an invalid directory, rooted native output, same-size input change and native staging cleanup passed. The concurrent two-process test returned one exit 0 and one collision exit 1 and verified the final bytes. No policy changes were made.

Rejection fixtures covered invalid or modified IDs, incomplete directory scans, invalid size/start pairs, volume bounds, a valid extent above the cap, newer allocation on a later cluster, bad and reserved clusters, invalid FAT references, mirror conflict, active file/root/subdirectory overlap, active chain corruption and cross-links, and overlapping deleted claims. Fault tests covered initial read and second-chunk failure, partial and stalled writes, write, flush, input change, publication and cleanup errors. A native staging transaction with an injected short read after the first chunk left no final or staged file.

## Payload and integrity

All immutable input hashes matched after actual operations. The two controlled historical mismatch fixtures exported the contiguous bytes actually present, with the uncertainty warning. Their exported digests intentionally differ from the known historical payload digests.

| Scenario | Bytes | SHA-256 of export |
| --- | ---: | --- |
| Single cluster | 21 | `0d8f3bfba47552c897ea41c1300355a02debaa0c9c2e3e04041654c8e33a3b5c` |
| Exact multiple of cluster length | 1024 | `3c874b71be69c5d778adf8698bad9dc0a712763f0002ab5676eb9ddd327dfcb4` |
| Partial final cluster | 777 | `f2a3c6e38da36eacd6b9d4def894d09b2bfaceb4c35a684fd074119579ec3261` |
| Zero length | 0 | `e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855` |
| Multiple 128 KiB reads | 131165 | `f469161d6d6d15a920836078e35819ac2db1c54d967b6af87f31fed3469c091b` |
| Selected FAT with inactive disagreement | 4 | `c97c29c7a71b392b437ee03fd17f09bb10b75e879466fc0eb757b2c4a78ac938` |
| Fragmented historical file, contiguous bytes observed | 700 | `484d858c4fb1b7bff877b628cdb0cbb7a4cb3e62914dbe9b8cc22e1f30063b27` |
| Overwritten historical file, current bytes observed | 90 | `caef639de1c1428a0ffeac546aa73070c87325a48148f7586234a702ceca040e` |

Fragmented historical SHA-256 was `0064cd16355fcd62dcaa80f1d0ccf2b6e300a7dc2df0053fcb3d90bd16a183c9`. Overwritten historical SHA-256 was `ef97392664a88cab794be20d09301cc731fc232cb2185ca99d3c1f25defefdee`. The primary recovery image hash before and after analysis was `7d8b885ad35285991cf031bef75eb130e25a6c72f5810122800b32df9fc8507b` in both configurations. A direct Debug CLI execution resolved a live token from `deleted` and printed `Recovery status: exported`, `Method: contiguous inference` and `Exported bytes: 7`. It exited 0 with empty stderr, returned `PAYLOAD` exactly and matched exported SHA-256 `ea36e4da4017000028db7794d946b152540d7c68bbdb6c60e999f1dce19a409b`.

The Stage 02.1 inventory matched 308 original relative paths, sizes and SHA-256 values totaling 72,562,597 bytes, before and after implementation. The 4,450-byte preserved `src/proje_2.cpp` matched `4FAFDA2408C07C76C7F457509EA6AC98FB02A9F01C98DFF52F3068FFD1543739` and is excluded from generated projects. No third-party sources were imported. Backup remains USER CONFIRMED — NOT INDEPENDENTLY VERIFIED. No Git or GitHub operations took place.

## Linux and handoff

`wsl --list --quiet` returned 1 and reported WSL unavailable. No authorized Linux toolchain was available locally. Part 06 Linux build, CTest, native output behavior, ASan and UBSan remain NOT RUN. Use `FAT32-Image-Recovery-Part06-Validation.zip`, verify the payload with `sha256sum -c MANIFEST.sha256`, and run `bash scripts/verify-runtime.sh` on an authorized Linux filesystem that supports the documented operations. The package excludes historical sources, raw evidence, build artifacts and generated images. Its external digest is reported in the delivery response. Windows build and CTest evidence files are locally retained under the project build directory. [Linux procedure](runtime-validation.md)

## Acceptance

| Check | Status | Evidence |
| --- | --- | --- |
| REC-01 Previous evidence | PASS | ZIP and 40 technical baseline files matched. Independent Linux evidence was labeled external. |
| REC-02 Candidate validation | PASS | Live ID resolution, slot reread, validation and negative cases. |
| REC-03 Extent planning | PASS | Exact and partial extents, boundary and resource-limit tests. |
| REC-04 Allocation | PASS | Later cluster, mirror disagreement, active FAT, bad and reserved cases. |
| REC-05 Active conflicts | PASS | File, root, subdirectory, beyond-marker, corrupted and cross-linked cases. |
| REC-06 Final cluster | PASS | Exact size and exclusion of known slack verified. |
| REC-07 Directory validation | PASS on Windows | Invalid directory, path syntax and Unicode tested. Windows live reparse setup and Linux runtime NOT RUN. |
| REC-08 Existing files and source | PASS on Windows | Existing content and source digests preserved. Live aliases NOT RUN on Windows. |
| REC-09 Atomic publication | PASS on Windows | Native no-clobber rename and real concurrent collision. Linux runtime NOT RUN. |
| REC-10 No partial final output | PASS | Native staging cleanup and fault cases. |
| REC-11 Known payloads | PASS | Size, bytes and independently computed SHA-256 matched. |
| REC-12 Synthetic input integrity | PASS | Input SHA-256 around actual execution matched. |
| REC-13 Windows builds | PASS | Debug and Release exit 0. |
| REC-14 Runtime regression | PASS with documented NOT RUN cases | Windows 23/25 in each configuration, no failures. |
| REC-15 AddressSanitizer | PASS | 13 selected Windows tests with no sanitizer findings. |
| REC-16 Linux status | PASS for reporting | Part 06 Linux runtime NOT RUN. |
| REC-17 Original sources | PASS | 308/308 and preserved copy matched and remained excluded. |
| REC-18 Documentation | PASS | Recovery, native output, evidence, requirements and runtime procedure recorded. |
| REC-19 Portable source package | PASS | Reopened ZIP and verified its exact member manifest and project dependencies. |
| REC-20 Part 07 assessment | PASS for evaluation | Separate authorization required. Linux runtime and Windows link exceptions remain open. |

Part 07 development did not begin.
