# JPEG and PNG carving engine

The independent C++17 target `fat32_recovery_carving` uses the read-only ImageReader and validated FAT32 Volume. The scan covers the data region from the BPB-derived first data byte to the declared volume end. Raw-image bypass, physical devices and partition discovery remain outside this delivery. Byte offsets are absolute in the regular image. A rolling signature window spans 64 KiB scan blocks and finds signatures at arbitrary positions. Each signature is visited once. A 4 KiB validation cursor uses only checked reads within its candidate bound and the declared volume.

Candidates record a format and offset ID, offset, exclusive end and length when established, validation status, warning and rejection reason. IDs identify detected extents in this scan. FAT context samples every touched cluster for extents of at most 64 clusters. A bad, reserved, unreadable, conflicting mirror or unsampled range is unknown. Free and allocated states describe the current FAT. Ownership by an active or deleted entry and original content origin remain unknown to this scanner.

Earlier structurally valid candidates of the selected types win overlaps. A later structurally valid nested candidate remains visible as OVERLAPPING with its extent, and is excluded from export. A rejected signature cannot suppress a valid candidate. Selecting only one format excludes other formats from overlap arbitration.

| Default limit | Value |
| --- | --- |
| Scan range | 256 MiB |
| One candidate | 16 MiB |
| Signature candidates | 1,024 |
| Total validation I/O | 128 MiB, including cached read-ahead |
| Total attempted export bytes | 128 MiB |
| Scanner window | 64 KiB |
| Validator buffers | 4 KiB cursor, up to 65,533 JPEG segment bytes or a 4 KiB PNG chunk buffer |
| Export buffers | 128 KiB shared transfer buffer and one validator |
| Retained records | At most 1,024 candidate and 1,024 output records with bounded identifiers and names |

Lower library limits are supported. Range, signature and validation exhaustion make the scan incomplete and prevent all exports. Individual size limits reject that candidate. An export budget stops the remaining batch. Existing published files stay in place. The dense 1,025-signature fixture and lowered-cap unit tests exercise these paths.

```sh
fat32-recovery carve sample.img --type jpeg --output recovered/
fat32-recovery carve sample.img --type png --output recovered/
fat32-recovery carve sample.img --type all --output recovered/
```

The destination must already exist. Names use `carved_<type>_<decimal-byte-offset>.<extension>`. A completed scan of a valid image with no supported candidates exits 0. Invalid usage exits 2, I/O, invalid volume or publication failure exits 1, and aggregate resource exhaustion exits 3. Stdout describes the scan, candidates and actual publications. Stderr reports failures. Other eligible candidates can finish after a collision. A detected source or unsafe destination change stops the batch. Every publication uses the Part 06 output transaction. [Output guarantees](output-security.md) · [JPEG](jpeg-validation.md) · [PNG](png-validation.md)

## Part 08 carving integrity

Each carving export records structural state, PNG CRC state where applicable, stream SHA-256, staging SHA-256 match and actual publication state. The batch keeps separate records for successes and failed outputs. A candidate marked MALFORMED because of a CRC mismatch has a separate MISMATCH CRC field and is excluded from publication. [Report schema](report-schema.md)
