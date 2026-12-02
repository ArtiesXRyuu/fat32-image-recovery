# FAT32 directory analysis

`fat32_recovery_directory` exposes `parse_entry` and `scan` in `include/fat32_recovery/directory/analysis.hpp`. It depends on the validated FAT32 volume and its read-only image reader. Directory entry parsing, LFN reconstruction, candidate classification and traversal are separate modules. The CLI formats the resulting structured metadata.

## Directory slots and names

Each entry occupies 32 bytes. The parser reads fields at fixed offsets with the shared little-endian helpers. The first byte 0x00 ends the logical directory. A first byte of 0xE5 marks deletion. The first SFN byte 0x05 encodes a live 0xE5 byte. Attribute 0 is valid for regular files. Attribute 0x0F identifies LFN slots. Reserved attribute bits and incompatible volume-label combinations produce malformed records.

SFN components trim trailing space padding and use NT bits 0x08 and 0x10 to lowercase ASCII. Non-ASCII OEM bytes display as `\xHH` because the OEM code page is unknown. Illegal short name characters are also escaped with a warning. A leading question mark in a deleted SFN represents the unknown first character. Volume labels use all 11 name bytes. Dot entries are recognized and excluded from traversal.

LFN reconstruction checks descending ordinals, the last-entry flag, type, cluster field, checksum, terminator and padding. Sequences may cross sector and cluster boundaries in the same directory. UTF-16LE surrogate pairs decode to UTF-8. Unpaired surrogates, illegal code units and lengths above 255 UTF-16 code units cause fallback to the SFN with a warning. C1 controls, Unicode line separators and explicit direction controls are escaped. CLI fields are quoted and backslashes are escaped. Image-derived names are display strings and never become host paths.

## Metadata and traversal

Records contain the name representations, attributes, first cluster words and combined value, file size, timestamps, volume-relative entry offset, parent directory first cluster, depth, deletion and warning flags. Creation and modification use the FAT local date/time encoding. The creation fine byte adds hundredths of a second across the two-second base interval. Access stores a date only. Absent and invalid timestamps render as unknown. Malformed nonzero timestamp fields also warn. Zero-size files with cluster zero are valid. Bad file cluster references warn, and an invalid active directory cluster makes the scan incomplete.

Breadth-first traversal starts at the BPB root and reads one cluster at a time along its selected FAT chain. The 0x00 slot stops the logical directory before following a successor. A completely occupied EOC cluster is valid. In-chain FAT cycles and repeated physical clusters across directories are tracked separately. Deleted directories are recorded and their chains are excluded. An incomplete scan retains bounded partial metadata and its failure classification. Only directory clusters and relevant FAT metadata are read.

Global ceilings are depth 64 (root is depth 0), 16,384 examined slots (including marker and LFN slots), and 65,536 directory clusters. Callers may lower them. The shared Part 04 FAT walk also caps each chain at 65,536 steps. A budget exhaustion is a resource limit. Memory is bounded by one cluster buffer (up to 32 KiB), 260 UTF-16 code units of working LFN state, one pending and retained record per examined slot, and the current chain and visited-cluster sets. Each display-safe LFN needs at most 1,530 bytes with six-character escapes, and each SFN uses at most 45 bytes. These bounds also limit string storage, candidate IDs and cumulative records.

Warning bits are decimal in the CLI and can be combined.

| Bit | Meaning |
| ---: | --- |
| 1 | Invalid attributes |
| 2 | Invalid SFN |
| 4 | Unexpected NT flags |
| 8 | Invalid timestamp |
| 16 | Invalid cluster for entry type or size |
| 32 | Nonzero directory size |
| 64 | Invalid active LFN fallback |
| 128 | Volume label outside the root |

## Deleted metadata and candidate IDs

Only deleted regular entries become candidates. The first recorded cluster is range-checked and its current FAT entry sampled. A free first cluster establishes only current FAT allocation state. Contents and recoverability remain unknown. Nearby deleted LFN slots record evidence of fragments, with no proposed long name because deleted ordinals are unavailable.

The `d1-` token is a fixed-width hexadecimal encoding of declared volume bytes, data offset, cluster bytes, root cluster, volume ID presence and value, selected FAT, parent first cluster, entry offset and all 32 raw entry bytes. A physical slot is unique within a successful scan of one image. This representation uses explicit fields without hash collisions within that scan. Different images can share the same fields. Part 06 must reopen the authorized input and revalidate the volume, entry offset and matching raw metadata against the current image before use. The token grants no access or recovery authority.

## CLI contract

`fat32-recovery list sample.img` lists active regular files and subdirectories in breadth-first order. `fat32-recovery deleted sample.img` lists deleted regular candidates found in active directories. Both scan recursively by default. Exit 0 means the scan completed, 1 means image open or validation failure, corrupt traversal or read failure, 2 means invalid usage, and 3 means a resource-limited scan. Available records and summaries print to stdout, errors to stderr. Partial results carry an explicit incomplete status.

## Part 05.1 Windows runtime evidence

Both Windows configurations passed the directory engine, `list` and `deleted` tests. The fixtures exercised the attribute-zero file, LFN across clusters, a full EOC cluster, invalid LFN fallback, cycle and cross-link errors, limits and stable IDs. Immutable fixture hashes matched after the actual scans. [Runtime evidence](part-05.1-report.md)
