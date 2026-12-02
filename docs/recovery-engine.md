# Contiguous deleted file recovery

The C++17 library `fat32_recovery_recovery` uses the existing directory scan and FAT32 volume APIs. Windows and Linux input is an authorized, stable, regular file containing a byte-zero FAT32 volume.

```sh
fat32-recovery deleted sample.img
candidate='paste-the-d1-token-from-deleted-here'
fat32-recovery recover sample.img --id "$candidate" --output recovered/
```

The output directory must exist and support the platform's secure staging and publication mechanism. The generated basename is `recovered_<validated-id>.bin`. Existing files remain intact. Run the commands against synthetic input when validating the application.

## Planning and conflict checks

The engine accepts the canonical ASCII `d1-` ID and scans the volume again. It requires a complete directory scan, precisely one matching deleted regular file, usable metadata, and an aligned 32-byte slot within the data region. It rereads the raw slot and compares every byte with the token encoding. The ID describes a slot and limited volume context. Separate images may share an ID, and it is not a digest of image content.

The inferred cluster count is the ceiling of the declared byte length divided by cluster size. The plan records candidate ID, entry offset, first and last clusters, cluster count, declared size, first and exclusive end byte, selected FAT and allocation observations. The candidate and active allocation checks each have a 65,536-cluster limit. A valid larger extent reports a resource limit. A consistent zero-length entry with cluster zero produces an empty output.

All required clusters must be free. Mirrored FAT disagreements, unreadable entries, reserved, bad or occupied clusters, and invalid ranges fail. When mirroring is disabled, the selected FAT determines eligibility and observed differences in inactive copies are reported. The engine does not infer allocation from FSInfo.

A separate active allocation pass follows complete FAT chains for the root, active subdirectories and active files. That pass includes the allocated directory chain beyond a logical end marker. It rejects cross-links, malformed active records that obscure ownership, and active file chains inconsistent with recorded size. The engine also rejects overlaps with the plausible contiguous claim of a second deleted candidate. These are conservative checks within the discoverable active namespace. Unreferenced allocation and historical ownership cannot be inferred exhaustively.

## Streaming and outcome

The engine checks the opened image's native identity, size and change timestamps, then reads exactly the planned byte range in chunks of at most 128 KiB. The last read excludes cluster slack. Before publication, the engine reopens the source path, compares file identity and timestamps, and repeats candidate, allocation and conflict validation. A detectable input change or failed verification stops publication.

The source must stay unchanged throughout recovery. The metadata checks can miss same-size writes, restored timestamps, provider-specific behavior or changes racing the final check. They do not establish an immutable snapshot. Fragmentation, overwritten data and cluster reuse may leave different bytes in space that the FAT now reports as free. `exported` means the engine produced the declared byte count by contiguous inference. Independent fixture digests are test evidence and the application never asserts that exported bytes represent verified original content.

The CLI exits 0 after successful publication, 1 on recovery or cleanup failure, 2 on invalid usage or noncanonical ID format, and 3 when the recovery scan is resource-limited. A syntactically valid but absent token returns 1. If a final file was published and cleanup or durability subsequently failed, stdout reports publication and stderr reports the later error. [Native output transaction](output-security.md)

## Part 07 shared transaction

Part 07 extracted the destination path resolver and source snapshot comparison for reuse. Contiguous deleted-file recovery retains its existing plan and checks. The shared streaming transaction also exports structurally validated JPEG and PNG ranges under the carving command. [Carving contract](carving-engine.md)

## Part 08 recovery integrity

The output transaction hashes accepted write bytes, independently rereads the staging handle after flush and requires a matching digest before publish. Recovery records relate both digests to the candidate range and exact output length. The staging comparison does not verify the published path or original content. [Integrity states](integrity-engine.md) · [Report schema](report-schema.md)
