# Part 02 build system and application skeleton

Reviewed 2026-11-29. **IMPLEMENTED — RUNTIME VERIFICATION PENDING.** Windows configure and both C++17 builds passed. Windows blocked the application launches. Part 03 has not started.

## Part 01 closure

The user confirmed that a backup exists and authorized Part 02. Part 01 is **ACCEPTED WITH EXCEPTIONS**. Backup status is **USER CONFIRMED — NOT INDEPENDENTLY VERIFIED**. The earlier 24-of-308 OneDrive candidate audit remains a historical finding. Windows runtime verification is the other exception. The user reports a Windows Security screenshot showing Smart App Control enabled. The observed Windows message names Device Guard and does not establish the exact policy. Part 01 record (workspace record)

## Delivered structure and build decisions

| Path | Role |
|---|---|
| `CMakeLists.txt` and `CMakePresets.json` | Define the CLI library, executable, compiler settings, optional tests and Windows/Linux out-of-source presets. |
| `include/fat32_recovery/cli.hpp` | Declares the CLI entry interface with separate output and error streams. |
| `src/main.cpp` and `src/cli/cli.cpp` | Provide the process entry point and argument handling. |
| `tests/CMakeLists.txt` and `tests/cli_smoke.cmake` | Register seven executable-level CTest scenarios and assert exit code, stdout and stderr. |
| `.gitignore` | Adds exclusion for user-local CMake presets. Existing rules cover build outputs. |
| `README.md`, `ROADMAP.md`, and the architecture, environment, test, Part 01, Part 02 and provenance documents | Record the interface, evidence, source boundaries and stage status. |

CMake owns the version `0.1.0-dev` and passes it to the CLI library and tests. The C++ targets require C++17 with extensions disabled. MSVC uses `/W4 /permissive- /utf-8`; GCC and Clang use `-Wall -Wextra -Wpedantic`. The project uses CMake 3.21 as the shared preset schema 3 floor; the Windows Visual Studio 18 2026 generator requires CMake 4.2 or newer. The presets use the project-relative build tree. The generated Visual Studio targets contain exactly `src/main.cpp` and `src/cli/cli.cpp` as application translation units. [CMake preset schema 3](https://cmake.org/cmake/help/v3.21/manual/cmake-presets.7.html) · [Visual Studio 2026 generator](https://cmake.org/cmake/help/latest/generator/Visual%20Studio%2018%202026.html)

The CLI provides `--help` and `--version`. Source-level behavior is exit 0 and stdout for those options, and exit 2 with a diagnostic on stderr for other invocations. The entry point delegates to a dedicated CLI module so later commands can be added without changing process setup. No image processing, disk I/O or recovery implementation was added.

## Commands and results

Each Windows command ran with normal privileges from the development directory. The x64 environment was initialized with `call "<visual-studio-install>\Common7\Tools\VsDevCmd.bat" -arch=amd64 -host_arch=amd64`, exit 0. The tools were MSVC 19.52.37029.0 (v145), Windows SDK 10.0.26100.0, MSBuild 18.12.3 and bundled CMake/CTest 4.3.1-msvc1. CMake identified MSVC and successfully detected its ABI. Generated projects confirmed `stdcpp17` and `/utf-8`.

| Command | Observed exit | Result |
|---|---:|---|
| `cmake --preset windows-vs2026` | 0 | PASS. Configured and generated the x64 build. |
| `cmake --build --preset windows-debug` | 0 | PASS. Produced the 61,440-byte Debug executable. |
| `cmake --build --preset windows-release` | 0 | PASS. Produced the 13,824-byte Release executable. |
| `build\windows-vs2026\Debug\fat32-recovery.exe --help` | 1073751882 (CMD) | BLOCKED. Device Guard denied process launch. |
| `build\windows-vs2026\Release\fat32-recovery.exe --version` | 1073751882 (CMD) | BLOCKED. Device Guard denied process launch. |
| `ctest --preset windows-debug` | 8 | 0 of 7 passed. CTest recorded seven harness failures caused by blocked CLI execution. |
| `ctest --preset windows-release` | 8 | 0 of 7 passed, same launch failure. |

Direct launch output contained `was blocked by your organization's Device Guard policy`. No application exit, stdout or stderr was observed. The CMake test wrapper returned `CLI did not return a process exit code (unknown error)` in all 14 attempts. The CTest command runs failed. Application behavior in each scenario is **BLOCKED** by the executable launch restriction. The most recent local CTest log is at `build/windows-vs2026/Testing/Temporary/LastTest.log`. The build directory is ignored. No security settings or GitHub state were changed.

| Scenario | Expected CLI behavior | Windows Debug and Release |
|---|---|---|
| Help | Exit 0, exact usage on stdout, empty stderr | BLOCKED |
| Version | Exit 0, exact development version on stdout, empty stderr | BLOCKED |
| Invalid option | Exit 2, invalid argument on stderr, empty stdout | BLOCKED |
| Unknown command | Exit 2, unknown command on stderr, empty stdout | BLOCKED |
| Missing command | Exit 2, missing command on stderr, empty stdout | BLOCKED |
| Extra argument | Exit 2, expected exactly one argument on stderr, empty stdout | BLOCKED |
| Conflicting options | Exit 2, expected exactly one argument on stderr, empty stdout | BLOCKED |

Linux build and runtime are **NOT RUN**. Local `wsl.exe --list --quiet` exited 1 and reported that WSL is not installed. Verify the Linux presets later on an authorized Linux environment. Runtime verification can be performed on an authorized Windows environment whose policy permits locally built applications, or in a separately authorized Linux or GitHub Actions environment. A Linux run provides Linux evidence while Windows runtime remains unverified.

## Preservation and gate

Original inventory verification was executed before and after work. The Stage 02.1 baseline matched all 308 files, 36 subdirectories and 72,562,597 bytes by relative path, size and SHA-256. The preserved 4,450-byte `src/proje_2.cpp` matched SHA-256 `4FAFDA2408C07C76C7F457509EA6AC98FB02A9F01C98DFF52F3068FFD1543739` at both checkpoints. No original file was transferred or modified. Source provenance (workspace record)

Part 03 is **NOT STARTED**. CLI behavior and Linux build qualification remain pending. Any decision to begin Part 03 with those open items requires separate authorization.

## Part 05.1 runtime follow-up

Windows x64 Debug and Release ran `--help`, `--version` and the seven registered CLI smoke scenarios successfully. The previously observed start restriction did not appear in these runs. Linux remains **NOT RUN**. [Current results](part-05.1-report.md)
