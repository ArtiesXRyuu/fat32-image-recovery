# Threat model

The application accepts untrusted bytes in a supported regular image file and writes only generated names in explicitly chosen existing directories. Protected assets are the source bytes, unrelated files at the destination, the published output, the interpretation of the report, and availability of the process. The invoking user controls the chosen image, arguments and output directory. Embedded metadata, filenames, candidate offsets and purported content are attacker-controlled.

| Threat | Prevention and verification | Residual boundary |
| --- | --- | --- |
| Malformed FAT, JPEG or PNG structure, oversized length, integer wrap and out-of-bounds I/O | Checked volume geometry and ranges, bounded production Cursor, fixed-size I/O and metadata, rejection-oriented CTest fixtures and deterministic campaign. CWE-20, CWE-125, CWE-190, CWE-191, CWE-787. | Structure and CRC establish framing only. Full media decoding and original-content proof require independent evidence. |
| Loop, recursion or resource abuse | Chain, slot, depth, signature, validation byte and output ceilings. Explicit incomplete results. CWE-400. | A scan can reach a limit on valid inputs. Coverage and timing depend on the tested workload. |
| Untrusted path or terminal data | Uniform safe generated basenames, lexical block-device/path rejection, guarded directory traversal and safe report escaping. CWE-22. | Live reparse, symlink and cloud policies require additional platform evidence. Device rejection tests never open a device. |
| Concurrent mutation, substituted staging object or publication race | Stable file/directory handles, identity/snapshot and readback checks, same directory, exclusive staging, no-replace publish, fail-closed unsupported native operations. CWE-362 and CWE-367. | Another process controlling an output directory can move it. Publication uses the pinned original directory. Metadata snapshots can miss changes that leave the same observable values. |
| Lifetime bugs during error paths | RAII handle and buffer ownership, no repeated Linux close after EINTR, staged cleanup and fault injection. CWE-415 and CWE-416. | Current native sanitizer evidence is Windows only. |
| Incorrect recovery or trusted-reference claim | Independent payload comparison in tests, scoped hash status, distinguish stage stream equivalence from a trusted-reference match, visible ambiguity and incomplete states. | Fragmentation, overwrites, unknown data and structural false positives cannot be resolved by the observed allocation state or a computed digest alone. |

See [component audit](security-audit.md), [output guarantees](output-security.md), and [platform gate](release-readiness.md).
