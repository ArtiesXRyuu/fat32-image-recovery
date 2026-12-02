foreach(scenario IN ITEMS help version invalid_argument unknown_command missing_command extra_argument conflicting_options)
    add_test(
        NAME cli.${scenario}
        COMMAND "${CMAKE_COMMAND}"
            "-DPROGRAM=$<TARGET_FILE:fat32-recovery>"
            "-DSCENARIO=${scenario}"
            "-DEXPECTED_VERSION=${FAT32_RECOVERY_VERSION}"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/cli_smoke.cmake"
    )
    set_tests_properties(cli.${scenario} PROPERTIES TIMEOUT 15)
endforeach()

foreach(unit IN ITEMS checked_arithmetic endian image_reader)
    add_executable(${unit}_tests unit/${unit}_tests.cpp)
    target_link_libraries(${unit}_tests PRIVATE fat32_recovery_io)
    fat32_configure_cpp_target(${unit}_tests)
endforeach()

add_test(NAME unit.checked_arithmetic COMMAND checked_arithmetic_tests)
add_test(NAME unit.endian COMMAND endian_tests)
set_tests_properties(unit.checked_arithmetic unit.endian PROPERTIES TIMEOUT 15)

foreach(scenario IN ITEMS regular links sparse)
    add_test(
        NAME unit.image_reader.${scenario}
        COMMAND "${CMAKE_COMMAND}"
            "-DPROGRAM=$<TARGET_FILE:image_reader_tests>"
            "-DSCENARIO=${scenario}"
            "-DSOURCE_ROOT=${PROJECT_SOURCE_DIR}"
            "-DWORK_ROOT=${CMAKE_CURRENT_BINARY_DIR}"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/unit/image_reader_fixtures.cmake"
    )
    set_tests_properties(unit.image_reader.${scenario} PROPERTIES
        SKIP_REGULAR_EXPRESSION "IMAGE_READER_TEST_SKIPPED:"
        TIMEOUT 120
    )
endforeach()

add_executable(fat32_core_tests fat32/core_tests.cpp)
target_link_libraries(fat32_core_tests PRIVATE fat32_recovery_fat32)
fat32_configure_cpp_target(fat32_core_tests)

find_package(Python3 3.8 QUIET COMPONENTS Interpreter)
foreach(scenario IN ITEMS fixtures core cli_valid cli_invalid)
    if(Python3_Interpreter_FOUND)
        set(program fat32-recovery)
        if(scenario STREQUAL "core")
            set(program fat32_core_tests)
        endif()
        add_test(NAME fat32.${scenario}
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/fat32/fixtures.py"
                --source "${PROJECT_SOURCE_DIR}" --work "${CMAKE_CURRENT_BINARY_DIR}"
                --case "${scenario}" --program "$<TARGET_FILE:${program}>")
    else()
        add_test(NAME fat32.${scenario}
            COMMAND "${CMAKE_COMMAND}" -E echo "FAT32_TEST_SKIPPED: Python 3.8+ is unavailable")
        set_tests_properties(fat32.${scenario} PROPERTIES
            SKIP_REGULAR_EXPRESSION "FAT32_TEST_SKIPPED:")
    endif()
    set_tests_properties(fat32.${scenario} PROPERTIES TIMEOUT 150)
endforeach()

add_executable(directory_analysis_tests directory/analysis_tests.cpp)
target_link_libraries(directory_analysis_tests PRIVATE fat32_recovery_directory)
fat32_configure_cpp_target(directory_analysis_tests)

foreach(scenario IN ITEMS fixtures core cli_list cli_deleted)
    if(Python3_Interpreter_FOUND)
        set(program fat32-recovery)
        if(scenario STREQUAL "core")
            set(program directory_analysis_tests)
        endif()
        add_test(NAME directory.${scenario}
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/directory/directory_fixtures.py"
                --source "${PROJECT_SOURCE_DIR}" --work "${CMAKE_CURRENT_BINARY_DIR}"
                --case "${scenario}" --program "$<TARGET_FILE:${program}>")
    else()
        add_test(NAME directory.${scenario}
            COMMAND "${CMAKE_COMMAND}" -E echo "DIRECTORY_TEST_SKIPPED: Python 3.8+ is unavailable")
        set_tests_properties(directory.${scenario} PROPERTIES
            SKIP_REGULAR_EXPRESSION "DIRECTORY_TEST_SKIPPED:")
    endif()
    set_tests_properties(directory.${scenario} PROPERTIES TIMEOUT 150)
endforeach()

add_executable(recovery_transaction_tests recovery/transaction_tests.cpp)
target_link_libraries(recovery_transaction_tests PRIVATE fat32_recovery_recovery)
target_include_directories(recovery_transaction_tests PRIVATE "${PROJECT_SOURCE_DIR}/src/recovery")
fat32_configure_cpp_target(recovery_transaction_tests)

