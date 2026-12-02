# Validation plan

All application build and test executions are **NOT RUN** in Stage 02. The archive checks and file digest comparisons are preservation checks described in source provenance (workspace record). Testing below applies to the future authorized implementation.

## Fixtures and evidence

Create deterministic, synthetic regular files in the local project test area. Use a small generator with fixed geometry and known payloads, and a separately described expected layout. Cross-check a valid image against a versioned dosfstools-generated reference where useful. Run format tooling only on a test-owned regular file and never mount the images. Keep generated images and output out of version control. Record fixture version, construction parameters, file size, image SHA-256, expected root offsets and expected payload SHA-256 in the fixture manifest. Include valid FAT32 cluster counts and separate boundary fixtures immediately below and at the classification threshold.

| Case | Fixture or check | Expected outcome |
|---|---|---|
| T01 / R1–R2 | Valid FAT32 with known BPB values, a root cluster other than 2 and multiple permitted logical sector sizes across fixtures | Exact geometry and FAT/root offsets. File SHA-256 unchanged. |
| T02 / R1–R2,R6 | Tiny file, truncated boot/FAT/data areas, invalid signature, mismatched volume size, invalid geometry, insufficient FAT capacity and a FAT16 lookalike | Deterministic error, no finalized file and unchanged input. |
| T03 / R2–R3 | Fragmented two-cluster root, attribute-zero live record, 0x00 terminator, 0xE5 deletion, LFN, volume label and directory with combined flags | Exact listing and eligible entry IDs. Stop at 0x00. Ignore LFN and labels. |
| T04 / R2–R3,R6 | Full final root cluster, cycles, free/bad/reserved/out-of-range next clusters, upper FAT bits, active FAT selection and inconsistent required mirrored entries | Traverse valid entries within bounds, mask FAT values, select the correct FAT and reject invalid chains without hanging. |
| T05 / R4–R5 | Deleted candidate with known payload spanning multiple free clusters and a partial final cluster | Byte-for-byte output of declared length, digest match, separate output and unchanged input. |
| T06 / R4–R6 | Competing/overlapping candidates, occupied extent, invalid cluster, unsupported zero-length case and extent beyond the image | Explain refusal and leave no finalized file. |
| T07 / R1,R5–R6 | Unsafe paths, output collisions and aliases, redirected input/output, simulated short read, partial write and output permissions failure | No device open in denial tests. Reject unsafe targets, protect existing files and keep input hash unchanged. Clean up any incomplete export. |
| T08 / R1,R6–R7 | Argument conflicts, missing arguments, extra positionals and unsupported layouts. Large logical offsets in a synthetic sparse file or a controlled reader double | Nonzero failures and specific diagnostics. No size narrowing over the 2 GiB boundary. |
| T09 / R7 | Clean Windows and Linux build and identical synthetic CLI scenarios | Reproducible CTest executions with matching semantic outcomes. |

Before and after each CLI scenario, compare input length and SHA-256. For successful export, compare raw bytes and SHA-256 against independently generated expected output and check return code and diagnostic record. For failure, compare output directory state and require an appropriate nonzero return. Use a bounded test timeout for chain-corruption cases. Run with read-only fixture permissions where feasible and capture supported sanitizer runs. Record dates, exact commands, working directories, versions, hashes, outcomes and redacted evidence in a future `docs/test-report.md`. Create throughput and memory benchmarks only if a performance claim is planned.

## Stage 02.1 regression additions

Apply these cases to the future authorized implementation. All application checks remain **NOT RUN**.

| Case | Fixture or fault | Expected outcome |
|---|---|---|
| T10 / R1–R4 | Valid, reinitialized FAT32 root with no surviving eligible metadata and optional synthetic JPEG-like bytes elsewhere | Geometry succeeds and candidate list is empty. Signature bytes alone do not authorize an export. Input SHA-256 stays unchanged. |
| T11 / R4–R6 | Simulated short read during export after a previous complete chunk, inspired by the separate submission's copy error | Typed read failure, nonzero exit, no finalized file and unchanged input. No stale or uninitialized bytes are emitted. |
| T12 / R2–R3 | Geometry with non-default sector size, FAT count and root cluster. A short final sector and a full root cluster in separate malformed and valid fixtures | Metadata-derived offsets replace report defaults. Malformed input fails cleanly and the full root cluster is parsed within bounds. |
| T13 / R4–R5 | Valid deleted candidate for which allocated extent, known payload and source fixture digests are independently described | Output matches declared file bytes exactly and evidence distinguishes byte validation from the contiguous-data inference. |

The earlier CTest log in the submission is generated historical material. The re-audit did not run the submitted target or use its executable as evidence. Audit evidence (workspace record)

## Part 02 CLI smoke plan

CTest runs seven process-level cases for help, version, invalid option, unknown command, missing command, extra argument and conflicting options. Every case requires the exact exit code plus expected stdout and stderr, with a timeout. A failed launch cannot satisfy a negative CLI scenario. These tests use no disk image or network and require no privileges.

