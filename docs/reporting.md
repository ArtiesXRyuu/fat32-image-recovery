# Structured reporting and CLI

The reusable `fat32_recovery_reporting` target maps metadata, verification, recovery and carving results to the same typed value tree for JSON and text formatting. The default `report` action opens a regular image and analyzes validated FAT32 metadata. Hashing is opt-in. The operation never initiates content recovery or carving exports.

```sh
fat32-recovery report sample.img --format json
fat32-recovery report sample.img --format text --hash-volume
fat32-recovery report sample.img --format json --hash-image
fat32-recovery report sample.img --format json --output reports/
fat32-recovery verify recovered.bin --format json
fat32-recovery verify recovered.bin --expected-sha256 "$expected_digest"
fat32-recovery verify recovered.bin --offset 64 --length 256 --format json
fat32-recovery info sample.img --format json
fat32-recovery list sample.img --format json
fat32-recovery deleted sample.img --format json
fat32-recovery recover sample.img --id "$candidate_id" --output recovered/ --format json
fat32-recovery carve sample.img --type all --output recovered/ --format json
```

Existing commands retain default text behavior. Recovery and carving text now include stream digests and staging comparison status. Supplying `--format text` selects the structured text formatter. Valid JSON requests emit a single document on stdout. Diagnostics use stderr. Invalid CLI syntax may exit before document generation.

A metadata report keeps at most 256 active and 256 deleted records. It reports observed counts, whether directory traversal completed and whether records were capped. It returns 3 when the cap makes the result partial. Report serializers have an 8 MiB limit and bounded object, array and nesting counts. The optional destination must be an existing secure directory. Publication uses fixed ASCII basenames `fat32-report.json` and `fat32-report.txt`, verifies the staged contents and rechecks source identity. The file contains the same report structure as stdout. Windows console output may use CRLF transport while the file uses LF. A failed publication is described on stdout in the requested format and as a diagnostic on stderr. A corrupt or truncated scan yields a diagnostic document and no saved report.

| Exit | Contract |
| --- | --- |
| 0 | Completed analysis, computation, matching verification or successful export |
| 1 | Invalid source/output path, I/O, detected input change or publication failure |
| 2 | Invalid usage or invalid expected digest |
| 3 | Resource limit or incomplete result due to a record limit |
| 4 | Calculated SHA-256 differs from the supplied expected digest |

[Schema and encoding](report-schema.md) · [Integrity scopes](integrity-engine.md) · [Native publication](output-security.md)
