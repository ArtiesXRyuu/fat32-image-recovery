# Changelog

## 1.0.0-rc.1 — release preparation

- Windows-first support policy and consolidated user, architecture and security documentation.
- Versioned release candidate and Windows CI/packaging preparation; actual run and stable release remain pending.
- No new recovery algorithm or production behavior is claimed.

## 0.1.0-dev — Parts 01–09

- Parts 01–02: source preservation, independent project foundation and CMake/CTest CLI.
- Parts 03–05: read-only native file access, checked arithmetic, FAT32 geometry/FAT traversal, directory and candidate analysis. Windows runtime compatibility fixed.
- Part 06: conservative contiguous recovery and secure no-replace output.
- Part 07: bounded baseline JPEG/PNG carving, CRC-32 and synthetic quick-format fixtures.
- Part 08: incremental SHA-256, range hashing, staging readback, JSON/text reports.
- Part 09: parser boundary fixes, bounded heap buffers, static analysis, mutation testing, coverage, benchmarks and security audit.
- Known limitations: current Linux verification and Windows native link/placeholder cases remain open. Historical test evidence is in docs/part-09-report.md.

## Stable v1.0.0

Not released. Promotion requires the documented Windows release gate and license decision.
