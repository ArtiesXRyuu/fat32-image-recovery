# Report schema version 1

The root object contains string fields `schema_version` (currently "1"), `application`, `application_version`, `operation`, and a `source` object. The source contains a basename and an observed size where available. It never contains the full native path. Field order is deterministic. Consumers should select fields by key and tolerate additions. Unknown or unavailable scalar fields are null. An operation may omit entire inapplicable objects.

All positions, end-exclusive boundaries, sizes, counts and raw codes are decimal strings. This includes values greater than 2^53−1. Boolean fields are native JSON booleans. Standard numeric conversion is locale independent. These decimal strings avoid precision loss in binary64-based consumers. Field names are ASCII schema identifiers and duplicate keys are rejected.

| Operation | Applicable objects |
| --- | --- |
| `info` | `volume`, `warnings`, `integrity`, `error` |
| `list`, `deleted`, `report` | Geometry, scan state, active entries and/or deleted candidates, warnings and optional hash |
| `verify` | `integrity`, optional diagnostic note or source error |
| `recover` | Recovery candidate, method, source byte range, allocation state, output name, publication, and separate integrity objects |
| `carve` | Scan state, limits, detected candidates and separate output entries including structural status, PNG CRC, publication and integrity |

An integrity object contains `algorithm`, `scope`, `offset_bytes`, `length_bytes`, `processed_bytes`, `state`, `digest`, `expected` and `issue`. Byte-range offset and length are relative to the source regular image; exported-stream and staging offsets are relative to the output object. The recovery and carving row contains the original source offset separately. An incomplete operation never claims a completed digest. A failed publication may still contain completed staging/stream digests when the copy and comparison completed before publication failed. In this case `published` is false.

Staging comparison and original-content verification are separate. `staging_object.state=MATCH` refers to the `exported_stream` digest as expected value. `final_path_reread` and `original_content_verified` remain false. Carving `png_crc` is MATCH, MISMATCH, NOT_ESTABLISHED or NOT_APPLICABLE. A PNG CRC check is distinct from a SHA-256 check. JPEG structural validation supplies no pixel verification.

Names from FAT hold the original parser's safe display representation. The serializer validates UTF-8 before emitting it. Invalid input bytes are represented by U+FFFD replacements. It escapes quotes, backslashes, C0 and C1 controls, and selected invisible, line-separator and bidirectional control characters. Text uses the same string protection. A name is a display field and does not authorize filesystem operations. UTF-8 output has no BOM. [RFC 8259](https://www.rfc-editor.org/rfc/rfc8259)
