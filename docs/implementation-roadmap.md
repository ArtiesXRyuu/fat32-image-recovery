# Implementation roadmap

> Historical planning record: the early modernization proposals and authorization gates below are retained for context. For the delivered Windows-first candidate and current instructions, use the [README](../README.md), [user guide](user-guide.md) and [release readiness record](release-readiness.md).

Stage 02 found a partial historical prototype. Stages 03–07 below are proposals. Confirm an independently verified backup and authorize Stage 03 after choosing whether to supply the missing source or approve implementation of missing components. The FAT32 volume-image scope stays in effect throughout.

## Stage 03 — Source recovery and refactoring

- **Priority P0.** Verify ownership and completeness of any supplied headers and C modules. Build a self-contained baseline where possible, preserve useful CLI semantics and isolate image reads and FAT32 parsing. Correct the bounds-first iteration, entry termination, signed-byte handling, FAT chain checks and CLI exit-status defects documented in the audit.
- **Files and technology.** Add `CMakeLists.txt`, `src/cli.cpp`, `src/image_reader.{hpp,cpp}`, `src/fat32.{hpp,cpp}` and starter `tests/` checks. Record original files and decisions in `docs/source-provenance.md` and `docs/architecture-plan.md`. Use C++17, CMake and CTest on Windows x64 MSVC and Linux x64 GCC.
- **Dependency and boundary.** Resolve backup, authorizations and source strategy first. Keep the historical copy intact. Work in the authorized project directory with regular synthetic images only and no export at this stage.
- **Acceptance.** Record usable or missing legacy modules and why. Demonstrate a self-contained build on both target systems and synthetic geometry and root-listing smoke tests, including a full directory cluster and controlled truncation failure.

## Stage 04 — Modernization and functional completion

- **Priority P0.** Finish BPB, FAT selection and root directory handling. Add stable deleted-candidate IDs and explicit conservative contiguous export. Resolve missing recovery logic, malformed offsets and unreliable option handling. Reject allocated, ambiguous, unsupported, and out-of-bounds candidates.
- **Files and technology.** Update `src/cli.cpp`, `src/fat32.{hpp,cpp}`, and the reader as needed. Add `src/recovery.{hpp,cpp}`, wire CMake targets and extend `tests/`. Use bounded standard-library reads and small native file-safety adapters where needed.
- **Dependency and boundary.** Start from the Stage 03 parser and independently described fixture layout. Accept only synthetic regular files. Send output to a distinct directory with safe names and no overwrite. Exclude signature carving and fragmented deleted-file recovery.
- **Acceptance.** Map R1–R6 to observed checks. Export exactly the expected bytes on a known fixture, preserve the input digest, identify the contiguous inference and leave no finalized file on failure.

## Stage 05 — Testing, security and validation

- **Priority P0.** Execute unit, integration, regression, malformed-input and failure-path cases. Resolve crashes, hangs, unexpected writes, misclassification, unsafe paths, ambiguous exports and inconsistent exit codes found during validation.
- **Files and technology.** Complete `tests/`, a reproducible fixture generator and manifest, `docs/test-plan.md` and `docs/test-report.md`. Use CTest, optional compatible address and undefined-behavior sanitizers, independent SHA-256 tools and target-platform runs.
- **Dependency and boundary.** Require a frozen feature contract from Stage 04. Generate fixtures locally and use only regular files. Check device-path rejection with validation-level strings or doubles without opening a device.
- **Acceptance.** Record exact executions for Windows and Linux. Verify expected bytes, output and input digests, deterministic failures, no successful export for rejected candidates and no image mutation on success or failure. Resolve release-blocking failures.

## Stage 06 — Technical documentation

- **Priority P1.** Document verified build and use, parser guarantees, conditions that limit recovery and diagnosed failure modes. Remove stale claims about full post-format recovery and clearly attribute historical and modern code.
- **Files and technology.** Complete `README.md`, `docs/architecture.md`, `docs/troubleshooting.md`, `docs/interview-guide.md`, provenance, and the test report. Use Markdown and known synthetic CLI transcripts.
- **Dependency and boundary.** Build on the Stage 05 evidence. Keep transcripts free of personal paths and data and publish only rights-cleared synthetic examples.
- **Acceptance.** Re-run instructions from a clean project copy and verify example output, limitations and historical attribution against evidence.

