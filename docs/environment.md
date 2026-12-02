# Development environment

Inspected 2026-11-28 from the project development directory. The OS reported Windows NT build `10.0.26300.0`, x64. Tool discovery used PowerShell application lookup, standard installation locations and Visual Studio registry probes. Version commands were limited to installed utilities. Source was neither compiled nor executed.

| Tool | Observed status | Evidence |
|---|---|---|
| CMake | BLOCKED | No `cmake.exe` resolved on PATH or in the checked standard native CMake/Visual Studio locations. |
| CTest | BLOCKED | No `ctest.exe` resolved on PATH, and no CMake installation was confirmed. |
| MSVC | BLOCKED | `cl.exe` and `vswhere.exe` were unavailable on PATH. The normal Visual Studio installer location and queried SxS keys yielded no C++ toolchain. |
| GCC | BLOCKED | `gcc.exe` and `g++.exe` were unavailable on PATH. Checked standard MinGW and MSYS2 paths yielded no compiler. |
| Clang | BLOCKED | `clang.exe`, `clang++.exe` and `clang-cl.exe` were unavailable on PATH. No compiler was found at the checked LLVM path. |
| Git | PASS | Installed Git for Windows returned `2.53.0.windows.2` from `git --version`. |
| Python | PASS | The direct user-local Python executable reported `3.14.4`. The Windows `py.exe` launcher reported no installed Python, exit 112. Use the verified direct executable when local tooling requires it. |
| Ninja | BLOCKED | `ninja.exe` was unavailable on PATH. The Windows native Visual Studio generator does not require Ninja. |
| Linux environment | NOT RUN | The Windows WSL launcher is present. No installed distribution or Linux build was verified. |
| Archive reader | PASS | Windows `tar.exe --version` reported bsdtar/libarchive 3.8.9. The preserved archive was read in memory. |

The results describe the audit environment and searched locations. A compiler or CMake installation in an unrelated directory remains possible. Historical CMake cache references and Visual Studio project settings are archived metadata.

## Proposed native toolchains

