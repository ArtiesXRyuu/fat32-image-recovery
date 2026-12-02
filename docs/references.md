# Technical references

Consulted 2026-11-28. These sources inform the prospective design. The project includes no external source code from these references.

| Reference | Decision informed |
|---|---|
| [Microsoft FAT on-disk specification, version 1.03, archived copy](https://www.pcjs.org/documents/papers/microsoft/MS_FAT_OVERVIEW_103-2000-12-06.pdf) | Decode the BPB and little-endian fields, derive FAT type from cluster count, honor FAT selection and mask and classify FAT entries. Use directory name markers and attributes according to the on-disk spec. |
| [Microsoft C++ input stream documentation](https://learn.microsoft.com/cpp/standard-library/basic-istream-class) | Check absolute seeks, stream state and unformatted byte counts. Keep a short read distinct from a successful exact read. |
| [Microsoft language standard options](https://learn.microsoft.com/en-us/cpp/build/reference/std-specify-language-standard-version), [GCC C++ standards support](https://gcc.gnu.org/projects/cxx-status.html) | Target C++17 on Windows and Linux. The archived project's toolset selection alone supplies no verified compiler configuration. Pin supported toolchain versions after a real build matrix is available. |
| [CMake required standard](https://cmake.org/cmake/help/latest/prop_tgt/CXX_STANDARD_REQUIRED.html), [Visual Studio 2022 generator](https://cmake.org/cmake/help/latest/generator/Visual%20Studio%2017%202022.html), [CTest](https://cmake.org/cmake/help/latest/manual/ctest.1.html) | Require C++17 without standard fallback. Use 3.21 as the proposed minimum for this Windows generator and CTest for portable evidence. |
| [dosfstools mkfs.fat source](https://github.com/dosfstools/dosfstools/blob/master/src/mkfs.fat.c), [release history](https://github.com/dosfstools/dosfstools/releases) | Cross-check a valid synthetic fixture with a pinned formatter version and deterministic options. Keep the formatting tool separate from runtime dependencies. |
| [NIST Secure Hash Standard](https://csrc.nist.gov/pubs/fips/180-4/upd1/final) | Record SHA-256 for aggregate inputs and exact outputs. A digest of an inferred extent verifies the copied bytes against a known expectation when one exists. |
| [libarchive bsdtar manual](https://github.com/libarchive/libarchive/blob/master/tar/bsdtar.1) | Review file type and path metadata before selecting specific entries. Read selected members through stdout to avoid restoring archive-controlled paths. |

## Part 01 research and decisions

All entries below were consulted 2026-11-28. Reference documentation was used for research and comparison. The project adopts no TestDisk or PhotoRec source code or binaries.

| Topic and locator | Decision rationale |
|---|---|
| Microsoft FAT on-disk format v1.03, BPB and boot sector, FAT type determination, FAT data structure and FAT Directory Structure/LFN sections | Classify by the computed data-cluster count, not type labels. Derive region boundaries and FAT selection from validated fields. Decode FAT32 entries with the low-28-bit mask and check reserved, bad and terminal values. Validate LFN ordinal/checksum, adjacency and encoding before using it. Read the first-name-byte markers before interpreting entries. [Microsoft-authored FAT specification archive](https://www.pcjs.org/documents/papers/microsoft/MS_FAT_OVERVIEW_103-2000-12-06.pdf) |
| TestDisk 7.2 guide §8.1, FAT undelete | A deleted FAT entry may identify the start cluster even when allocation entries have been cleared. Surviving data can be exported separately when eligible. Independently require range and allocation checks and describe contiguous extents as inferences. [CGSecurity TestDisk guide](https://www.cgsecurity.org/testdisk_doc/undelete_fat.html) |
| PhotoRec 7.2 guide §11 and PhotoRec overview | Signature-based recovery can scan independently of former file metadata after damage or reformatting. Output names and directories may be lost. Fragmentation, overwritten bytes and signature collisions constrain results. Use structured validation for JPEG/PNG and test expected bytes under controlled conditions. [CGSecurity recovery guide](https://www.cgsecurity.org/testdisk_doc/photorec.html) · [PhotoRec project](https://www.cgsecurity.org/wiki/_PhotoRec) |
| TestDisk and PhotoRec licenses, upstream project descriptions and COPYING | The upstream projects describe GPL v2 or later distribution terms. Their source and binaries stay out of the independent implementation. The new application license and rights to any eligible historical file remain subject to user decision and release review. [TestDisk project](https://www.cgsecurity.org/wiki/TestDisk) · [Upstream COPYING](https://github.com/cgsecurity/testdisk/blob/master/COPYING) |
| Microsoft format documentation, Parameters /Q and Remarks | Quick format reinitializes metadata and avoids a sector-by-sector scan in the documented Windows operation. Model reinitialization and surviving byte ranges in synthetic regular files. Avoid claiming behavior of every formatter or storage device. [Microsoft format documentation](https://learn.microsoft.com/en-us/windows-server/administration/windows-commands/format) |
| ITU-T T.81 (09/92), Annex B and Table B.1 | Track JPEG marker classes, segment lengths, stuffing, restart markers and scan transitions. Stop at the validated EOI. Do not classify arbitrary start/end markers as sufficient or require a JFIF marker for every valid JPEG. [ITU recommendation](https://www.itu.int/rec/T-REC-T.81-199209-I/en) · [T.81 Annex B text](https://www.w3.org/Graphics/JPEG/itu-t81.pdf) |
| W3C PNG Third Edition, Recommendation 24 June 2025, datastream structure, chunk layout/order and CRC | Require the signature, legal IHDR/data/end sequence and exact chunk lengths. Check CRC over the chunk type and data and end at the validated IEND. Reject truncation and unsupported critical chunks. Structural evidence remains separate from original byte identity. [W3C PNG specification](https://www.w3.org/TR/2025/REC-png-3-20250624/) |
| ISO C++ Core Guidelines ES.103 and native I/O documentation | Prevent overflow with checked arithmetic and prevalidate bounds. Keep the reader on a single validated handle, handle partial reads, use exclusive creation and prevent path redirects and output replacement. [C++ Core Guidelines](https://isocpp.github.io/CppCoreGuidelines/CppCoreGuidelines#es103-dont-overflow) · [Win32 CreateFileW](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-createfilew) · [Win32 offset positioning](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-setfilepointerex) · [Linux open](https://man7.org/linux/man-pages/man2/open.2.html) · [Linux pread](https://man7.org/linux/man-pages/man2/pread.2.html) |
| NIST FIPS 180-4 August 2015, §5 preprocessing and §6.2 SHA-256 | Use incremental SHA-256 for reproducible byte comparisons. Test multiple chunk boundaries and published vectors, and cross-check with independent utilities. An output digest establishes equality only against a trusted expected digest. [NIST Secure Hash Standard](https://csrc.nist.gov/pubs/fips/180-4/upd1/final) |
| IETF RFC 8259, §§6–8 | Encode interoperable UTF-8 JSON with correct escaping. Represent exact 64-bit offsets and lengths as decimal strings in the initial report schema. [RFC 8259](https://www.rfc-editor.org/rfc/rfc8259.html) |
| CMake 3.21 VS generator, CXX_STANDARD_REQUIRED and CTest reference | Use explicit C++17 on both toolchains and require the mode so it cannot fall back. Register and reproduce tests through CTest. Keep Windows and Linux configuration differences at the build and file-adapter boundaries. [VS generator](https://cmake.org/cmake/help/v3.28/generator/Visual%20Studio%2017%202022.html) · [Required standard](https://cmake.org/cmake/help/v3.28/prop_tgt/CXX_STANDARD_REQUIRED.html) · [CTest](https://cmake.org/cmake/help/latest/manual/ctest.1.html) |
| MSVC /std and lifecycle, GCC and Clang compatibility tables, GitHub Actions matrix | Qualify a serviced VS 2022 toolchain and distribution-supported GCC. Use Clang as an optional sanitizer target. Pin CI inputs and record exact observed versions before publishing platform support. [MSVC language mode](https://learn.microsoft.com/en-us/cpp/build/reference/std-specify-language-standard-version) · [VS servicing](https://learn.microsoft.com/en-us/visualstudio/releases/2022/servicing-vs2022) · [GCC](https://gcc.gnu.org/projects/cxx-status.html) · [Clang](https://clang.llvm.org/cxx_status.html) · [GitHub Actions matrix](https://docs.github.com/en/actions/how-tos/write-workflows/choose-what-workflows-do/run-job-variations) |

## Part 04 FAT32 parser references

Reviewed 2026-11-29. The Microsoft Extensible Firmware Initiative FAT32 File System Specification, version 1.03, dated 2000-12-06, is the primary reference.

| Section | Implementation decision |
|---|---|
| Boot Sector and BPB, printed pages 9–13 | Decode fixed fields and validate the boot signature at offsets 510–511. Read the extended label fields with signature 0x29. Use ExtFlags bit 7 for mirror mode and low bits for the active index only in nonmirrored mode. |
| FAT Type Determination, printed pages 14–15 | Calculate clusters from first data sector and sectors per cluster. Apply FAT12 and FAT16 thresholds 4,085 and 65,525. The maximum data cluster equals count plus one. |
| FAT Data Structure and reserved entries, printed pages 16–19 | Use the low 28 bits and recognize free, bad and EOC values and reserved table headers. Keep ordinary cluster indices below the marker range as a conservative project rule. Compare only entries actually read. |
| FAT32 FSInfo Sector Structure and Backup Boot Sector, printed pages 21–22 | Validate three FSInfo signatures and represent unknown hints explicitly. Compare the first declared backup boot sector with the primary BPB. Treat auxiliary data as advisory. |

[Microsoft FAT32 v1.03 specification, archived publisher document](https://www.pcjs.org/documents/papers/microsoft/MS_FAT_OVERVIEW_103-2000-12-06.pdf) · [Microsoft exFAT boot structure](https://learn.microsoft.com/en-us/windows/win32/fileio/exfat-specification)

## Part 05 FAT directory references

| Section | Implementation decision |
| --- | --- |
| FAT Directory Structure, printed pages 22–25 | Use 32-byte slots and the root cluster from the BPB. Check attributes, SFN padding, special first-byte markers, directory cluster words, file size and FAT date/time fields. The logical end marker stops enumeration. |
| FAT Long Directory Entries and Validating the Contents of a Directory, printed pages 25–30 | Require descending LFN ordinals and structurally valid slots. Check the SFN checksum, UTF-16LE, and terminator and padding. Reject malformed associations and fall back to SFN. |
| FAT specification timestamp fields and Linux FAT behavior | Interpret the 0–199 creation fine byte as hundredths across its two-second interval. The FAT v1.03 wording describes a tenth while Linux's implementation uses hundredths. Retain local or unknown time-zone semantics. |

[Microsoft FAT32 v1.03 specification](https://www.pcjs.org/documents/papers/microsoft/MS_FAT_OVERVIEW_103-2000-12-06.pdf) · [Linux FAT timestamp implementation](https://github.com/torvalds/linux/blob/master/fs/fat/misc.c)

## Part 05.1 Windows API references

Reviewed 2026-11-30. Microsoft documents the limited set of `CreateOptions` compatible with `FILE_DIRECTORY_FILE`, the reparse-point and offline-recall flags, and the `OBJECT_ATTRIBUTES` relative name and `OBJ_DONT_REPARSE` contract. The instrumented reproduction verified the incompatible option set on the installed system. [Microsoft NtCreateFile and CreateOptions](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ntifs/nf-ntifs-ntcreatefile) · [Microsoft OBJECT_ATTRIBUTES](https://learn.microsoft.com/en-us/windows/win32/api/ntdef/ns-ntdef-_object_attributes) · [Microsoft Win32 error codes](https://learn.microsoft.com/en-us/windows/win32/debug/system-error-codes--0-499)

Win32 handle inspection uses `FileAttributeTagInfo` and captures `GetLastError` immediately on failure. Windows CLI entry uses native wide arguments. MSVC AddressSanitizer runs use a separate build with compatible flags. [Microsoft GetFileInformationByHandleEx](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-getfileinformationbyhandleex) · [Microsoft wmain](https://learn.microsoft.com/en-us/cpp/c-language/using-wmain) · [Microsoft AddressSanitizer limitations](https://learn.microsoft.com/en-us/cpp/sanitizers/asan-known-issues)

## Part 06 allocation and secure publication

Microsoft FAT32 v1.03, printed pages 16–19 and 22–24, defines FAT chains, free entries, deleted slot markers and the recorded data length. The selected FAT and complete active chain checks provide present allocation evidence. Historical fragmentation and overwrite remain uncertain. TestDisk FAT undelete documentation was consulted for behavioral comparison. No third-party recovery source was reused. [Microsoft FAT32 specification](https://www.pcjs.org/documents/papers/microsoft/MS_FAT_OVERVIEW_103-2000-12-06.pdf) · [CGSecurity FAT undelete behavior](https://www.cgsecurity.org/testdisk_doc/undelete_fat.html)

Windows uses exclusive NtCreateFile staging and native FileRenameInformation with replacement disabled. Linux uses exclusive unnamed O_TMPFILE and descriptor-relative linkat. Both retain identity through the open staging object. Exact output length, partial-write handling and flush checks precede publication. [Microsoft NtCreateFile](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ntifs/nf-ntifs-ntcreatefile) · [Microsoft native file rename](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ntifs/ns-ntifs-_file_rename_information) · [Linux open](https://man7.org/linux/man-pages/man2/open.2.html) · [Linux linkat](https://man7.org/linux/man-pages/man2/linkat.2.html) · [Linux write](https://man7.org/linux/man-pages/man2/write.2.html)

## Part 07 format and publication references

JPEG T.81 Annex B defines marker segments, length fields, baseline frame and scan headers, Huffman tables and entropy framing. PNG Third Edition §§5 and 11 define chunk framing, CRC and critical chunk constraints. FAT32 v1.03 determines the scan bounds and current allocation context. PhotoRec documentation was consulted for behavior and fragmentation limitations. No recovery code or fixtures were copied. [JPEG T.81](https://www.w3.org/Graphics/JPEG/itu-t81.pdf) · [W3C PNG Third Edition](https://www.w3.org/TR/png/) · [Microsoft FAT32 specification](https://www.pcjs.org/documents/papers/microsoft/MS_FAT_OVERVIEW_103-2000-12-06.pdf) · [PhotoRec behavior](https://www.cgsecurity.org/testdisk_doc/photorec.html)

The existing output transaction retains native no-clobber publication. Linux uses linkable `O_TMPFILE` without `O_EXCL` and follows only the verified procfs descriptor reference for the source of `linkat`. This avoids reliance on the elevated `AT_EMPTY_PATH` form. Windows keeps the native same-directory staging-handle rename with replacement disabled. [Linux open](https://man7.org/linux/man-pages/man2/open.2.html) · [Linux linkat](https://man7.org/linux/man-pages/man2/linkat.2.html) · [Microsoft native rename](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ntifs/ns-ntifs-_file_rename_information)

## Part 08 SHA-256 and JSON references

FIPS 180-4 §§5.1.1, 5.2.1, 5.3.3 and 6.2 define padding, big-endian words, initial state and SHA-256 compression. NIST validation resources establish known-answer cases. RFC 8259 §§4, 6, 7 and 8 guide unique object names, numeric precision, escaping and interoperable UTF-8. Decimal strings represent large integers exactly. The implementation does not claim certification. [FIPS 180-4](https://csrc.nist.gov/pubs/fips/180-4/upd1/final) · [NIST known-answer resources](https://csrc.nist.gov/projects/cryptographic-algorithm-validation-program/secure-hashing) · [RFC 8259](https://www.rfc-editor.org/rfc/rfc8259)

Existing FAT32 geometry distinguishes validated volume bytes from the full regular image. Native readback uses the same protected Windows handle or Linux descriptor. No path-based replacement fallback was introduced. [Microsoft FAT32 specification](https://www.pcjs.org/documents/papers/microsoft/MS_FAT_OVERVIEW_103-2000-12-06.pdf) · [Windows read operations](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-readfile) · [Linux pread](https://man7.org/linux/man-pages/man2/pread.2.html) · [Linux no-replace linkat](https://man7.org/linux/man-pages/man2/linkat.2.html)


## Part 09 quality and security references

The FAT32, JPEG, PNG, SHA-256, JSON and native I/O decisions above continue to apply. Part 09 used the [SEI CERT C++ Coding Standard](https://wiki.sei.cmu.edu/confluence/display/cplusplus/SEI+CERT+CPP+Coding+Standard) and [MITRE CWE](https://cwe.mitre.org/) for input, lifetime, arithmetic and filesystem finding classifications. See [audit decisions](security-audit.md).

- Native analysis and the stack warning guided bounded buffers. [MSVC /analyze](https://learn.microsoft.com/en-us/cpp/build/reference/analyze-code-analysis) · [C6262](https://learn.microsoft.com/en-us/cpp/code-quality/c6262) · [Clang-Tidy](https://clang.llvm.org/extra/clang-tidy/)
- Instrumented runtime results and distinctions from coverage-guided fuzzing. [MSVC AddressSanitizer](https://learn.microsoft.com/en-us/cpp/sanitizers/asan) · [LLVM AddressSanitizer](https://clang.llvm.org/docs/AddressSanitizer.html) · [LLVM UBSan](https://clang.llvm.org/docs/UndefinedBehaviorSanitizer.html) · [LLVM libFuzzer](https://llvm.org/docs/LibFuzzer.html)
- Windows native coverage configuration and Linux pinned staging mechanisms. [Microsoft coverage settings](https://learn.microsoft.com/en-us/visualstudio/test/customizing-code-coverage-analysis) · [Linux open and openat](https://man7.org/linux/man-pages/man2/open.2.html) · [Linux linkat](https://man7.org/linux/man-pages/man2/link.2.html)


## Part 10 CI preparation references

- GitHub-hosted runner labels: https://docs.github.com/en/actions/reference/runners/github-hosted-runners
- Windows Visual Studio 2026 runner software: https://github.com/actions/runner-images/blob/main/images/windows/Windows2025-VS2026-Readme.md
- Microsoft runtime packages: https://learn.microsoft.com/en-us/cpp/windows/latest-supported-vc-redist
