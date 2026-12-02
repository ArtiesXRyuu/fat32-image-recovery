# Pre-Part-06 runtime verification

Parts 02–05 share a mandatory runtime checkpoint. Run on an authorized Linux host with Bash, CMake and CTest 3.21+, Make, GCC or Clang with C++17 support, and Python 3.8+. Use a local project build directory with support for the security fixtures, symbolic links and sparse files. Only synthetic fixture files are exercised.

From the project root run:

```bash
bash scripts/verify-runtime.sh
```

The script creates fresh Debug and Release build trees under a unique `build/runtime-check.*` directory. It uses the existing Linux presets and runs the equivalent of these commands for both configurations:

```bash
cmake --preset linux-debug -B "$debug_tree" -DBUILD_TESTING=ON
cmake --build "$debug_tree"
ctest --preset linux-debug --test-dir "$debug_tree" --verbose --output-on-failure
cmake --preset linux-release -B "$release_tree" -DBUILD_TESTING=ON
cmake --build "$release_tree"
ctest --preset linux-release --test-dir "$release_tree" --verbose --output-on-failure
```

Record the compiler, CMake, CTest and Python versions, the script exit code and the logs in the project test evidence. Logs from configure, build and CTest are retained separately for each configuration. The script returns nonzero on failure, on missing tests, or when CTest reports skipped cases. Fix the cause on the authorized host and repeat the checkpoint with clean trees.

The current suite has 20 CTest scenarios per configuration. It covers help, version, invalid usage, `info`, `list`, `deleted`, checked arithmetic, endian decoding, ImageReader regular-file and security cases, FAT32 geometry and chain handling, and directory parsing and deleted entry analysis. Test harnesses compare SHA-256 for immutable synthetic inputs around actual process runs. The fixture-generation cases independently verify structure. Purpose-built mutation fixtures exercise short reads.

Part 06 requires passing shared runtime coverage in both Linux configurations and separate authorization. Successful Linux tests do not establish correctness of Windows-specific file access behavior. Windows-specific ImageReader behavior requires Windows evidence, including safe link and reparse handling. This checkpoint is a verification gate within the existing implementation sequence.

## Part 05.1 checkpoint state

Windows Debug and Release ran the shared cases successfully except live symbolic link rejection, which was unavailable in the test environment. Linux remains **NOT RUN**. From an authorized Linux checkout, run `bash scripts/verify-runtime.sh` and retain both logs. The existing 20 registered cases also include the Unicode path, truncation and hard chain-cap regressions. The checkpoint requires both configurations to pass with no skips. Run the Linux checks on a filesystem with working procfs, link creation and sparse file support. [Part 05.1 evidence](part-05.1-report.md)

## Independent baseline and Part 06 follow-up

The user supplied independent Linux x86-64 validation of the Part 05.1 package. GCC 14.2.0, CMake/CTest 3.31.6 and Python 3.13.5 were used. Debug passed 20/20 in 12.34 s and Release passed 20/20 in 14.61 s. The 57 manifest files matched before and after. The original script invocation reached its execution time limit and Release was completed through separate configure, build and CTest commands. The source package and all 40 non-document entries were independently rechecked locally before Part 06 changes. The separate evidence ZIP was unavailable. These are external results and close the shared pre-Part-06 baseline checkpoint.

Use `bash scripts/verify-runtime.sh` from an extracted Part 06 package for clean Debug and Release tests. The suite now registers 25 scenarios, including native recovery and fault cases. Use a local filesystem with live link, sparse and linkable `O_TMPFILE` support and verified `/proc/self/fd`. Record architecture and tool versions, both CTest logs and their exit codes, all skips, and optional sanitizer evidence. The previous independent Linux results do not cover Part 06. [Part 06 report](part-06-report.md)

## Part 07 validation package

For Parts 06–07 run `sha256sum -c MANIFEST.sha256` and `bash scripts/verify-runtime.sh` from an extracted Part 07 archive on an authorized Linux host. The suite now registers 29 scenarios. Run on a local filesystem with sparse, live link and linkable `O_TMPFILE` support and verified procfs. Retain both configurations' output, skip reasons and exit codes. Linux runtime remains NOT RUN for these two parts. Previously supplied Linux evidence covers Parts 02–05. [Part 07 verification evidence](part-07-report.md)

## Part 08 platform follow-up

The current suite has 34 registrations. From the extracted Part 08 package, run `sha256sum -c MANIFEST.sha256` and `bash scripts/verify-runtime.sh`. Retain Linux Debug and Release evidence for Parts 06–08, especially unprivileged `O_TMPFILE`/`linkat` publication, native staging reread, report links and integrity checks. Carry Linux AddressSanitizer and UndefinedBehaviorSanitizer to Part 09 when supported. Live Windows symlink, junction, hard-link and cloud-only behavior also remain open. [Part 08 platform results](part-08-report.md)


## Part 09 current platform gate

Use an ordinary unprivileged account on an authorized Linux host. Work from the exact extracted source package on a local filesystem with sparse files, linkable O_TMPFILE, and verified procfs. Preserve manifest and configuration identity in any result. Record Linux, architecture, filesystem, compiler, CMake, CTest and Python versions.

    sha256sum -c MANIFEST.sha256
    bash scripts/verify-runtime.sh
    cmake --preset linux-release
    cmake --build --preset linux-release --target fat32-recovery part09_benchmark
    python3 -B scripts/run-benchmarks.py --runner build/linux-release/tests/part09_benchmark --program build/linux-release/fat32-recovery --work build
    cmake --preset linux-debug -B build/linux-sanitizers -DCMAKE_CXX_FLAGS="-fsanitize=address,undefined -fno-omit-frame-pointer" -DCMAKE_EXE_LINKER_FLAGS="-fsanitize=address,undefined"
    cmake --build build/linux-sanitizers
    ASAN_OPTIONS=detect_leaks=1 UBSAN_OPTIONS=halt_on_error=1 ctest --test-dir build/linux-sanitizers --output-on-failure -V
    sha256sum -c MANIFEST.sha256

The clean CTest suites include the production parser campaigns, known-payload checks, hard carving cap, and native symlink, hard-link and no-replace output checks. Retain explicit skip markers. If GCC and gcov are available, run an additional Debug tree with compiler and linker flag `--coverage`, execute its CTest suite, and enumerate production results by source module. Exclude tests and standard-library headers from the production denominator. Report unavailable metrics as NOT RUN. [Part 09 Windows evidence](part-09-report.md)


## Current Part 10 platform policy

The primary release platform is Windows x64. Earlier Linux checkpoints are historical and the current Linux adapter remains experimental. For a Windows-only release, current Linux validation is not an independent release blocker. The Linux procedure above remains necessary before claiming validated Linux support. For repository checkouts without an archival MANIFEST.sha256, record the exact Git commit and compare the Git tree before and after testing; the archive manifest commands apply to the separately retained validation ZIPs. Consult [release readiness](release-readiness.md) for current Windows gates.
