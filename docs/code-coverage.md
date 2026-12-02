# Part 09 code coverage

Status **PASS for Windows line and function measurement**. Branch coverage **NOT RUN**.

Microsoft.CodeCoverage.Console 18.12.0.0 x64 collected the isolated Debug suite with native static instrumentation and explicit include files. Configure and build exited 0 with /PROFILE and /INCREMENTAL:NO. Initial discovery-only collection gave empty XML. The first attempt logged a named-pipe denial. A narrowly scoped local retry opened the pipe but still did not start the profiler until the native binaries were explicitly listed. The explicit-binary collection completed with 44 PASS and three NOT RUN from 47 CTest registrations.

    cmake --preset windows-vs2026 -B build/part09-validation/coverage "-DCMAKE_EXE_LINKER_FLAGS_DEBUG=/DEBUG /INCREMENTAL:NO /PROFILE"
    cmake --build build/part09-validation/coverage --config Debug
    Microsoft.CodeCoverage.Console collect -s <native-settings> -f cobertura -o <report> -if <cli.exe> -if <test.exe> ... -- ctest --test-dir build/part09-validation/coverage -C Debug --output-on-failure

The coverage report is filtered to first-party Windows production sources and headers. Each line is counted once per relative file and line number across executables. A reported function/specialization is identified by relative path, class, function signature/name and executable lines. It is marked covered when at least one reported line was hit. This metric describes profiler-reported functions and reflects emitted Windows code. Excluded data include test harness internals, toolchain and standard library, historical C++, and the two Linux-only native translation units.

| Windows production module | Line hits / instrumented | Function hits / instrumented |
| --- | ---: | ---: |
| carving | 449/473 (94.9%) | 46/47 (97.9%) |
| cli | 316/357 (88.5%) | 31/31 (100.0%) |
| directory | 375/408 (91.9%) | 37/37 (100.0%) |
| fat32 | 385/420 (91.7%) | 41/41 (100.0%) |
| integrity | 156/189 (82.5%) | 17/17 (100.0%) |
| io | 214/245 (87.3%) | 30/30 (100.0%) |
| main.cpp | 3/3 (100.0%) | 1/1 (100.0%) |
| recovery | 367/416 (88.2%) | 46/46 (100.0%) |
| reporting | 348/373 (93.3%) | 50/51 (98.0%) |
| util | 42/42 (100.0%) | 21/21 (100.0%) |
| Total | 2,655/2,926 (90.7%) | 320/322 (99.4%) |

The Cobertura branch-rate placeholder is ignored because the native export contains no branch records. Linux gcov/LLVM coverage is NOT RUN. The three skipped cases account for real filesystem gaps. The new corpus and bound checks exercise validation paths where a single healthy fixture gives little information. [Review and remaining platform exposure](security-audit.md)
