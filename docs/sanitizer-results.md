# Part 09 sanitizer results

The isolated MSVC AddressSanitizer tree used x64 v145 RelWithDebInfo and the existing Visual Studio runtime. Configure, compile and CTest each exited 0.

    cmake --preset windows-vs2026 -B build/part09-validation/asan-final "-DCMAKE_CXX_FLAGS=/DWIN32 /D_WINDOWS /GR /EHsc /fsanitize=address" "-DCMAKE_EXE_LINKER_FLAGS_RELWITHDEBINFO=/DEBUG /INCREMENTAL:NO"
    cmake --build build/part09-validation/asan-final --config RelWithDebInfo
    ctest --test-dir build/part09-validation/asan-final -C RelWithDebInfo --output-on-failure -V

Final result was 44 PASS, 0 FAIL and 3 NOT RUN from 47 registrations in 79.96 seconds. The preceding ASan run had 41 PASS and 3 NOT RUN before the three new whole-image/accuracy/boundary registrations. There were no ASan diagnostics in the final run. The suite exercised regular and sparse images, FAT32, directory/LFN parsing, recovery conflict and transaction fault cases, JPEG and PNG, SHA-256, JSON and reporting. All ten 10,000-case small campaigns and 64 whole-image mutations also ran under instrumentation. The three skipped scenarios are the native Windows link groups and retain that status. Transaction doubles do not verify live filesystem behavior.

Linux ASan, UBSan and runtime leak detection are NOT RUN. The installed Windows mode did not yield a separate leak-sanitizer or UBSan result. See the [current Linux procedure](runtime-validation.md#part-09-current-platform-gate) and [Windows outcome table](part-09-report.md).
