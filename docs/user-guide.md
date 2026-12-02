# Windows user guide

## Build

Use Windows x64, Visual Studio 2026 with C++ desktop tools, CMake 4.2+ and Python 3.8+ for synthetic tests. In an x64 developer PowerShell or command prompt, from the repository root:

```powershell
cmake --preset windows-vs2026
cmake --build --preset windows-debug
cmake --build --preset windows-release
ctest --preset windows-debug --output-on-failure
ctest --preset windows-release --output-on-failure
$exe = (Resolve-Path '.\build\windows-vs2026\Release\fat32-recovery.exe').Path
& $exe --help
& $exe --version
```

## Reproducible synthetic demonstration

The checked-in Python fixture generators construct controlled FAT32 images in the build tree and independently compare output bytes and SHA-256. The test cases remove temporary fixtures when they finish. Run from the root:

```powershell
ctest --preset windows-release -R '^(recovery.successful|carving.quick_format|integrity.outputs|integrity.metadata)$' -V --output-on-failure
```

The tests display actual recovery/hash evidence in their output; see [Part 09 evidence](part-09-report.md) for historical results. Do not interpret a skip as a pass.

## Interactive use

Use a caller-owned, resident regular FAT32 volume image beginning at byte zero. The example assumes an existing sample.img in the current working directory. Create new trusted output directories:

```powershell
New-Item -ItemType Directory recovered, reports
& $exe info sample.img
& $exe list sample.img
& $exe deleted sample.img
# Replace this placeholder with an actual ID emitted by deleted.
& $exe recover sample.img --id CANDIDATE_ID --output recovered
& $exe carve sample.img --type all --output recovered
& $exe report sample.img --format json --output reports
& $exe report sample.img --format text --hash-volume
# Use an actual recovered filename and a trusted reference digest.
& $exe verify recovered.bin --expected-sha256 DIGEST
```

Use --type jpeg or --type png separately; --hash-image includes trailing bytes and --hash-volume excludes them. For byte-range hashing, supply both --offset and --length. Output directories must exist; names are generated safely, and collisions fail without replacing files. JSON mode uses stdout for one JSON document and stderr for diagnostics on valid requests. Exit codes: 0 completed; 1 operation failure; 2 usage/digest syntax error; 3 incomplete/resource limit; 4 SHA-256 mismatch.

## Candidate archive and runtime

A Windows candidate archive is prepared by CI only after the test gate; an actual successful run is required before claiming availability. Inspect its SHA256SUMS.txt and runtime dependency report. If the executable requires MSVC runtime libraries, obtain the appropriate x64 Microsoft Visual C++ Redistributable from Microsoft's official [runtime download page](https://learn.microsoft.com/en-us/cpp/windows/latest-supported-vc-redist). An unsigned executable may be blocked by trust policies; do not disable security protections. No stable release is currently claimed.

## Limitations

Contiguous recovery and carving cannot establish original bytes without trusted reference evidence. Only baseline JPEG/PNG structural validation is supported, not full image decoding. Unsupported features and native exceptions are recorded in [SECURITY.md](../SECURITY.md) and [release readiness](release-readiness.md).
