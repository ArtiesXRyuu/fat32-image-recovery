# Dependencies and provenance

| Component | Role and distribution |
| --- | --- |
| ISO C++17 and compiler standard library | Production code. Platform compiler and its standard library supply containers, filesystem and primitives. |
| Windows SDK, ntdll and bcrypt | Windows-only handle-relative I/O and random staging names. System/toolchain components. |
| Linux C library and kernel interfaces | Linux-only openat, pread, verified procfs, O_TMPFILE, linkat and fsync. Supported host and filesystem required. |
| CMake and CTest | Generate build and run executable tests. CMake minimum 3.21. Visual Studio 18 preset requires an appropriate newer CMake release. |
| Python 3.8+ and standard library | Deterministic fixture generation, independent SHA-256/JSON checks and benchmark orchestration. Test-time dependency, no external packages. |
| MSVC analysis/ASan, LLVM clang-tidy, Microsoft CodeCoverage Console | Optional local QA tools. Normal builds require none of these modes. |

The application carries in-tree independent FAT32, JPEG/PNG structure, CRC-32, SHA-256 and reporting logic. Tests use synthetic fixtures only. Part 08 to Part 09 drift is captured by the 72-file technical baseline. There are no runtime package-manager dependencies or imported TestDisk/PhotoRec sources. Historical university source is excluded from targets, coverage and the portable package. Backup status remains USER CONFIRMED — NOT INDEPENDENTLY VERIFIED. Application MIT licensing was approved on 2026-12-02; historical redistribution permissions remain separate and are not granted. [Technical references](references.md)