## Stage 07 — GitHub readiness and release

- **Priority P0.** Resolve release rights, secret and generated-file exposure, incomplete test evidence and inaccurate release claims. Review the candidate tree and any candidate history. Keep the repository private initially.
- **Files and technology.** Update `.gitignore`, `CHANGELOG.md`, `SECURITY.md` and release review documentation. Add meaningful CMake/CTest CI only when the build and tests are reproducible. Add `LICENSE` after the user's rights and license decision.
- **Dependency and boundary.** Require a verified Stage 05–06 baseline and user authorization for repository creation, push, merge, publication or visibility change. Exclude private archive paths, original documents, unauthorized historical files and generated image data.
- **Acceptance.** Record the content, rights and test review. If GitHub operations are explicitly approved, verify the actual private repository and report only links to artifacts that exist.

## Stage 02.1 roadmap update

| Stage | Revised work and effect on effort |
|---|---|
| 03 | Confirm backup and source direction before work. Retain the legacy CLI intent. Use the new evidence to avoid another investigation of the unrelated submitted CMake target. Implement or adapt the authorized regular-file reader, checked FAT32 parser and root listing. No confirmed first-party dependency has been recovered, so core implementation effort remains. |
| 04 | Keep explicit contiguous candidate export as the first release goal. Design refusal and short-read propagation before output publication. Treat unformat and carving as separately authorized expansion. The submitted recovery modules supply test scenarios and no adopted feature implementation. |
| 05 | Extend the synthetic test matrix with valid reinitialized FAT32, short reads during copying, signature-only payloads and controls that distinguish allocation evidence from byte identity. Build and test with the portable version, preserving input hashes. |
| 06 | Explain the Linux prototype, the separate C99 submission, both reports and the third-party relationship with accurate attribution. Document verified behavior and limits in the released usage guide. |
| 07 | Exclude third-party-derived modules, packaged binaries, personal documents and generated artifacts. Confirm redistribution rights for eligible historical source and record authorization before any GitHub operation. |

The discovery lowers research and ambiguity costs. It adds concrete regression cases and clarifies what can be retained. It provides no supported working recovery engine or fixtures for the initial release. Stage 03 stays **BLOCKED** on the independent backup evidence, the source strategy decision and separate stage authorization.

## Binding ten-part plan

