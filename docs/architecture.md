# Current architecture

This is the current source architecture, as distinct from the historical [architecture plan](architecture-plan.md). CMake selects one native ImageReader and one output adapter. The shared C++17 libraries expose bounded analysis operations to the CLI.

| Module | Responsibility |
|---|---|
| src/cli | Arguments, command dispatch and format selection |
| src/io | Native regular-file validation and checked reads |
| src/fat32 | BPB, geometry, FAT and bounded cluster-chain access |
| src/directory | SFN/LFN, traversal and deleted candidate IDs |
| src/recovery | Contiguous extent planning, ownership checks, native output |
| src/carving | Signature scanning, JPEG/PNG structure, CRC and export |
| src/integrity | SHA-256 and expected-reference comparison |
| src/reporting | Unified report model, serialization and report publication |
| tests | Independent fixture oracles, regression and deterministic mutation |

```mermaid
flowchart TD
    A[Deleted candidate ID] --> B[Re-scan and revalidate directory record]
    B --> C[Checked contiguous extent]
    C --> D[All required FAT and ownership checks]
    D --> E[Bounded streaming to exclusive staging]
    E --> F[Flush and compare stream/staging SHA-256]
    F --> G[Recheck source and publish without replacement]
    B -->|Invalid or incomplete| X[Reject]
    D -->|Conflict| X
    F -->|Mismatch| X
```

```mermaid
flowchart TD
    A[Validated FAT32 data region] --> B[Bounded signature scanner]
    B --> C[JPEG or PNG structure validation]
    C --> D[Extent and resource checks]
    D --> E[Revalidation and transactional export]
    C -->|Malformed or unsupported| X[No export]
```

The input handle never permits writes. Native output handles point to newly created staging objects; publication checks destination and staging identity, then uses Windows native no-replace rename or experimental Linux descriptor-relative link publication. Structural validity, staged-stream equality and trusted-original digest equality are distinct evidence levels.

See [FAT32](fat32-core.md), [directory analysis](directory-analysis.md), [recovery](recovery-engine.md), [carving](carving-engine.md), [integrity](integrity-engine.md), [reporting](reporting.md) and [output security](output-security.md).
