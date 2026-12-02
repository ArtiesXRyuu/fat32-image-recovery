# Initial release requirements

Proposed Stage 03–07 baseline, pending user direction on the missing legacy modules and independent stage authorization.

| ID | Requirement | Release evidence |
|---|---|---|
| R1 | Accept a synthetic regular file containing a raw FAT32 volume beginning at byte zero. Open read-only and reject device paths, non-regular files and redirected inputs outside the authorized test area. | Input-denial and integrity tests on Windows and Linux. |
| R2 | Report validated geometry from a supported FAT32 BPB. Verify signatures, cluster-count classification, sector and cluster size fields, volume extent, FAT capacity and root cluster before traversal. | Exact metadata checks against independently described fixtures and controlled failures. |
| R3 | List live short-name entries in the root chain, follow fragmented root clusters, stop at the directory terminator and identify eligible deleted short-name records for explicit selection. | Exact listing, validated offsets and candidate IDs. |
| R4 | Offer explicit export of an unambiguous deleted root regular-file candidate when its contiguous extent is within bounds and all required clusters are free in the selected FAT. Withhold ambiguous, unsupported or conflicting candidates. | Expected output size and bytes, SHA-256 and refusals on ambiguous or reallocated extents. |
| R5 | Use a separate output directory, generated safe basenames and no-overwrite writes. Publish output only after a complete copy. Report evidence and uncertainty for any contiguous inference. | Collision, short-read, partial-write and input-alias checks. |
| R6 | Provide deterministic diagnostics and nonzero error status for invalid invocation, unsupported layout, corrupt metadata and unsafe or failed export. | Scripted checks of return codes, stderr and output state. |
| R7 | Reproduce native x64 Windows and Linux builds with CMake, C++17 and the standard library. Generate and validate fixtures in an authorized local test directory. | Recorded versions, build/test commands and observed CTest results. |

Deleted short names lose their first byte. Use the directory entry offset as candidate identity and display the missing character as unknown. A contiguous extent is a hypothesis even when currently marked free. Report the output digest as an integrity record. Original-content verification requires a trusted expected digest, as provided for synthetic fixtures.

Scope exclusions include physical media and live partitions, personal data, partition-table discovery, recursive recovery, long-name reconstruction, fragmented deleted-file reconstruction, signature carving, formatted-away metadata reconstruction, NTFS, exFAT and GUI. Treat those file systems and GUI work as separately authorized features. An image with overwritten metadata may have no eligible candidates.

## Stage 02.1 scope confirmation

Retain R1–R7. The capstone describes a broader Windows recovery objective, and its submission includes third-party modules for carving, unformat, NTFS, exFAT and physical disk access. These capabilities remain research context. The first release stays limited to authorized, synthetic, regular FAT32 volume-image files and conservative deleted-root-file export. Distinguish ordinary undelete with surviving metadata from recovery after formatting. For a valid reinitialized FAT32 fixture with no eligible metadata, return a deterministic empty result and produce no export. For a damaged or unsupported volume, return a diagnostic and preserve the input. Source discovery evidence (workspace record)

## v1.0.0 requirements

Authorized 2026-11-28. This release scope supersedes the narrower historical Stage 02 proposal and related Stage 02.1 confirmation above. FAT32 Image Recovery uses independently written C++17, CMake and CTest for Windows and Linux. Git and GitHub Actions support the release workflow. The release target is v1.0.0.

