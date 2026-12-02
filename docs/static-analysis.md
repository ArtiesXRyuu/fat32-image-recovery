# Part 09 static analysis

Visual Studio Community 2026 18.12.1 initialized x64 MSVC 19.52.37029.0. MSBuild drove the same production targets in an isolated Release tree. The initial configuration and analysis build exited 0. The final isolated analysis rebuilt every Windows production library.

    cmake --preset windows-vs2026 -B build/part09-validation/analyze --fresh -DBUILD_TESTING=OFF
    cmake --build build/part09-validation/analyze --config Release --target fat32-recovery -- /p:RunCodeAnalysis=true /p:EnableMicrosoftCodeAnalysis=true /p:EnableClangTidyCodeAnalysis=false
    cmake --build build/part09-validation/analyze --config Release --clean-first --target fat32-recovery -- /p:RunCodeAnalysis=true /p:EnableMicrosoftCodeAnalysis=true /p:EnableClangTidyCodeAnalysis=false

Initial warnings were three C6262 excessive-stack reports, one C26829 optional length report and one C28020 CRC table indexing report. The first four clear after the bounded allocation and explicit paired optional check. The remaining C28020 is a false positive. Its constexpr loop has a 256-element array and executes a subscript only while the index is below the array size. The CRC known answer and independent PNG acceptance and corruption tests cover the implementation. No diagnostic category was suppressed.

LLVM clang-tidy 22.1.3 executed the clang-analyzer checks on 30 Windows production translation units. Initial Ninja database generation reached MSVC C1902 on the local toolchain/path combination. The direct compiler argument invocation worked with the x64 environment:

    clang-tidy --quiet "-checks=-*,clang-analyzer-*" <translation-unit> -- --driver-mode=cl /std:c++17 /EHsc /permissive- /utf-8 /Iinclude /DFAT32_RECOVERY_VERSION=\"0.1.0-dev\"

It produced five uninitialized-value or undefined-return diagnostics. This group follows dereferences of optional results from the bounded endian reader. In FAT table code the four-byte array admits the four-byte read at zero. BPB helpers use 512-byte arrays with fixed field offsets. FSInfo reads are at fixed offsets no greater than 508 in a 512-byte array. LFN passes a populated 32-byte slot and all 13 fixed offsets are at most 30 for a 2-byte read. These findings were classified as false positives from the optional/value modeling. The underlying traces are retained with the build evidence. Linux native translation units were source-reviewed and excluded from the Windows toolchain analysis. No cppcheck or stand-alone Clang compiler was found.

Normal warning flags remain MSVC /W4 /permissive- /utf-8 and GNU/Clang -Wall -Wextra -Wpedantic. Address, bounds, conversion and lifetime checks were performed using isolated tools instead of changing all warning policies for existing callers. [Audit and corrections](security-audit.md)
