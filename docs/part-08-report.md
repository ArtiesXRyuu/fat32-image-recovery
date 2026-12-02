# Part 08 integrity verification and reporting

**Date** 2026-11-30\
**Status** WINDOWS RUNTIME VERIFIED — LINUX VERIFICATION PENDING\
**Next part** Part 09 requires separate authorization. Outstanding Linux and Windows link/provider cases carry forward.

## Baseline and delivery

Part 01 remains ACCEPTED WITH EXCEPTIONS. Independent Linux results previously covered Parts 02–05. Parts 06–07 still lack Linux runtime evidence. The Part 07 source archive matched SHA-256 `e73562900b75160b05294f1c438f5a401d67a186fa2775c2c85d3d4c25bfc1ef`. All 84 manifest entries verified and all 59 non-document files matched the unchanged Part 08 technical baseline. The archive check was a file comparison.

- Added the independent `fat32_recovery_integrity` target in `include/fat32_recovery/integrity/` and `src/integrity/`.
- Added the typed `fat32_recovery_reporting` target in `include/fat32_recovery/reporting/` and `src/reporting/`. JSON and text use the same model. The CLI adds `src/cli/report_commands.*`, retains default command behavior and supports explicit structured output.
- Extended the recovery and carving result models and the shared transaction. The writer hashes each accepted write exactly once and rereads the pinned staging handle after flush. The resulting digest pair is recorded separately from original verification and publication. The existing private staging, no-replacement, path verification and cleanup operations remain in use.
- Added `tests/integrity/`, extended the existing fault injection and adjusted the help expectation. Updated both CMake lists and the project documentation. The complete interface is in the [integrity contract](integrity-engine.md), [report usage](reporting.md) and [report schema](report-schema.md).

## Implementation and security review

The SHA-256 context implements the independent FIPS 180-4 64-round compression, big-endian encoding and one- or two-block padding. Updates check the total byte limit before mutation. Finalization is repeatable and seals the context. Hashing uses 128 KiB buffers, checked byte extents and an explicit 8 GiB operation limit. A complete-file digest includes trailing bytes. A FAT32-volume digest ends at the validated boundary. No official cryptographic certification is claimed.

The output comparison uses an accepted-stream digest and an independent reread of the already-open staging handle, with an expected reference equal to the stream digest. Final path rereading and trusted original verification are false. Both native backends still publish without replacement. A mismatch or readback error blocks publication and cleans up the staging object through the existing native policy. The runtime can satisfy readback from caches, and native fingerprints can miss same-size changes. [Secure output contract](output-security.md)

The reporting layer uses a bounded type tree, UTF-8 validation and replacement for malformed byte sequences, escaping for quotes, backslashes and display controls, and decimal strings for byte positions and sizes. Reports cap active and deleted metadata records at 256 per category. Duplicate schema keys and over-limit serialization are rejected. A scan that exceeds its record limit remains distinguishable from an incomplete traversal. Neither is saved as a complete report.

| Review finding | Risk and correction | Regression |
| --- | --- | --- |
| `src/recovery/recovery.cpp` shared transfer and native staging backends | An accepted stream alone supplies no independent staging evidence. Add protected-handle reread and compare before publication. Feed the hash from write return counts to avoid counting a partial write or retry twice. | Partial-write oracle, corrupted stage, reread failure, empty/partial/multi-cluster output and native publication. |
| `src/reporting/inspect.cpp` metadata scan | Corrupt chains were initially mapped to a read failure in the new adapter. Preserve directory chain information and classify corrupt directory metadata separately. | Cycle report with incomplete traversal, invalid-image category and empty destination. |
| `src/carving/png.cpp` and `src/reporting/model.cpp` candidate result | A generic malformed structural state cannot identify a CRC mismatch confidently. Carry the separate typed CRC mismatch observation into the report. | Corrupted PNG reports MALFORMED, CRC MISMATCH and no publication. |
| `src/reporting/serialize.cpp` serializer | Invalid UTF-8, duplicate keys and raw controls could make output unsafe or ambiguous. Validate encodings, restrict identifier keys and escape control characters. | Independent Python parser, invalid sequences, Unicode, control characters, signedness and locale tests. |
| `src/reporting/inspect.cpp` secure report export | A partial report or alias of the source must never replace an existing item. Require a completed report and reuse the existing no-replace stage transaction. | Record cap and invalid image leave an empty directory. The source alias and existing report retain their original digests. |

The review also covered arithmetic, endianness, shutdown and cleanup behavior, resource bounds, snapshot revalidation and non-clobber publication. Linux retains unprivileged linkable `O_TMPFILE` plus verified procfs and `linkat`. Opening the owned unnamed inode with `O_RDWR` enables protected readback. The no-replace flow and fail-closed error handling remain intact. Linux runtime proof is pending.

## Actual build and test results

Visual Studio Community 2026 x64 initialized using the existing developer prompt with exit 0. CMake and CTest 4.3.1-msvc1, the Windows SDK 10.0.26100.0 and MSVC v145 were used. `cmake --preset windows-vs2026`, `cmake --build --preset windows-debug` and `cmake --build --preset windows-release` exited 0 without compiler warnings. Both `ctest --preset windows-<configuration> --output-on-failure -V` invocations exited 0.

| Suite | Registered or selected | PASS | FAIL | NOT RUN | Wall time |
| --- | ---: | ---: | ---: | ---: | ---: |
| Windows Debug | 34 | 31 | 0 | 3 | 59.40 s |
| Windows Release | 34 | 31 | 0 | 3 | 49.04 s |
| Windows isolated MSVC ASan | 21 | 21 | 0 | 0 | 26.61 s |