| ID | Release requirement | Observable acceptance evidence |
|---|---|---|
| V1 | Accept a local regular file whose FAT32 volume begins at byte zero. Validate the opened object and expose read-only, exact bounded reads using 64-bit offsets. | Synthetic normal, truncated and sparse fixtures plus safe denials for path redirection, nonregular types and device identifiers. Input digest remains unchanged. |
| V2 | Validate the boot record, BPB, FAT32 cluster-count classification, geometry, FAT extent, active copy and chain values. | Correct metadata and chain traversal from independently described layouts. Deterministic diagnostics for unsupported geometry, bounds, inconsistent mirrors and chain faults. |
| V3 | Enumerate root and subdirectories with SFN, validated LFN and file metadata. Identify deleted short-entry candidates. | Correct names and locations, safe SFN fallback for invalid LFN sequences, bounded directory traversal and stable candidate identifiers. |
| V4 | Export eligible contiguous deleted files to a separate output directory on explicit request. | Original byte length and expected payload hash match. Occupied/conflicting clusters, ambiguous requests, short reads, aliases and existing filenames produce no completed output. |
| V5 | Scan the validated FAT32 data region for JPEG and PNG signatures at arbitrary byte offsets, including read-window boundaries. Validate structural framing before controlled contiguous export. | Fixture JPEG and PNG payloads round-trip byte for byte. A signature match alone, invalid framing/CRC, a truncated object or a negative fragmentation control yields no validated recovery. |
| V6 | Recover verifiable contiguous JPEG/PNG cases from a synthetic image whose FAT and root metadata have been reinitialized. | Metadata recovery can be empty while carving yields the expected byte range and digest. An explicitly overwritten fixture yields no verified match. |
| V7 | Offer SHA-256 input and output verification, text and UTF-8 JSON reporting, and stable errors and recovery states. | Standard vectors agree with an independent tool. JSON parses independently. Candidate eligibility, structural validation, exported bytes and expected-digest agreement remain separately observable. |
| V8 | Deliver reproducible x64 Windows and Linux builds, CTest automation and a private release pending authorization. | Toolchain versions, fixture digests, passing evidence and known limits are recorded, with CI and rights checks before release. |

Initial exclusions include FAT12/16, NTFS, exFAT, GUI, partition discovery or repair, physical media, live partitions and user data. Quick-format coverage applies to the controlled fixture model. Fragmented, ambiguous and overwritten data can defeat metadata-based recovery or carving. Structural validation and an output hash by themselves cannot establish that an export matches the original file. Every test uses synthetic data. Path, allocation and error-handling checks apply equally to both recovery paths.

## Part 04 parser acceptance notes

The byte-zero FAT32 parser supports 512, 1024, 2048 and 4096 bytes per sector, with a project cap of 32 KiB per cluster and 16 FAT copies. It reports trailing bytes separately. FAT copy comparison covers observed entries. FSInfo and backup inconsistencies are advisory warnings. Chain traversal has an explicit resource-limit result. The text `info` command provides a read-only geometry report. Linux and Windows parser runtime are awaiting verification. [Core contract](fat32-core.md)

## Part 05 directory acceptance notes

Active directories and files are listed with safe display names, file metadata and traversal status. Deleted regular entries carry candidate metadata, first-cluster FAT observations and stable IDs scoped to the validated input. Recovery eligibility and content integrity remain unknown. The pre-Part-06 checkpoint requires successful shared runtime coverage. [Directory contract](directory-analysis.md) · [Runtime checkpoint](runtime-validation.md)

## Part 06 recovery acceptance notes

Recovery requires a complete directory scan, a currently matching deleted regular entry, a safely bounded free contiguous extent and complete conflict checks. Output is exactly the declared byte length, published atomically without replacement to an existing verified directory. Output eligibility does not verify original contents. [Recovery contract](recovery-engine.md) · [Output transaction](output-security.md)

## Part 07 carving acceptance notes

The carver scans the validated FAT32 data region, validates JPEG baseline framing and PNG chunk ordering and CRC, and exports exact contiguous extents through the shared transaction. It reports source offsets and separates structural evidence from original-content integrity. Post-format acceptance uses deterministic metadata reset on regular synthetic files. [Carving contract](carving-engine.md) · [Fixture model](post-format-recovery.md)

## Part 08 integrity and reporting acceptance

Regular-file, selected-range and FAT32-volume hashes use explicit scopes. An expected digest comparison and a staged-output comparison have distinct references. Recovery and carving output records distinguish publication, CRC, structural and integrity states. Reports preserve numeric precision and support no-overwrite export. [Integrity contract](integrity-engine.md) · [Schema](report-schema.md)


## Part 10 platform scope revision (2026-12-02)

Windows x64 is the primary v1.0.0 platform. Linux x86-64 is experimental. The preceding dual-platform requirements are retained as historical planning evidence; Linux runtime validation is not by itself a blocker to a Windows-only stable release. The Windows runtime, security, packaging, CI and license gates in [release-readiness.md](release-readiness.md) remain applicable. No unsupported recovery features are introduced.