foreach(scenario IN ITEMS successful rejected security native_links faults)
    set(program fat32-recovery)
    if(scenario STREQUAL "faults")
        set(program recovery_transaction_tests)
    endif()
    if(Python3_Interpreter_FOUND)
        add_test(NAME recovery.${scenario}
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/recovery/recovery_fixtures.py"
                --source "${PROJECT_SOURCE_DIR}" --work "${CMAKE_CURRENT_BINARY_DIR}"
                --case "${scenario}" --program "$<TARGET_FILE:${program}>")
    else()
        add_test(NAME recovery.${scenario}
            COMMAND "${CMAKE_COMMAND}" -E echo "RECOVERY_TEST_SKIPPED: Python 3.8+ is unavailable")
    endif()
    set_tests_properties(recovery.${scenario} PROPERTIES
        SKIP_REGULAR_EXPRESSION "RECOVERY_TEST_SKIPPED:|RECOVERY_LINK_TEST_SKIPPED:"
        TIMEOUT 150)
endforeach()

add_executable(carving_tests carving/carving_tests.cpp)
target_link_libraries(carving_tests PRIVATE fat32_recovery_carving)
target_include_directories(carving_tests PRIVATE "${PROJECT_SOURCE_DIR}/src/carving")
fat32_configure_cpp_target(carving_tests)

foreach(scenario IN ITEMS quick_format rejection security unit)
    set(program fat32-recovery)
    if(scenario STREQUAL "unit")
        set(program carving_tests)
    endif()
    if(Python3_Interpreter_FOUND)
        add_test(NAME carving.${scenario}
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/carving/carving_fixtures.py"
                --source "${PROJECT_SOURCE_DIR}" --work "${CMAKE_CURRENT_BINARY_DIR}"
                --case "${scenario}" --program "$<TARGET_FILE:${program}>")
    else()
        add_test(NAME carving.${scenario}
            COMMAND "${CMAKE_COMMAND}" -E echo "CARVING_TEST_SKIPPED: Python 3.8+ is unavailable")
    endif()
    set_tests_properties(carving.${scenario} PROPERTIES
        SKIP_REGULAR_EXPRESSION "CARVING_TEST_SKIPPED:" TIMEOUT 150)
endforeach()

add_executable(integrity_tests integrity/integrity_tests.cpp)
target_link_libraries(integrity_tests PRIVATE fat32_recovery_reporting)
target_include_directories(integrity_tests PRIVATE "${PROJECT_SOURCE_DIR}/src/reporting")
fat32_configure_cpp_target(integrity_tests)

foreach(scenario IN ITEMS unit hashing metadata outputs links)
    set(program fat32-recovery)
    if(scenario STREQUAL "unit")
        set(program integrity_tests)
    endif()
    if(Python3_Interpreter_FOUND)
        add_test(NAME integrity.${scenario}
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/integrity/report_tests.py"
                --source "${PROJECT_SOURCE_DIR}" --work "${CMAKE_CURRENT_BINARY_DIR}"
                --case "${scenario}" --program "$<TARGET_FILE:${program}>")
    else()
        add_test(NAME integrity.${scenario}
            COMMAND "${CMAKE_COMMAND}" -E echo "INTEGRITY_TEST_SKIPPED: Python 3.8+ is unavailable")
    endif()
    set_tests_properties(integrity.${scenario} PROPERTIES
        SKIP_REGULAR_EXPRESSION "INTEGRITY_TEST_SKIPPED:|INTEGRITY_LINK_TEST_SKIPPED:" TIMEOUT 180)
endforeach()

add_executable(part09_fuzz qa/fuzz.cpp)
target_link_libraries(part09_fuzz PRIVATE fat32_recovery_cli fat32_recovery_reporting)
fat32_configure_cpp_target(part09_fuzz)
foreach(target IN ITEMS boot fat entry lfn timestamp jpeg png cli sha json)
    add_test(NAME fuzz.${target} COMMAND part09_fuzz "${target}")
    set_tests_properties(fuzz.${target} PROPERTIES TIMEOUT 30 LABELS "fuzz")
endforeach()


if(Python3_Interpreter_FOUND)
    foreach(scenario IN ITEMS images accuracy boundaries)
        add_test(NAME qa.${scenario}
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/qa/image_qa.py"
                --work "${CMAKE_CURRENT_BINARY_DIR}" --case "${scenario}"
                --program "$<TARGET_FILE:fat32-recovery>")
        set_tests_properties(qa.${scenario} PROPERTIES TIMEOUT 180 LABELS "qa")
    endforeach()
else()
    foreach(scenario IN ITEMS images accuracy boundaries)
        add_test(NAME qa.${scenario} COMMAND "${CMAKE_COMMAND}" -E echo "QA_TEST_SKIPPED: Python 3.8+ is unavailable")
        set_tests_properties(qa.${scenario} PROPERTIES SKIP_REGULAR_EXPRESSION "QA_TEST_SKIPPED:")
    endforeach()
endif()

add_executable(part09_benchmark EXCLUDE_FROM_ALL qa/benchmark.cpp)
target_link_libraries(part09_benchmark PRIVATE fat32_recovery_reporting)
fat32_configure_cpp_target(part09_benchmark)
