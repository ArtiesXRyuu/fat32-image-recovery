# FAT32 Image Recovery roadmap

**Current target** v1.0.0 on Windows x64; Linux x86-64 remains experimental. Historical cross-platform gates below describe the earlier plan. The ten-part table records the original implementation plan. The dated entries below are historical checkpoints, not pending instructions for the current candidate. The earlier Stage 03–07 plan is retained for historical context. [Detailed implementation plan](docs/implementation-roadmap.md#binding-ten-part-plan) · [Release requirements](docs/requirements.md#v100-requirements)

| Part | Objective | Exit evidence |
|---|---|---|
| 01 | Project Foundation & Source Preservation | Source SHA-256, verified independent backup, scope, architecture, research, environment and all ten acceptance definitions. **ACCEPTED WITH EXCEPTIONS**. |
| 02 | Build System & Application Skeleton | Native x64 C++17 build, stable help/version and usage status, and smoke tests registered with CTest. |
| 03 | Secure Read-Only Image Reader | Regular-file handle validation, exact bounded 64-bit reads, endian helpers, and safe denials. |
| 04 | FAT32 Core Parsing Engine | Checked BPB and geometry, FAT selection and bounded cluster chains with classified faults. |
| 05 | Directory & File Analysis Engine | Bounded root and subdirectory enumeration, validated SFN/LFN metadata and deleted-entry candidates. |
| 06 | Deleted File Recovery Engine | Explicit contiguous recovery, allocation conflict checks, and no-clobber output with exact file length. |
| 07 | File Carving & Post-Format Recovery | Structurally validated JPEG/PNG candidates and byte-verified recovery from controlled synthetic quick-format cases. |
| 08 | Integrity Verification & Reporting | Streaming SHA-256, deterministic text and JSON, and distinct evidence levels and error states. |
| 09 | Testing, Security & Performance Validation | Windows and Linux runs, regression, boundary, fuzz and benchmark evidence on synthetic fixtures. |
| 10 | Documentation, GitHub & Final Release | Reproducible instructions, CI, source-rights review and separately authorized private v1.0.0 release. |

The Part 01.1 entries below record earlier readiness findings. For current acceptance, consult the [release readiness record](docs/release-readiness.md).

## Part 01.1 readiness status

Updated 2026-11-28. **Part 01 remains BLOCKED.** The original source integrity check and sample archive restore passed. The available backup accounts for 24 of 308 baseline files across current and former paths and shares the original OneDrive tree. Part 02 remains gated by a verified complete independent backup, a successful C++17 CMake/CTest smoke test and explicit authorization. Part 01.1 acceptance review (workspace record)

## Part 01.1 toolchain follow-up status

Updated 2026-11-29. The Visual Studio x64 toolchain passed detection, CMake configure and C++17 compilation. Windows Device Guard blocked the smoke executable and CTest reported a failed launch. **Part 01 remains BLOCKED** pending a verified complete independent backup. Part 02 also awaits a successful runtime smoke test and explicit authorization. Follow-up results (workspace record)

## Part 02 delivery status

Updated 2026-11-29. Part 01 is **ACCEPTED WITH EXCEPTIONS** based on user confirmation of backup and authorization. Independent backup verification and Windows runtime remain open. Part 02 is **IMPLEMENTED — RUNTIME VERIFICATION PENDING**. Windows Debug and Release builds passed. Device Guard blocked the CLI, and Linux build and runtime remain unverified. Part 03 requires separate authorization. Part 01 closure (workspace record) · [Part 02 results](docs/part-02-report.md)

## Part 03 delivery status

Updated 2026-11-29. Part 03 is **IMPLEMENTED — RUNTIME VERIFICATION PENDING**. Windows x64 Debug and Release builds passed. Device Guard blocked reader execution. Linux was not run. Part 04 requires separate authorization and has not started. [Part 03 results](docs/part-03-report.md)

## Part 04 delivery status

Updated 2026-11-29. Part 04 is **IMPLEMENTED — RUNTIME VERIFICATION PENDING**. Windows x64 Debug and Release builds and the independent fixture test passed. Windows application control blocked the parser suite, and Linux was not run. Part 05 has not started and requires separate authorization. The runtime verification checkpoint for Parts 02–04 remains mandatory before Part 06. [Part 04 evidence](docs/part-04-report.md)

## Part 05 delivery status

Updated 2026-11-29. Part 05 is **IMPLEMENTED — RUNTIME VERIFICATION PENDING**. Windows x64 Debug and Release builds and independent fixture checks passed. The directory test executable started but the Windows reader returned native error 87 before parsing. Linux was **NOT RUN**. Part 06 requires the complete shared Parts 02–05 Linux runtime checkpoint and separate authorization. [Part 05 evidence](docs/part-05-report.md) · [Linux runtime checkpoint](docs/runtime-validation.md)

## Part 05.1 validation status

Updated 2026-11-30. Parts 02–05 are **WINDOWS RUNTIME VERIFIED — LINUX VERIFICATION PENDING** for the executed Windows scenarios. The Windows link rejection case was **NOT RUN** because the synthetic link could not be created. The error 87 regression is fixed. Part 06 remains **BLOCKED — PRE-RECOVERY VALIDATION REQUIRED** pending the shared Linux checkpoint and separate authorization. The ten-part implementation sequence remains binding. [Part 05.1 evidence](docs/part-05.1-report.md)

## Part 06 delivery status

Updated 2026-11-30. Independent Linux runtime results close the pre-Part-06 checkpoint for the source baseline verified in Parts 02–05. Part 01 remains ACCEPTED WITH EXCEPTIONS. Part 03 retains Windows live-link and cloud-only exceptions. Part 06 is **WINDOWS RUNTIME VERIFIED — LINUX VERIFICATION PENDING**, with 23 of 25 cases passed in each Windows configuration and two link cases not run. Part 07 requires separate authorization. [Part 06 evidence](docs/part-06-report.md)

## Part 07 delivery status

Updated 2026-11-30. Part 07 implements bounded JPEG and PNG carving and controlled post-format recovery. Windows runtime was verified for executable scenarios. Linux Parts 06–07 and live Windows link/placeholder cases remain pending. Part 08 requires separate authorization. [Part 07 evidence](docs/part-07-report.md)

## Part 08 delivery status

Updated 2026-11-30. Part 08 implements streaming SHA-256, expected digest comparison, staging verification and versioned JSON/text reporting. Windows runtime was verified for executable cases. Linux Parts 06–08 and Windows live link and cloud-only cases remain open and are recorded for Part 09. Part 09 requires separate authorization. [Part 08 evidence](docs/part-08-report.md)


## Part 09 validation status

Windows quality assurance and release gates are recorded in the [Part 09 report](docs/part-09-report.md). Current Linux runtime and native secure publication verification remain pending. Parts 06–09 require manifest-bound Linux evidence before any cross-platform release. Part 10 remains separately authorized.


## Part 10 private source publication scope

The authorized publication uses the Part 09 technical baseline. Final Part 10 acceptance remains open for current Linux runtime and secure publication evidence, remaining native platform exceptions, and a license decision. See the [release readiness record](docs/release-readiness.md) and [source provenance](docs/source-provenance.md).


## Part 10 release-candidate scope (2026-12-02)

The historical private main-branch publication of the Part 09 baseline is verified; the current source repository is public. The current Windows-first candidate is 1.0.0-rc.1; the stable v1.0.0 release remains gated by Windows CI, native security exception review, packaging verification, and distribution-rights review (MIT approved by the owner on 2026-12-02). Linux verification is required only for claims of verified Linux support or a cross-platform release. See [current release gate](docs/release-readiness.md) and [Part 10 report](docs/part-10-report.md). Historical records above are unchanged.