- **Windows x64** uses the supported Visual Studio 2022 Build Tools 17.14 servicing line with v143, C++ workload and a supported Windows SDK. Use the CMake Visual Studio 17 2022 generator and run CTest with the selected build configuration. Require C++17 through target properties and keep compiler extensions disabled. [MSVC standard modes](https://learn.microsoft.com/en-us/cpp/build/reference/std-specify-language-standard-version) · [VS 2022 servicing](https://learn.microsoft.com/en-us/visualstudio/releases/2022/servicing-vs2022) · [CMake generator](https://cmake.org/cmake/help/v3.28/generator/Visual%20Studio%2017%202022.html)
- **Linux x86-64** uses a supported distribution with GCC/G++ 13–15 as the initial qualification range. Clang 18–21 is an additional candidate for sanitizer validation. Use a distribution-supported compiler and matching standard library. C++17 support is documented by the vendors. This project's support matrix requires actual configure, build and CTest evidence. [GCC language support](https://gcc.gnu.org/projects/cxx-status.html) · [Clang language support](https://clang.llvm.org/cxx_status.html)
- **Build tooling** uses CMake 3.21 as the declared feature floor for the selected VS generator. Prefer a maintained CMake patch release from 3.28 onward and its matching CTest. Qualify a concrete release on each platform. Make or Ninja can drive Linux builds. Python 3 is optional for fixture tooling and is outside the shipped application's runtime. [CMake required standard](https://cmake.org/cmake/help/v3.28/prop_tgt/CXX_STANDARD_REQUIRED.html) · [CTest](https://cmake.org/cmake/help/latest/manual/ctest.1.html)

Before Part 02 configure/build work, make a native C++ compiler, CMake and matching CTest available in an authorized environment. This part made no installations or settings changes. Record exact compiler, SDK, CMake, CTest and OS versions during the first authorized build.

## Part 01.1 readiness recheck

Checked 2026-11-28 on Windows NT build `10.0.26300.0`, x64. The inventory recheck covered the ordinary PowerShell PATH and installed-tool discovery. It included the standard Visual Studio Installer path for `vswhere.exe`, the Visual Studio instance directory, Visual Studio SxS and uninstall registration, Developer prompt shortcuts, standard Build Tools paths for `VsDevCmd.bat` and `vcvarsall.bat`, Windows Kits registration and headers, and system/user CMake install paths. No existing Visual Studio instance or developer environment initialization script was located in those checks. Nonstandard installation locations remain unverified.

| Tool or check | Result | Observed evidence |
|---|---|---|
| MSVC C++ x64/x86 Build Tools | BLOCKED | `cl.exe` and `vswhere.exe` were unavailable on PATH. No installer helper, registered instance, or developer initialization script was located through the discovery above. |
| Windows SDK | BLOCKED | No Windows Kits registration or standard Windows 10/11 SDK include tree with a verifiable version was found. |
| MSBuild | BLOCKED | `MSBuild.exe` was unavailable on PATH and at the checked standalone and standard Visual Studio locations. |
| CMake and CTest | BLOCKED | Neither executable resolved on PATH or in the checked standard install paths. Version matching must be checked once a pair is available. |
| Compiler C++17 mode | BLOCKED | No compiler instance was available to probe or compile with. |
| Git for Windows | PASS | `& '<git-install>/cmd/git.exe' --version` exited 0 and printed `git version 2.53.0.windows.2`. |
| Python | PASS | `& '%LOCALAPPDATA%/Python/bin/python.exe' --version` exited 0 and printed `Python 3.14.4`. The separate `py.exe --version` exited 112 and printed `No installed Python found!`. |

### Isolated smoke test

| Step | Result | Execution record |
|---|---|---|
| CMake configure | BLOCKED | No CMake or verified generator/compiler. No command, exit code or output. |
| C++17 compile | BLOCKED | No verified compiler or configured test build. No command, exit code or output. |
| Test program execution | BLOCKED | No compiled test program. No command, exit code or output. |
| CTest | BLOCKED | No CTest or configured test. No command, exit code or output. |

The smoke-test directory and sources were not created. A temporary directory used only for the backup archive restore was removed after verification. The recheck used no software installation, persistent environment changes, or elevated command. See the Part 01.1 acceptance record (workspace record).

## Part 01.1 installed toolchain verification

Verified 2026-11-29 from a temporary project under the authorized development directory. This result supersedes the prior Windows tool-availability findings.

| Item | Result | Observed evidence |
|---|---|---|
| Visual Studio Community 2026 | PASS | Installed under `<visual-studio-install>`. `vswhere.exe -all -products "*" -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -format json` returned exit 0 and identified the complete, launchable 18.12.1 installation. |
| Developer environment | PASS | `call "<visual-studio-install>/Common7/Tools/VsDevCmd.bat" -arch=amd64 -host_arch=amd64` exited 0. Host and target both reported x64. |
| MSVC x64 | PASS | `where cl.exe` resolved the Hostx64/x64 compiler. CMake identified MSVC `19.52.37029.0`. Developer environment package version was `14.52.37025` and generated project toolset `v145`. |
| Windows SDK | PASS | Developer environment and CMake selected `10.0.26100.0`. `Windows.h` and x64 `kernel32.lib` were present. |
| MSBuild | PASS | `MSBuild -nologo -version` returned exit 0 and `18.12.3.55912` from the VS amd64 tooling. |
| CMake and CTest | PASS | `cmake --version` and `ctest --version` both exited 0 and reported `4.3.1-msvc1` from the same bundled installation. CTest discovered the generated test. |

### C++17 smoke test execution

The temporary target required C++17 with extensions disabled. The source used structured bindings, `if constexpr`, and `std::optional`, and asserted `_MSVC_LANG == 201703L` at compile time. The generated Visual Studio project recorded `stdcpp17`. CTest was registered to require the success line `C++17 smoke OK: 42`.

| Command | Exit and status | Observed output |
|---|---|---|
| `cmake -S . -B build -G "Visual Studio 18 2026" -A x64` | 0 · PASS | ABI detection succeeded; configure and generation completed. |
| `cmake --build build --config Release` | 0 · PASS | MSBuild compiled and linked `build/Release/cpp17_smoke.exe` (12,288 bytes). |
| `build\Release\cpp17_smoke.exe` | BLOCKED | Windows reported that Device Guard policy blocked the executable. The enclosing shell invocation returned 4551 and the batch diagnostic printed `Program exit=1073751882`. Both describe a launch failure. The program emitted no output and produced no application exit code. |
| `ctest --test-dir build -C Release --output-on-failure` | 8 · FAIL | In a separate invocation of the same bundled CTest executable, one test was discovered, zero passed and `cpp17_smoke` was reported as `Not Run (BAD_COMMAND)` with `Process not started`. |

The direct launch message identifies the immediate execution blocker. Access to the Code Integrity Operational log was denied, so the exact policy rule and event were not independently identified. Use an authorized Windows development environment whose application-control policy permits the test binary, or have the policy owner review the block, then rerun executable and CTest verification. The temporary program, build tree and script were removed. [Microsoft App Control troubleshooting](https://learn.microsoft.com/en-us/windows/security/application-security/application-control/app-control-for-business/operations/appcontrol-debugging-and-troubleshooting)

## Part 02 native Windows build

Verified 2026-11-29. `VsDevCmd.bat -arch=amd64 -host_arch=amd64` initialized the installed Visual Studio Community 2026 18.12.1 environment with exit 0. CMake selected MSVC 19.52.37029.0, v145, and Windows SDK 10.0.26100.0. The installed MSBuild and CMake/CTest are described in the Part 01.1 entry above. The Part 02 presets configured successfully and built Debug and Release with exit 0.

CMake 3.21 is the portable project floor for conditional schema 3 presets. CMake 4.2 or newer is required specifically for the Visual Studio 18 2026 preset. Device Guard blocked both executable launches. The two CTest commands exited 8 after the wrapper failed to start the CLI in seven cases per configuration. No native Linux build ran. See the [executed commands, exit codes and test outcomes](part-02-report.md#commands-and-results).

## Part 03 Windows build and test environment

On 2026-11-29 the existing x64 Visual Studio developer environment configured and built the new reader and tests in Debug and Release with no new warnings. CTest listed 12 cases in both configurations. It attempted the new regular reader case in Debug and returned 8 because the child process did not start. Direct invocation of the reader test confirmed the Device Guard restriction with CMD exit 4551. Further blocked launches were not repeated. WSL reported that it was not installed. Linux was **NOT RUN**. [Commands and exit codes](part-03-report.md#windows-builds-and-ctest)

## Part 04 build and runtime

Windows Visual Studio 2026 x64 configured and built Debug and Release with exit 0. CTest discovered 16 cases per configuration. Python 3.14 generated the independent fixture corpus. Launch of the compiled parser test returned WinError 4551 from Windows application control. Linux was not available locally. See the [Part 04 commands and portable Linux sequence](part-04-report.md#verification).

## Part 05 build and runtime

Visual Studio Community 2026 18.12.1 x64 initialized successfully on 2026-11-29. Windows SDK 10.0.26100.0, the v145 toolset, CMake/CTest 4.3.1-msvc1 and Python 3.14.4 were used. Configure and final Debug and Release builds exited 0 and emitted no warnings. CTest registered 20 cases per configuration. The Python fixture cases and Debug arithmetic test passed. The new directory test process executed but the existing reader returned native error 87 before parsing. Other launched suites still showed process-start failures. WSL was unavailable and Linux was **NOT RUN**. [Windows commands and exits](part-05-report.md#windows-verification) · [Linux runtime checkpoint](runtime-validation.md)

## Part 05.1 Windows and Linux verification

Visual Studio Community 2026 18.12.1 x64 initialized successfully on 2026-11-30. Clean configure identified MSVC 19.52.37029.0 (v145), SDK 10.0.26100.0, MSBuild 18.12.3.55912, CMake/CTest 4.3.1-msvc1 and Python 3.14.4. Direct CLI startup worked in Debug and Release. Both runtime configurations passed the runnable suite after the Windows reader fix. WSL was unavailable and Linux was **NOT RUN**. The isolated MSVC AddressSanitizer checks are documented with their own commands and scope. [Part 05.1 environment evidence](part-05.1-report.md)

## Part 06 validation environment

The native Windows x64 Visual Studio Community 2026 environment was used for the existing Debug and Release presets and a separate MSVC AddressSanitizer configuration. No Windows policy changes or installations were performed. WSL was unavailable. The previously verified independent Linux baseline applies to Parts 02–05. The Part 06 portable package supports a separate fresh Linux run. [Part 06 commands and results](part-06-report.md)

## Part 07 verification environment

The installed Windows x64 Visual Studio 2026 environment was used with the existing Debug and Release presets and an isolated MSVC AddressSanitizer build. Python generates all synthetic fixtures. Windows System.Drawing was used separately to decode known fixture pixels and is not a build or test dependency. WSL was unavailable. Linux Parts 06–07 runtime remains pending. [Commands and evidence](part-07-report.md)

## Part 08 validation environment

Part 08 used the existing x64 Visual Studio 2026 Windows Debug/Release presets and a separate MSVC AddressSanitizer configuration. Python supplies independent test oracles and fixture generation. Production hashing and serialization use C++17 and require no additional dependencies. WSL was unavailable. [Build and runtime evidence](part-08-report.md)


## Part 09 verification environment

Windows x64 verification uses the existing Visual Studio 2026 developer environment. The production toolchain and optional static analysis, AddressSanitizer and coverage observations are recorded under the [Part 09 report](part-09-report.md). WSL returned exit 1 and current Linux did not run.