Windows Debug and Release CTest commands each exited 8. Device Guard blocked the CLI so verification of all seven behaviors on both configurations is **BLOCKED**. Linux is **NOT RUN**. See the [scenario table and observed evidence](part-02-report.md#commands-and-results).

## Part 03 reader validation

| Test | Coverage |
|---|---|
| `unit.checked_arithmetic` | Addition and multiplication overflow, conversion across signed/unsigned bounds, `UINT64_MAX` ranges |
| `unit.endian` | Known 16-, 32- and 64-bit unaligned byte vectors, short buffers and invalid offsets |
| `unit.image_reader.regular` | Pattern and empty fixtures, start/middle/end offsets, EOF, oversized spans, move behavior, missing/directory inputs, prohibited path text and controlled truncation |
| `unit.image_reader.links` | File and directory links to synthetic data, with an explicit skip when links cannot be created under normal privileges |
| `unit.image_reader.sparse` | Known marker beyond 2 GiB, with a bounded allocation probe or Windows sparse flag before creating the large logical range |

CTest creates synthetic files in the project build tree and compares SHA-256 before and after reader activity. The separate truncation fixture is intentionally mutated by the test harness. Device strings are checked by the syntax-only validator. No device paths are opened. Existing CLI cases remain registered.

Windows CTest discovered all five unit cases in both configurations. The regular case's fixture hashes matched during the attempted run. Device Guard prevented the reader test process from executing, so the reader's behavior remains **BLOCKED**. Linux was **NOT RUN**. [Actual results](part-03-report.md#windows-builds-and-ctest)

## Part 04 FAT32 core

| CTest case | Coverage |
|---|---|
| `fat32.fixtures` | Independent generation and structural checks of synthetic sector layouts, signatures, image sizes and selected raw FAT entries. |
| `fat32.core` | 512/1024-byte sector layouts, FAT32 minimum, lower FAT types and exFAT rejection, BPB and image limits, FAT capacity, root and active index, trailing bytes, classification and upper-bit masking, mirror sampling, valid and noncontiguous chains, cycles, resource limits, FAT truncation, FSInfo and backup diagnostics. |
| `fat32.cli_valid`, `fat32.cli_invalid` | Geometry and warning output, control-byte sanitization, valid/invalid exit codes and correct output streams. |

The corpus includes controlled files of approximately 33 to 65 MiB per valid image. The generator checks expectations independently and uses project-local temporary build directories. The harness hashes immutable inputs before and after actual process completion. The deliberate truncation fixture is separate. Existing 12 CTest cases remain registered, with the help expectation extended for `info`.

Windows fixture generation passed. Parser runtime is **BLOCKED** and new CLI runtime cases were **NOT RUN**. Linux was **NOT RUN**. [Observed results](part-04-report.md#verification)

## Part 05 directory analysis

The 16 existing CTest cases remain registered. The CLI help expectation now includes both new commands. Three deterministic images add a populated noncontiguous directory tree, a FAT cycle and a cross-link. Python independently checks representative bytes, valid volume geometry and layout.

| CTest case | Coverage |
| --- | --- |
| `directory.fixtures` | Structural expectations for the three directory images. |
| `directory.core` | Entry types and markers, SFN case and escapes, LFN sequences and malformed fallbacks, timestamps, root and nested directory chains, cycles, cross-links, resource limits, deleted evidence and stable IDs. |
| `directory.cli_list` | Safe active-only recursive output, status, and corrupt-chain errors. |
| `directory.cli_deleted` | Candidate-only output, FAT observations, uncertainty and repeated ID stability. |

The harness compares immutable image SHA-256 before and after the child executes. Digests from an image-open failure do not establish immutability during parsing. Details of the Windows run and shared Linux gate are recorded separately. [Part 05 evidence](part-05-report.md) · [Runtime checkpoint](runtime-validation.md)

## Part 05.1 runtime and regression review

Both Windows configurations run the original 20 CTest cases. The regular reader and `fat32.cli_valid` now cover spaces and Turkish and non-ANSI characters in relative and absolute nested paths. `fat32.cli_valid` also checks the exact missing-image error. `fat32.core` exercises a valid 65,537-cluster chain against the hard 65,536-step cap. ImageReader and FAT32 tests verify the expected bytes after intentional truncation and separately compare untouched inputs. Unsupported or denied link setup is reported as skipped, and unexpected setup errors fail the test. [Observed results](part-05.1-report.md)

## Part 06 recovery validation

`recovery.successful`, `recovery.rejected`, `recovery.security`, `recovery.native_links` and `recovery.faults` extend the original 20 scenarios. The harness derives expected bytes independently and verifies bytes, lengths and SHA-256 around actual exports. It distinguishes fragmentation and overwrite mismatches from original-content claims. The transaction seam covers read, short read, partial write, failed write, flush, revalidation, publication and cleanup errors. Windows setup limitations on link fixtures are reported as skips. Linux requires regular filesystem support for sparse input and linkable `O_TMPFILE`, plus verified procfs. [Part 06 evidence](part-06-report.md)

## Part 07 carving validation

Four carving suites preserve the 25 prior registrations. `carving.quick_format` checks known JPEG and PNG lengths, offsets and SHA-256 after synthetic metadata reset. `carving.rejection` covers malformed, truncated, unsupported, embedded and corrupted controls. `carving.security` exercises collision, concurrent publication, incomplete scan and path checks. `carving.unit` checks the CRC known answer, limits, FAT observations, source change, and a deliberate truncation. The unchanged shared recovery fault suite covers partial I/O, cleanup and publication failures. [Observed results](part-07-report.md)

## Part 08 integrity and reporting coverage

Five new CTest cases preserve all 29 earlier registrations. `integrity.unit` covers SHA-256 vectors and encoding, `integrity.hashing` covers ranges and expected digests, `integrity.metadata` covers read-only and saved reports, `integrity.outputs` covers native output digests, and `integrity.links` exercises report symlink denials where fixture creation is available. The shared fault tests exercise reread errors and corrupted stage bytes. Python independently parses JSON and verifies SHA-256 and byte lengths. [Observed results](part-08-report.md)


## Part 09 comprehensive validation

The 34 previous registrations are preserved. Ten small campaign targets exercise production parsers and serializers. Whole-image mutation, measured accuracy, and hard carving cap tests are registered under qa. Run the optimized benchmark separately from ASan and coverage. [Part 09 test evidence](part-09-report.md) · [Mutation campaign](fuzzing.md) · [Benchmark method](benchmark-methodology.md)
