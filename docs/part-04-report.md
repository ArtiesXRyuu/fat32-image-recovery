# Part 04 FAT32 core parsing engine

Reviewed 2026-11-29. **IMPLEMENTED — RUNTIME VERIFICATION PENDING.** Windows x64 Debug and Release builds succeeded. Windows App Control blocked the parser test process. Linux build and runtime are pending. Part 05 has not started.

## Handoff and files

Part 01 is **ACCEPTED WITH EXCEPTIONS**, with backup **USER CONFIRMED — NOT INDEPENDENTLY VERIFIED**. Parts 02 and 03 retain their pending runtime verification status. Part 04 reuses the existing 64-bit read-only reader, its 1 MiB request limit, checked arithmetic and little-endian utilities.

| Files | Role |
|---|---|
| `include/fat32_recovery/fat32/volume.hpp`, `src/fat32/internal.hpp` | Public results and parser boundary, internal constants and functions |
| `src/fat32/boot_sector.cpp`, `src/fat32/geometry.cpp`, `src/fat32/volume.cpp` | Byte-zero boot and BPB parsing, validated geometry, cluster addresses and bounded reads |
| `src/fat32/fat_table.cpp`, `src/fat32/auxiliary.cpp` | FAT entry states, copy selection and sampled disagreement, bounded chain traversal, FSInfo and backup inspection |
| `src/cli/cli.cpp`, `src/cli/info.hpp`, `src/cli/info.cpp` | Read-only info command and terminal-safe geometry output |
| `CMakeLists.txt`, `tests/CMakeLists.txt`, `tests/cli_smoke.cmake`, `tests/fat32/core_tests.cpp`, `tests/fat32/fixtures.py` | Target integration, help expectation updated for info, parser cases and independent fixture generator |

README, roadmap, requirements, architecture, test plan, environment, references and provenance were updated. The new [core API and policy document](fat32-core.md) records validation, support limits and error handling. No directory entry parsing, file recovery, production hashing, repair or physical-device access was added. GitHub and shared governance were outside the changes.

## Verification

Used the Visual Studio Community 2026 18.12.1 x64 developer environment, MSVC 19.52.37029.0, Windows SDK 10.0.26100.0 and CMake/CTest 4.3.1-msvc1. Commands ran inside the development directory with normal privileges.

| Command | Result |
|---|---|
| `call VsDevCmd.bat -arch=amd64 -host_arch=amd64` from the installed VS tool directory | 0 · PASS |
| `cmake --preset windows-vs2026` | 0 · PASS |
| `cmake --build --preset windows-debug` | 0 · PASS |
| `cmake --build --preset windows-release` | 0 · PASS |
| `ctest --preset windows-debug -N` and `ctest --preset windows-release -N` | 0 each · PASS, 16 tests registered per configuration |
| `ctest --preset windows-debug -R "^fat32\.fixtures$" -V` | 0 · PASS, Python generated and inspected 26 synthetic files |
| `ctest --preset windows-debug -R "^fat32\.core$"` | 8 · CTest harness FAIL. Windows returned `WinError 4551` during launch, so parser behavior is BLOCKED. |

The first Debug and Release builds reported MSVC C4389 in test comparisons. Explicit unsigned expected values corrected it. The final configure and both builds passed without new compiler warnings. No further binary launches were attempted after WinError 4551. CLI info valid/invalid cases and Parts 02–03 regression runtime tests are **NOT RUN** in Part 04. The fixture-only test ran through the installed Python interpreter and did not invoke any parser. The independently generated primary image has 65,525 clusters and SHA-256 `d6b8c7a15dc0597d25557e4ce16ee01547178f7edd01b9e245f587112318f49f`. The harness checks every immutable fixture's digest before and after a completed test process. The separately named mutable copy is used solely for intentional FAT truncation. The blocked test produced no parser execution or read-only integrity result. [Scenario details](test-plan.md#part-04-fat32-core)

Linux build and runtime are **NOT RUN**. `wsl.exe --list --quiet` returned 1 and reported WSL unavailable. In an authorized Linux environment with CMake, Make, GCC or Clang and Python 3.8+, use `cmake --preset linux-debug`, `cmake --build --preset linux-debug` and `ctest --preset linux-debug` to execute Parts 02–04 together. The `linux-release` preset uses the same sequence for Release.

## Preservation and readiness

**PASS** at both checkpoints. All 308 originals, 36 subdirectories and 72,562,597 bytes matched the established manifest. The preserved 4,450-byte `src/proje_2.cpp` retained SHA-256 `4FAFDA2408C07C76C7F457509EA6AC98FB02A9F01C98DFF52F3068FFD1543739`. Generated build targets excluded it. Provenance (workspace record)

End-to-end parsing on both platforms, mirror and chain behavior, concurrent truncation, CLI output and parser-run fixture immutability remain outstanding. The reader's native path restrictions still apply. Part 05 has a parser interface for its next steps and requires separate authorization. Runtime verification of Parts 02–04 remains mandatory before Part 06.

## Part 05.1 runtime follow-up

Windows x64 Debug and Release passed the FAT32 parser and `info` scenarios with successful executable launches and unchanged immutable inputs. The hard chain-cap regression passed. Linux remains **NOT RUN**. [Current results](part-05.1-report.md)
