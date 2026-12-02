# Part 09 comprehensive QA report

Date: 2026-11-30. Status **WINDOWS QA COMPLETE — LINUX VALIDATION PENDING**. The Windows evidence is sufficient to hand off QA for future Part 10 review. The cross-platform release gate remains **BLOCKED**. Part 10 requires separate authorization.

Part 01 remains ACCEPTED WITH EXCEPTIONS. Independent Linux evidence applies to Parts 02–05. Parts 06–08 hand off Windows runtime results, including scoped integrity and reporting checks, with current Linux pending. This part recorded a new initial baseline and a separate post-change result.

## Initial source and build baseline

The Part 08 archive measured 220,240 bytes with 102 unique ZIP members and 101 SHA-256 manifest entries. Archive SHA-256 `581fdb638bfbd8f6f6d03c86c5275fd7eda3342aa3523d2fee741e23e5859394`. All manifest and CRC checks passed. All 72 technical files in the archive matched the pre-edit workspace and form the initial source manifest. Nine archived documentation copies differ from the workspace through packaging and anonymization: README, ROADMAP, architecture-plan, environment, part-02-report, part-03-report, part-04-report, requirements and test-plan. The archived baseline includes no original source.

The baseline and final Windows trees used Visual Studio Community 2026 18.12.1, x64 v145 MSVC 19.52.37029.0, Windows SDK 10.0.26100.0, MSBuild 18.12.3.55912, CMake/CTest 4.3.1-msvc1, Python 3.14.4, and the x64 developer environment. Baseline configure used 6.3 seconds in CMake, and log write intervals were approximately 49.85 seconds for Debug and 49.11 seconds for Release. Final configure reported 7.2 seconds configure time. Both clean build runs had zero compiler warnings in the normal configurations.

    call <visual-studio-install>/Common7/Tools/VsDevCmd.bat -arch=amd64 -host_arch=amd64
    cmake --preset windows-vs2026 --fresh
    cmake --build --preset windows-debug --clean-first
    cmake --build --preset windows-release --clean-first
    ctest --preset windows-debug --output-on-failure -V
    ctest --preset windows-release --output-on-failure -V

The same sequence was used at baseline and after implementation. Configuration, builds and CTest exited 0. The table subtracts native skips from PASS, even when the CTest summary displays 100%.

| Run | Registered | PASS | FAIL | NOT RUN | CTest seconds | Exit |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Initial Debug | 34 | 31 | 0 | 3 | 42.07 | 0 |
| Initial Release | 34 | 31 | 0 | 3 | 40.84 | 0 |
| Final Debug | 47 | 44 | 0 | 3 | 76.50 | 0 |
| Final Release | 47 | 44 | 0 | 3 | 50.93 | 0 |
| Final MSVC ASan RelWithDebInfo | 47 | 44 | 0 | 3 | 79.96 | 0 |

Native Windows symlink creation returned 1314, hard-link fixture setup returned permission denied 13, junction setup exited 1, and a live cloud-only placeholder was unavailable in the required Windows sandbox. The three skipped registrants were unit.image_reader.links, recovery.native_links and integrity.links. Ordinary file restrictions, device syntax, paths with spaces and Unicode, partial I/O, exclusive stage, no-replace publication, collision/concurrency, and cleanup were separately executed with controlled fixtures and fault seams. The [release gate](release-readiness.md) distinguishes those observations from native link evidence.

## Implementation, regressions and verification

- The [security audit](security-audit.md) reviews all 22 categories. A carving cursor underflow risk was corrected before arithmetic, three stack-heavy buffers were moved to bounded dynamic allocation, the paired CLI optional guard was made explicit, and the FAT entry classifier was made directly testable using the production implementation.
- [Static analysis](static-analysis.md) records two successful analyzer configurations, a residual CRC false positive and five Clang optional-modeling false positives. No confirmed unresolved critical or high-severity defect was identified in the reviewed scope.
- [Sanitizer results](sanitizer-results.md) cover the full suite, including production parsers, lexical and transaction tests, hash and publication readback, and reporting. [Coverage results](code-coverage.md) record available measurement and limitations.
- The 65,536-step FAT limit was retained. The valid 65,537-cluster fixture reaches a resource limit instead of a corrupt-chain report. The 64 KiB rolling signature block crosses fixture boundaries. The hard cap test read exactly 268,435,456 of 268,435,968 data bytes and published zero outputs. A JPEG requiring one byte beyond the 16,777,216-byte candidate cap was reported RESOURCE_LIMIT. The dense-signature fixture exhausts the 1,024-candidate limit.
- CLI and regression fixtures exercise help/version, info/list/deleted, recovery, each carving type, whole-file and range hashing, MATCH/MISMATCH including exit 4, JSON and text reports, image/volume hashing, and secure report publication. Independent Python validates sizes, offsets, output bytes, SHA-256 and strict JSON. The 2,147,483,666-byte sparse input and ranges beyond 2 GiB exercised independent hashlib checks.
- [Accuracy](recovery-accuracy.md) distinguishes six eligible exact deleted exports and eight known exact carving outputs from 17 controlled deleted rejections, unsupported formats, incomplete scans, and two fragment/overwrite exports with historical content explicitly unverified.
- [Benchmark methodology](benchmark-methodology.md) and [actual results](benchmark-results.md) use an optimized Release runner, three samples per fixture and measured logical bytes. Optional TestDisk/PhotoRec comparison is NOT RUN because the programs were unavailable.
- [Threat model](threat-model.md) and [dependency and provenance inventory](dependency-inventory.md) document known limits, platform APIs and independent production source.

