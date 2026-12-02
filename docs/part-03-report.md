# Part 03 secure read-only image reader

Reviewed 2026-11-29. **IMPLEMENTED — RUNTIME VERIFICATION PENDING.** Windows Debug and Release built the reader and its tests. Device Guard blocked execution. Linux compilation and runtime are pending. Part 04 has not started.

## Handoff and implementation

Part 01 remains **ACCEPTED WITH EXCEPTIONS**, with backup recorded as **USER CONFIRMED — NOT INDEPENDENTLY VERIFIED**. This is a recorded preservation limitation. Part 02 remains **IMPLEMENTED — RUNTIME VERIFICATION PENDING**. The user authorized Part 03 with those items open.

The independent `fat32_recovery_io` C++17 static target contains shared path and range validation and Windows or Linux native access. `ImageReader` is move-only RAII and exposes verified size and bounded exact read into caller buffers. It checks offsets, invalid lengths, native type conversions, and short reads. Checked arithmetic and little-endian helpers are reusable by later geometry work. The CLI and its tests remain in place, and there are no new commands or disk-format features. [Reader API and security design](image-reader.md)

| Files | Purpose |
|---|---|
| `include/fat32_recovery/io/image_reader.hpp`, `src/io/image_reader.cpp`, `src/io/image_reader_native.hpp`, `src/io/image_reader_windows.cpp`, `src/io/image_reader_linux.cpp` | API, shared validation and native implementation |
| `include/fat32_recovery/util/checked_arithmetic.hpp`, `include/fat32_recovery/util/endian.hpp` | Checked arithmetic, conversions and little-endian reads |
| `tests/unit/checked_arithmetic_tests.cpp`, `tests/unit/endian_tests.cpp`, `tests/unit/image_reader_tests.cpp`, `tests/unit/image_reader_fixtures.cmake` | Compile-time numeric assertions, CTest cases and synthetic fixture workflow |
| `CMakeLists.txt`, `tests/CMakeLists.txt` | Reader target and five registered tests with existing compiler settings |
| `README.md`, `ROADMAP.md`, `docs/architecture-plan.md`, `docs/environment.md`, `docs/test-plan.md`, `docs/source-provenance.md`, `docs/image-reader.md`, `docs/part-03-report.md` | User-facing project state, evidence and technical documentation |

## Windows builds and CTest

Executed from the development directory with Visual Studio Community 2026 18.12.1, MSVC 19.52.37029.0 and SDK 10.0.26100.0. Bundled CMake and CTest were version 4.3.1-msvc1.

| Command | Exit and result |
|---|---|
| `call "<visual-studio-install>\Common7\Tools\VsDevCmd.bat" -arch=amd64 -host_arch=amd64` | 0 · PASS |
| `cmake --preset windows-vs2026` | 0 · PASS, generated x64 projects |
| `cmake --build --preset windows-debug` | 0 · PASS |
| `cmake --build --preset windows-release` | 0 · PASS |
| `ctest --preset windows-debug -N` and `ctest --preset windows-release -N` | 0 each · PASS, 12 tests registered in each configuration |
| `ctest --preset windows-debug -R "^unit\.image_reader\.regular$"` | 8 · FAIL at the harness. The reader process could not start, so its behavior is BLOCKED. |
| `cmd.exe /d /c build\windows-vs2026\tests\Debug\image_reader_tests.exe` | 4551 · BLOCKED. Windows reported that the executable was blocked by Device Guard policy. |

Configuration and both builds were repeated after final Windows no-recall and path-validation changes. Both configurations compiled and linked the reader and test binaries without new compiler warnings. The generated reader project used `stdcpp17` and `/utf-8`. The arithmetic and endian compile-time assertions passed compilation in both builds. Runtime CTest cases for arithmetic, endian, links, sparse images and the seven existing CLI scenarios were not repeated after the execution restriction was confirmed. Windows runtime verification is **BLOCKED**. No Linux native environment was available, so its build and tests are **NOT RUN**. `wsl.exe --list --quiet` returned 1 and reported that WSL is not installed.

The one CTest attempt reached its fixture script. SHA-256 matched before and after the unsuccessful process launch for the eight-byte pattern (`924592b9b103f14f833faafb67f480691f01988aa457c0061769f58cd47311bc`) and the empty image (`e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855`). This confirms the harness comparison, with no actual reader execution. The controlled truncation, symlink and sparse cases remain unverified. An authorized environment with executable launch permitted is needed to validate these properties. [Test design](test-plan.md#part-03-reader-validation)

## Source integrity and readiness

**PASS** before and after. All 308 originals, 36 subdirectories and 72,562,597 bytes matched the Stage 02.1 inventory by relative path, size and SHA-256. The 4,450-byte `src/proje_2.cpp` retained SHA-256 `4FAFDA2408C07C76C7F457509EA6AC98FB02A9F01C98DFF52F3068FFD1543739`. Generated projects excluded it. No legacy source or third-party recovery code was imported. Source record (workspace record)

Open verification includes Windows volume and Cloud Files behavior, Windows and Linux symlink rejection and native error mapping, short reads, end-to-end fixture immutability, optional sparse reads and Linux build compatibility. Part 04 is **NOT STARTED**. The reader API is implemented for the next parser stage. Runtime validation remains pending and proceeding requires separate authorization.

## Part 05.1 runtime follow-up

Windows native error 87 was reproduced and corrected in the intermediate directory open. Debug and Release passed regular-file and sparse reads, including Unicode paths, EOF and short reads. Live symbolic link rejection was **NOT RUN**, and Linux remains **NOT RUN**. [Current results](part-05.1-report.md)
