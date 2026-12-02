# FAT32 core parser

Part 04 adds the reusable C++17 `fat32_recovery_fat32` target. The public interface is `include/fat32_recovery/fat32/volume.hpp`. `Volume::open` owns a read-only `ImageReader`. Its modules decode the primary BPB, validate the volume geometry, bound data access, inspect FAT entries and auxiliary structures, and traverse cluster chains. The CLI uses the same interface for `info`.

## Boot and volume validation

The primary header is the first 512 bytes of a byte-zero volume image. The parser checks the image can supply that prefix and validates `55 AA` at byte offsets 510 and 511, regardless of logical sector size. It decodes fields through little-endian helpers and validates the boot jump shape. OEM and label text are trimmed and restricted to printable ASCII, with other bytes replaced by `?`. Volume ID, label and type text are available when the FAT32 extended signature is `0x29`. The type text is descriptive.

The BPB must supply an allowed sector size of 512, 1024, 2048 or 4096, and a legal power-of-two sectors-per-cluster value. Reserved and FAT counts and FAT size must be positive. FAT32 requires zero legacy root entry count, FAT size and total-sector fields and a positive FAT32 size and total-sector count. FAT12 and FAT16 are classified using their calculated cluster counts and excluded. An exFAT name paired with the exFAT zeroed BPB region is excluded. Version 0.0 is supported. Valid media descriptors are checked against reserved FAT[0].

The data cluster count is the floor of data sectors divided by sectors per cluster. Counts below 4,085 identify FAT12 and counts from 4,085 to 65,524 identify FAT16. FAT32 begins at 65,525. The highest data cluster number is count plus one. This project caps the largest ordinary index at `0x0FFFFFEF` so it stays below the reserved and special marker range. The project also caps cluster size at 32 KiB and FAT copies at 16. These limits yield an unsupported geometry result independently of malformed BPB checks.

Checked arithmetic places reserved sectors, all FATs and the data region within the declared size. Per-table capacity must hold count plus two entries, including FAT[0] and FAT[1]. The root cluster and cluster-to-byte translation are range checked. BPB hidden sectors are retained as metadata. Byte addresses are relative to the image's zero offset. Trailing bytes are reported and excluded from all post-validation reads. A short declared volume, a truncated FAT region or an invalid active index is rejected.

## FAT entries and chains

Each FAT read uses four bytes and checks the table and volume boundaries. The state uses the lower 28 bits. Zero indicates a free cluster. Value 1 and `0x0FFFFFF0–0x0FFFFFF6` are reserved. `0x0FFFFFF7` is bad and `0x0FFFFFF8–0x0FFFFFFF` is end of chain. Other data references must fit the validated cluster range. Reserved FAT[0] and FAT[1] have separate header validation. Clean shutdown and disk I/O bits from FAT[1] can produce warnings.

When mirrored, FAT 0 supplies the reported value. When mirroring is disabled, the low four BPB flag bits select the active table. Each queried entry is compared in the other copies using its low 28 bits. Opening inspects the two reserved entries and the root entry. There is no full FAT scan or repair. Mirrored disagreement is reported and stops traversal at an affected entry. Inactive differences are observed separately and can be normal. An I/O failure while sampling any copy is reported as a read failure.

The walker detects repeated clusters, including self-loops, and returns complete, corrupt, read failure or resource limit, plus a specific issue code. It keeps a bounded visited set and a prefix of accepted chain entries. The maximum is the smaller of the caller budget, data cluster count and 65,536 steps. The partial prefix of a failed traversal cannot be treated as a complete chain.

## Auxiliary metadata

FSInfo is read only when its location fits the reserved region. Its lead, structure and trail signatures are checked, with `0xFFFFFFFF` interpreted as unknown. The free count is checked against the data cluster count and the hint against the valid cluster IDs. These values remain advisory. Sector values 0 and `0xFFFF` for FSInfo are treated as absent.

A nonzero backup boot location must fit the reserved region and be distinct from FSInfo. The parser inspects the first backup boot prefix and compares its BPB and defined extended fields. It can report invalid, inconsistent or unreadable backup metadata. The additional sectors in the Microsoft backup record are outside this comparison. Auxiliary findings generate warnings without replacing the primary metadata.

## CLI and verification boundaries

`fat32-recovery info sample.img` displays validated geometry, label when present, auxiliary status and warnings. Exit 1 reports open or validation failure on stderr. Usage errors exit 2. The Windows CLI inherits the existing narrow-argument path encoding. Native reader handling of Cloud Files, Linux portability, and end-to-end FAT32 behavior remain subject to runtime verification. The read-only handle does not prevent concurrent modification by another process. A validated geometry and bounded comparison do not establish whole-volume consistency.

[Reference sections](references.md#part-04-fat32-parser-references) · [Part 04 test and build evidence](part-04-report.md)

## Part 05.1 Windows runtime evidence

Both Windows configurations passed the FAT32 runtime suite, including mirrored and selected FAT semantics, FSInfo and backup checks, invalid geometry, short reads and immutable-input hashes. The valid 65,537-cluster regression confirmed that hitting the 65,536-step chain cap reports a resource limit and a bounded prefix. Linux runtime remains pending. [Runtime evidence](part-05.1-report.md)