## Campaign measurements

Each target ran 10,000 cases per configuration. Times below are measured inside each process in seconds. The three runs repeat the exact seed-derived cases. The bounded whole-image cases ran separately. There were zero crashes, timeouts, sanitizer diagnostics or unexpected outcomes in these campaigns.

| Production target | Seed | Cases per configuration | Debug s | Release s | ASan s |
| --- | ---: | ---: | ---: | ---: | ---: |
| boot | 4197580809 | 10,000 | 0.069840 | 0.005098 | 0.096369 |
| fat | 4197580810 | 10,000 | 0.049503 | 0.003690 | 0.070416 |
| entry | 4197580811 | 10,000 | 0.063534 | 0.004449 | 0.087608 |
| lfn | 4197580812 | 10,000 | 0.045738 | 0.004710 | 0.102955 |
| timestamp | 4197580813 | 10,000 | 0.072247 | 0.004368 | 0.090615 |
| jpeg | 4197580814 | 10,000 | 0.069490 | 0.008997 | 0.185327 |
| png | 4197580815 | 10,000 | 0.049414 | 0.005000 | 0.141818 |
| cli | 4197580816 | 10,000 | 0.289521 | 0.017744 | 0.666210 |
| sha | 4197580817 | 10,000 | 0.132888 | 0.013314 | 0.121527 |
| json | 4197580818 | 10,000 | 0.267220 | 0.026946 | 0.483170 |

Whole-image campaign seed 4197583369, 64 cases per configuration. CTest durations 2.57 s Debug, 2.31 s Release, 4.25 s ASan. The campaigns, minimized cursor regression, endianness boundaries and available replay are documented in [fuzzing](fuzzing.md).

## Preservation, evidence and portable package

308 of 308 original relative paths, sizes and SHA-256 hashes were verified before and after. Preserved `src/proje_2.cpp` held 4,450 bytes and SHA-256 `4FAFDA2408C07C76C7F457509EA6AC98FB02A9F01C98DFF52F3068FFD1543739`. Synthetic image suites rechecked immutable file hashes and used explicitly mutated fixtures for write/short-read checks. Backup remains USER CONFIRMED — NOT INDEPENDENTLY VERIFIED.

Local evidence lives under `build/part09-validation/` in `baseline-*.log`, `final-*.log`, `asan-final-*.log`, `analyze*.log`, `tidy-direct.log`, coverage logs and `benchmark.json`. The portable ZIP carries the sanitized documentation, small deterministic seeds and regression, full current source and test scripts, runtime procedure, source-history manifest, benchmark JSON, and packaging manifest. Its metadata is recorded separately from the archived report because the archive digest depends on the report bytes. Linux operation is pending from the [portable procedure](runtime-validation.md#part-09-current-platform-gate).

## Acceptance

| QA | Status | Evidence |
| --- | --- | --- |
| QA-01 | PASS | 101 Part 08 hashes and 72 original technical copies verified. |
| QA-02 | PASS | 22 production review categories documented. |
| QA-03 | PASS | MSVC and Clang analyzer runs and limitations classified. |
| QA-04 | PASS | Confirmed within-scope findings fixed. No known unresolved critical/high finding. |
| QA-05 | PASS | Ten production small targets and one whole-image campaign. |
| QA-06 | PASS | 100,000 small and 64 whole-image cases per configuration, timed. |
| QA-07 | PASS | Cursor range regression fixed and replayed, no open campaign failure. |
| QA-08 | PASS | Clean Windows Debug build exit 0. |
| QA-09 | PASS | Clean Windows Release build exit 0. |
| QA-10 | PASS | 44 executable Debug tests, three native scenarios NOT RUN. |
| QA-11 | PASS | 44 executable Release tests, three native scenarios NOT RUN. |
| QA-12 | PASS | Windows ASan 44 PASS, three native scenarios NOT RUN. |
| QA-13 | PASS | FAT32 geometry, allocation, chain and directory boundary cases passed. |
| QA-14 | PASS | Recovery conflict, fault and known-payload checks passed. |
| QA-15 | PASS | JPEG/PNG negative controls, restart/stuffing, CRC, boundaries and capped scans passed. |
| QA-16 | PASS | SHA-256 vectors, ranges, lifecycle and file/stage comparisons passed. |
| QA-17 | PASS | Strict JSON, limits, text escaping and reporting evidence passed. |
| QA-18 | PASS on tested Windows paths | Existing and concurrent outputs preserved. Native link exceptions and Linux remain open. |
| QA-19 | PASS for recording | Native unexecuted scenarios retain NOT RUN. |
| QA-20 | PASS for recording | Windows line 90.7% and function 99.4%. Branch coverage NOT RUN. |
| QA-21 | PASS | Optimized four-fixture, three-repetition measurements. |
| QA-22 | PASS | Fixture denominators, accuracy and independent digest evidence. |
| QA-23 | PASS | Threat model and security audit completed. |
| QA-24 | PASS | Platform dependencies, provenance and license gate recorded. |
| QA-25 | PASS | 308 originals and preserved C++ verified at both boundaries. |
| QA-26 | PASS for recording | Linux runtime and secure publication NOT RUN. |
| QA-27 | PASS | Part 09 technical documentation and actual results. |
| QA-28 | PASS | Portable package with manifest, tested extracted source and deterministic fixtures. |
| QA-29 | PASS for evaluation | Final cross-platform release remains BLOCKED. |
| QA-30 | PASS for evaluation | Windows QA can be handed off. Linux and release gates remain outstanding. |