The user approved this sequence on 2026-11-28. It supersedes the historical Stage 03–07 implementation proposals above for Data Recovery. [Scope and acceptance criteria](requirements.md#v100-requirements) · [Architecture](architecture-plan.md#part-01-approved-architecture-direction)

Use only synthetic regular images in development and testing. All implementation files and generated evidence belong in the authorized development tree. Keep the archived C++ file out of build targets. At each part boundary record files, decisions, executed checks, test inputs and observed results, repeat source-integrity verification, capture blockers and stop for the next authorization. Planned tests below are NOT RUN in Part 01. File paths are prospective and may be refined within the same approved feature scope.

### Part 01 — Project Foundation & Source Preservation

- **Objective and prerequisites** — Establish the first-party baseline, scope, research, environment and release destination. Requires the Stage 02.1 manifest and user authorization for independent implementation direction.
- **Dependencies and sequence** — Compare original file paths, sizes and hashes. Stream the exact archived member and compare the copy. Verify backup coverage and restore/independence when authorized. Check existing tool versions and GitHub metadata read-only. Record technical decisions and all phase gates.
- **Files and methods** — Maintain `ROADMAP.md`, `docs/implementation-roadmap.md`, `docs/requirements.md`, `docs/architecture-plan.md`, `docs/source-provenance.md`, `docs/references.md`, `docs/environment.md` and `docs/part-01-report.md`. Use the established SHA-256 manifest and official specifications.
- **Tests and acceptance** — All 308 original paths, sizes and hashes match. The 4,450-byte C++ source matches the archived member. Independent backup verification passes. Research, tool survey, independent-source strategy and a complete roadmap are recorded. Current backup verification is BLOCKED.
- **Security and deliverables** — Originals and GitHub remain read-only. No compile or application execution. Deliver the eight foundation documents and a result for each acceptance item.

### Part 02 — Build System & Application Skeleton

- **Objective and prerequisites** — Establish a portable build and CLI entry point. Requires Part 01 acceptance, explicit Part 02 authorization and CMake/CTest plus a supported compiler in the build environment.
- **Dependencies and sequence** — Configure a project with explicit C++17 and disabled compiler extensions. Add version, help and structured invocation errors. Route output and exit codes deterministically and register CTest smoke checks. Compile only independent source files.
- **Files and methods** — Add `CMakeLists.txt`, optional `CMakePresets.json` if it simplifies the two toolchains, `src/main.cpp`, `src/cli.cpp`, `src/cli.hpp` and `tests/cli_smoke.cmake`. Use native Windows MSVC and Linux GCC generators with out-of-source build directories.
- **Tests and acceptance** — Configure and build the skeleton on both native targets, with exact tool versions recorded. CTest covers help, version, unknown command, missing argument and conflicting arguments. Successful informational requests exit zero and invalid invocations exit nonzero with diagnostics.
- **Security and deliverables** — CLI smoke paths do not open images. No legacy flags are inferred into file operations. Deliver build definitions, independent CLI skeleton and repeatable smoke checks.

### Part 03 — Secure Read-Only Image Reader

- **Objective and prerequisites** — Introduce an exact positioned-read interface for local regular files. Depends on the Part 02 result/error contract.
- **Dependencies and sequence** — Establish native file opening and identity verification on each OS. Expose immutable length and an exact read operation. Add checked addition, multiplication, narrowing and unsigned endian decoding. Distinguish open, range, interrupted/partial I/O and EOF failures.
- **Files and methods** — Add `src/image_reader.hpp`, `src/platform/image_reader_windows.cpp`, `src/platform/image_reader_linux.cpp`, `src/binary.hpp`, and `tests/image_reader_tests.cpp`. Use RAII, positioned reads, fixed-size buffers and range checks before native conversion.
- **Tests and acceptance** — Independently specified bytes, zero/EOF ranges, sparse offsets beyond 2 GiB, endianness, overflow, and simulated short reads pass. Reject directories, redirected paths and device-like strings. Demonstrate unchanged input bytes on success and failure.
- **Security and deliverables** — Reject device namespaces before open. Establish file type from the opened object and avoid blocking open on special file types. Keep only a read-only handle. Deliver reusable reader, byte helpers and tests.

### Part 04 — FAT32 Core Parsing Engine

- **Objective and prerequisites** — Decode trustworthy FAT32 geometry and cluster chains. Depends on the exact-read and checked arithmetic interface from Part 03.
- **Dependencies and sequence** — Validate boot/BPB fields and signature. Classify by cluster count and compute each region incrementally with checked arithmetic. Validate table capacity and mirror/active selection. Walk masked entries by value class and enforce cycle and work limits.
- **Files and methods** — Add `src/fat32_volume.hpp`, `src/fat32_volume.cpp`, `src/fat_chain.cpp`, `tests/fat32_tests.cpp` and deterministic fixtures under `tests/fixtures/`. Treat FSInfo as advisory and check table entries used by traversal under mirroring.
- **Tests and acceptance** — Geometry and table offsets match manifests. Cover classification boundary, supported sector sizes, active FAT, mirrored mismatch, bad/free/reserved/EOC, cycles, overflows, undersized FATs and truncated regions. Malformed input produces a deterministic diagnostic.
- **Security and deliverables** — No partition-table discovery or repairs. No metadata-driven unchecked allocation. Deliver geometry, table and bounded chain modules and unit/negative evidence.

### Part 05 — Directory & File Analysis Engine

- **Objective and prerequisites** — Enumerate root and subdirectories and detect deleted short-entry candidates. Depends on Part 04 geometry and chain validation.
- **Dependencies and sequence** — Iterate complete 32-byte records. Check the name marker before attributes, skip labels and special entries, decode metadata and validate LFN ordering, checksums and encoding. Fall back to SFN for invalid LFN. Bound subdirectory traversal, separate deleted candidate IDs from display names and retain entry offsets.
- **Files and methods** — Add `src/fat32_directory.hpp`, `src/fat32_directory.cpp`, `tests/directory_tests.cpp`, update CLI and deterministic fixtures. Use validated UTF-8 conversion and an explicit documented SFN encoding strategy.
- **Tests and acceptance** — Cover full directory clusters, fragmented directory chains, live attribute-zero entries, 0x00/0x05/0xE5 cases, LFN chains across cluster boundaries, malformed sequences, nested entries and directory cycles. Exact expected listing and stable candidate IDs match.
- **Security and deliverables** — Escape names for presentation, avoid path generation from directory records, and keep enumeration read-only. Deliver listing, metadata model, candidate detection and fixtures.

### Part 06 — Deleted File Recovery Engine

- **Objective and prerequisites** — Export eligible contiguous data using an explicit candidate ID and output directory. Depends on Parts 03–05.
- **Dependencies and sequence** — Validate candidate type, start cluster and declared byte count. Compute a contiguous extent, check required cluster allocation in the selected FAT and detect known conflicting extents. Stream exactly the declared bytes to exclusive staging output. Publish in the same verified output directory without replacement after successful copy.
- **Files and methods** — Add `src/recovery.hpp`, `src/recovery.cpp`, `src/output_file.hpp`, native `src/platform/output_file_*.cpp` and `tests/recovery_tests.cpp`. Use generated basenames, stable identities, validated directory handles or equivalent platform checks and explicit partial-write handling.
- **Tests and acceptance** — Match expected bytes and exact length including a partial last cluster. Reject allocated/conflicting extents, nonregular output endpoints, aliases, collisions and injected I/O failure. No final file appears after a failed copy, including after a complete first chunk. Input SHA-256 remains unchanged.
- **Security and deliverables** — Keep the contiguous inference distinct from verification. Never restore in-place or overwrite. Deliver candidate planning, output transaction, CLI action and regression cases.

### Part 07 — File Carving & Post-Format Recovery

- **Objective and prerequisites** — Recover structurally valid contiguous JPEG/PNG candidates in controlled synthetic quick-format cases. Depends on the reader, validated geometry and secure output transaction.
- **Dependencies and sequence** — Scan the validated data range in bounded overlapping windows. Derive candidates from signatures and validate full JPEG marker/scan framing or PNG header, chunk order, lengths and CRC. Export only a validated extent through the same safe output boundary. Generate quick-format scenarios by replacing metadata in a disposable image copy during fixture construction, then freeze it for analysis.
- **Files and methods** — Add `src/carver.hpp`, `src/carver.cpp`, `src/jpeg_structure.cpp`, `src/png_structure.cpp`, and `tests/carving_tests.cpp` with synthetic payloads. Report input byte offsets, extents and validation reason. Bound candidate processing and allocate by fixed window.
- **Tests and acceptance** — Verify exact expected JPEG and PNG bytes from fixtures with reinitialized metadata and preserved payloads. Include unaligned and cross-window markers, multiple valid objects, malformed lengths, JPEG scan transitions, missing terminators, invalid PNG CRC, truncated/fragmented fixtures and overwritten negative controls. Compare known hashes using independent tooling until Part 08.
- **Security and deliverables** — No device formatting and no writes to inputs. Structural validation describes the carved range. It does not claim pixel decoding or guaranteed recovery of fragmented/overwritten files. Deliver validators, scan and export path, controlled fixture variants and results.

### Part 08 — Integrity Verification & Reporting

- **Objective and prerequisites** — Add streaming input/output SHA-256, verification and interoperable reports. Depends on Parts 02–07 and their typed outcomes.
- **Dependencies and sequence** — Implement a small specification-based streaming SHA-256 module for content integrity, independently test it with known vectors and platform tools, and attach digests to relevant input/output operations. Assign states for ineligible, structurally validated, exported, digest match/mismatch and failure. Serialize one result model to text and versioned UTF-8 JSON.
- **Files and methods** — Add `src/sha256.hpp`, `src/sha256.cpp`, `src/report.hpp`, `src/report.cpp`, `docs/report-schema.md` and `tests/report_tests.cpp`. Use checked lengths, deterministic ordering, JSON escaping and exact decimal strings for offsets and lengths.
- **Tests and acceptance** — Verify empty, short and block-boundary vector cases and independent file hashes. Parse JSON with an independent parser, test hostile names/control characters and check diagnostic codes and expected-digest mismatch. Correlate complete outputs with verified fixture evidence.
- **Security and deliverables** — No digest is treated as proof of source identity without a trusted expected digest. Report errors and optional metadata without leaking unrelated host paths. Deliver hash module, report formats and test evidence.

### Part 09 — Testing, Security & Performance Validation

- **Objective and prerequisites** — Measure correctness, safety and performance for the defined feature set. Depends on Parts 02–08 and native toolchains.
- **Dependencies and sequence** — Freeze fixtures and expected results. Run unit, integration, regression, negative and boundary checks. Exercise parsers with bounded synthetic fuzz inputs under available sanitizers. Perform path and output race/collision tests. Run repeatable benchmark cases with representative synthetic image sizes.
- **Files and methods** — Extend `tests/`, add bounded fuzz and benchmark tooling under `tests/`, and record executions in `docs/test-report.md`. Update `docs/test-plan.md`. Use CTest, native Windows and Linux runs, optional Clang sanitizer build, fixed seeds, fixture digests and a recorded workload.
- **Tests and acceptance** — Required cases pass on both platforms, output bytes and integrity checks agree, no unresolved release-blocking crashes/sanitizer findings, and no unauthorized mutation is observed. Record actual timings and memory with environment, run counts and workload. Document non-executed, blocked or failed cases explicitly.
- **Security and deliverables** — Fuzz and benchmarks run locally against generated content with bounded resources. Device rejection uses strings or doubles. Deliver reproducible fixtures, tests, robustness evidence and measured findings.

### Part 10 — Documentation, GitHub & Final Release

- **Objective and prerequisites** — Prepare the independent release and publish v1.0.0 only after user approval. Depends on Part 09 evidence, source and redistribution rights, license decision and authorized GitHub actions.
- **Dependencies and sequence** — Verify clean-build instructions and synthetic examples. Document implementation, limitations, security and historical attribution. Prepare CI for the verified Windows/Linux build matrix. Review source, history and release artifacts for rights, secrets, personal data and excluded binaries/fixtures. If authorized, confirm private visibility and publish reviewed artifacts.
- **Files and methods** — Update `README.md`, `CHANGELOG.md`, `SECURITY.md`, architecture/troubleshooting documentation, provenance, `.gitignore`, and `.github/workflows/ci.yml`. Create `LICENSE` only after the user approves a license. Record tool versions and documented release evidence.
- **Tests and acceptance** — Users can reproduce builds/tests from a clean checkout. Approved CI is green on both targets, artifacts have digests, provenance checks pass and visibility and tag are verified after authorized publication. Any withheld operation is clearly recorded.
- **Security and deliverables** — Keep original reports, packaged binaries and unverified third-party source outside release content. Repository creation, local Git initialization, commit, push, branch publication, merge, visibility and release actions require the applicable explicit authorization. Deliver release documentation, CI, rights review and only verifiably available release links.

## Part 06 implementation record

The implementation follows Part 06 in the binding sequence. The recovery library is in `include/fat32_recovery/recovery/` and `src/recovery/`. Native staging is behind the transaction interface shared by both operating systems. Linux verification of this implementation is tracked with the portable validation package. [Delivery report](part-06-report.md)

## Part 07 implementation record

The carver and structural validators are implemented in `src/carving/` with the public model in `include/fat32_recovery/carving/`. The independent fixture generator and core tests are in `tests/carving/`. Progressive JPEG and raw image carving are outside the supported subset. The binding ten-part sequence remains unchanged. [Part 07 report](part-07-report.md)

## Part 08 implementation record

Integrity sources are under `src/integrity/` and reporting sources are under `src/reporting/`, with public interfaces under `include/fat32_recovery/`. The report and verify commands use the supported C++17 implementation and the existing output transaction. The ten-part implementation sequence remains binding. [Part 08 evidence](part-08-report.md)