The isolated Windows sanitizer configure selected `/fsanitize=address /EHsc`, symbols, no incremental linking and `RelWithDebInfo`. Configure, build and filtered CTest exited 0. No sanitizer findings were recorded. The filter covered the four executable integrity cases and selected reader, parser, recovery and carving cases. Debug and Release metadata tests were rerun after strengthening the corruption assertion and exited 0 in 4.33 s and 1.33 s.

The Windows reader-link, recovery-native-link and report-link cases could not exercise live rejection. Native hard-link fixture setup was denied, symbolic links returned 1314 and junction setup returned exit 1. Cloud-only placeholder behavior remains NOT RUN. Device protection settings were left in place.

## Independent function and byte evidence

- NIST known-answer checks passed for empty input, `abc` and one million ASCII `a` bytes. Padding was tested at 0, 1, 55, 56, 63, 64 and 65 bytes, as well as across multiple blocks. The unit tests validated replayable finalization, rejected post-finalization updates, split equivalence and the length guard. Python hashlib independently checked arbitrary binary ranges and text/JSON state consistency.
- An actual `verify known.bin --expected-sha256 <uppercase-abc-digest> --format json` returned MATCH and exit 0 for `61 62 63`. Comparing the same file with 64 zeros returned MISMATCH and exit 4. The calculated SHA-256 was `ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad` in both cases.
- An actual `report sample.img --hash-volume --output reports --format json` returned exit 0 and FAT32_VOLUME COMPUTED with SHA-256 `d6b8c7a15dc0597d25557e4ce16ee01547178f7edd01b9e245f587112318f49f`. The resulting 1,367-byte file parsed independently and matched stdout as a JSON object. Full-image and volume scopes produced different expected hashes when 14 bytes followed the volume.
- The native sparse fixture preparation passed. A complete **2,147,483,666-byte** sparse file matched independent Python hashlib at `5c9c68ebd5c6c634f6866d66fb6de60367f772b6ffce9355778e9ac621df01de`. A separate two-byte range beginning above 2 GiB also matched. The input digest remained unchanged. The test used native sparse allocation before extending the file.
- Six structured recovery outputs matched independent stream bytes and staged bytes. Tests included the empty output, exact and partial final clusters, a known fragmented history and overwritten content. The latter two were compared against the bytes actually output, and original-content verification stayed false.
- Eight carving outputs matched their earlier offsets, byte sizes and SHA-256 values. Each output had a COMPUTED stream digest and MATCH staging comparison. PNG CRC evidence and JPEG structural status remained separate. Repeating the batch after vacating one output published just that file and preserved seven existing outputs. Inputs and unrelated files were unchanged.
- Independent JSON parsing rejected duplicate keys and nonstandard constants. The formatter preserves exact 64-bit values, replaces malformed UTF-8, escapes line and terminal controls, and bounds document bytes. Metadata-only mode reports NOT_COMPUTED. Collisions, corrupt scans, record caps and the source-alias scenario preserved existing files. The shared fault suite verified absence of final outputs after short reads, stage corruption, write, reread, flush and publication errors, with separate cleanup evidence.

## Preservation, Linux and portable package

All 308 original files matched the expected sizes, paths and SHA-256 before and after Part 08. The 4,450-byte preserved `src/proje_2.cpp` retained `4FAFDA2408C07C76C7F457509EA6AC98FB02A9F01C98DFF52F3068FFD1543739` and was absent from generated projects. Synthetic immutable inputs and existing target files matched independent hashes around the tested operations. The backup remains USER CONFIRMED — NOT INDEPENDENTLY VERIFIED. GitHub and physical devices were not used.

WSL returned exit 1. Parts 06–08 Linux builds, CTest and sanitizers remain NOT RUN. The Part 08 ZIP includes current independent sources, tests, fixtures, Linux instructions and SHA-256 manifest. Its extracted Windows configuration and deterministic fixture generation were verified to establish package completeness. Archive byte size and digest are reported in the delivery. Run the [Linux procedure](runtime-validation.md) on an authorized host.

## Acceptance

| Criterion | Outcome | Evidence |
| --- | --- | --- |
| INT-01 | PASS | Three known-answer vectors. |
| INT-02 | PASS | Incremental, one-shot and split equivalence. |
| INT-03 | PASS | Padding boundaries and length overflow guard. |
| INT-04 | PASS | Regular, sparse, extent and volume hashes. |
| INT-05 | PASS | Exact hexadecimal shape and case handling. |
| INT-06 | PASS | MATCH exit 0 and MISMATCH exit 4. |
| INT-07 | PASS | Recovery stream and native staging comparisons. |
| INT-08 | PASS | Eight carving outputs and batch outcome records. |
| INT-09 | PASS | Separate structural, CRC and cryptographic states. |
| INT-10 | PASS | Independent strict JSON parser. |
| INT-11 | PASS | Shared text/JSON model and matching reported digest. |
| INT-12 | PASS on Windows | Existing targets and source alias preserved. Linux runtime remains NOT RUN. |
| INT-13 | PASS | Invalid, partial, conflicting and fault paths leave no incomplete final report. |
| INT-14 | PASS | Both Windows builds exit 0. |
| INT-15 | PASS with documented NOT RUN cases | 31 of 34 executed and passed in both Windows configurations. |
| INT-16 | PASS | 21 selected MSVC ASan tests and no findings. |
| INT-17 | PASS for reporting | Linux NOT RUN. |
| INT-18 | PASS | Original inventory, preserved working copy and synthetic input hashes verified. |
| INT-19 | PASS | Documentation, manifest and portable package verified. |
| INT-20 | PASS for assessment | Separate Part 09 authorization required. Remaining platform and security verification is explicitly recorded. |

Part 09 was not started.
