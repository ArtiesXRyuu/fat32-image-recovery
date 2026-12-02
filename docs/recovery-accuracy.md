# Synthetic recovery accuracy

The actual qa.accuracy test executes the existing recovery and carving fixtures through separate CLI processes. Every counted exact export is checked with independent Python byte comparison and hashlib, and immutable input digests are checked before and after. These counts describe the fixture only.

| Deleted recovery category | Eligible | Exact bytes | Independent SHA-256 matches | Additional outcome |
| --- | ---: | ---: | ---: | --- |
| Single cluster | 2 | 2 | 2 | Includes a selected-FAT case with differing inactive entries |
| Multiple clusters, including partial final clusters | 3 | 3 | 3 | Includes a transfer crossing the 128 KiB buffer boundary |
| Zero length | 1 | 1 | 1 | Published empty output matches the empty SHA-256 |
| Fragmented original | 0 | 0 | 0 | One inferred extent was exported with original content explicitly unverified |
| Overwritten original | 0 | 0 | 0 | One inferred extent was exported with original content explicitly unverified |
| Reallocation, ambiguity, corrupt/boundary/limit controls | 0 | 0 | 0 | 17 correct rejections including one incomplete directory scan, zero incorrect rejections. Stale-ID rejection is a separate additional control. |

Exact recovery rate was 6/6 for independently known eligible deleted payloads. Both unverified exports match the intended fixture bytes at the inferred locations. Their independent historical payload digests differ as designed. Neither is counted as a true original-content recovery or an eligible rejection. Outputs from the rejection group were absent, and the legitimate resource-limit case was reported as such.

For the synthetic quick-format fixture, a true positive is a published file at a known format, offset and length that equals the independent known payload byte-for-byte. A false positive is an extra or mismatching publication, and a false negative is a missing known eligible payload. Observed TP=8, FP=0, FN=0, for precision, recall and F1 each equal to 1.00 with that denominator. All eight SHA-256 checks matched. The separate corrupt/format control corpus yielded two valid control exports, 18 classified rejections including nested/overlapping, two unsupported-format controls and truncated structures, and two overwritten/fragmented regions with no detectable signature. No extra publication occurred. Dense-signature and scan-size cap tests return incomplete with no output and are accounted for separately.

A structural match and verified staging digest establish different properties. They leave decoded content and provenance uncertain without an independent original reference. [Fixture design](test-plan.md) · [Integrity semantics](integrity-engine.md)
