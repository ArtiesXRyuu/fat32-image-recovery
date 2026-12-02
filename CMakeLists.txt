cmake_minimum_required(VERSION 3.21)

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_BINARY_DIR)
    message(FATAL_ERROR "Use an out-of-source build. Configure with -B build or use a preset.")
endif()

project(FAT32ImageRecovery VERSION 1.0.0 LANGUAGES CXX)
set(FAT32_RECOVERY_VERSION "${PROJECT_VERSION}-rc.1")

add_library(fat32_recovery_cli STATIC src/cli/cli.cpp src/cli/info.cpp src/cli/directory_scan.cpp)
target_include_directories(fat32_recovery_cli PUBLIC include)
target_compile_definitions(fat32_recovery_cli PRIVATE
    "FAT32_RECOVERY_VERSION=\"${FAT32_RECOVERY_VERSION}\""
)

add_executable(fat32-recovery src/main.cpp)
target_link_libraries(fat32-recovery PRIVATE fat32_recovery_cli)

add_library(fat32_recovery_io STATIC src/io/image_reader.cpp)
target_include_directories(fat32_recovery_io PUBLIC include)

if(WIN32)
    target_sources(fat32_recovery_io PRIVATE src/io/image_reader_windows.cpp)
    target_link_libraries(fat32_recovery_io PRIVATE ntdll)
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    target_sources(fat32_recovery_io PRIVATE src/io/image_reader_linux.cpp)
    target_compile_definitions(fat32_recovery_io PRIVATE _GNU_SOURCE _FILE_OFFSET_BITS=64)
else()
    message(FATAL_ERROR "The read-only image reader supports Windows and Linux.")
endif()

add_library(fat32_recovery_fat32 STATIC
    src/fat32/boot_sector.cpp
    src/fat32/geometry.cpp
    src/fat32/volume.cpp
    src/fat32/fat_table.cpp
    src/fat32/auxiliary.cpp
)
target_link_libraries(fat32_recovery_fat32 PUBLIC fat32_recovery_io)
add_library(fat32_recovery_directory STATIC
    src/directory/entry.cpp
    src/directory/long_name.cpp
    src/directory/candidate.cpp
    src/directory/traversal.cpp
)
target_link_libraries(fat32_recovery_directory PUBLIC fat32_recovery_fat32)
add_library(fat32_recovery_integrity STATIC src/integrity/sha256.cpp src/integrity/integrity.cpp)
target_link_libraries(fat32_recovery_integrity PUBLIC fat32_recovery_io)
add_library(fat32_recovery_recovery STATIC src/recovery/plan.cpp src/recovery/recovery.cpp)
target_link_libraries(fat32_recovery_recovery PUBLIC fat32_recovery_directory fat32_recovery_integrity)
if(WIN32)
    target_sources(fat32_recovery_recovery PRIVATE src/recovery/output_windows.cpp)
    target_link_libraries(fat32_recovery_recovery PRIVATE bcrypt ntdll)
else()
    target_sources(fat32_recovery_recovery PRIVATE src/recovery/output_linux.cpp)
    target_compile_definitions(fat32_recovery_recovery PRIVATE _GNU_SOURCE _FILE_OFFSET_BITS=64)
endif()
add_library(fat32_recovery_carving STATIC
    src/carving/cursor.cpp
    src/carving/crc.cpp
    src/carving/jpeg.cpp
    src/carving/png.cpp
    src/carving/scanner.cpp
    src/carving/export.cpp
)
target_link_libraries(fat32_recovery_carving PUBLIC fat32_recovery_recovery)
add_library(fat32_recovery_reporting STATIC
    src/reporting/model.cpp src/reporting/serialize.cpp src/reporting/inspect.cpp
)
target_link_libraries(fat32_recovery_reporting PUBLIC fat32_recovery_carving)
target_compile_definitions(fat32_recovery_reporting PRIVATE
    "FAT32_RECOVERY_VERSION=\"${FAT32_RECOVERY_VERSION}\""
)
target_sources(fat32_recovery_cli PRIVATE src/cli/report_commands.cpp)
target_link_libraries(fat32_recovery_cli PRIVATE fat32_recovery_reporting)

function(fat32_configure_cpp_target target)
    set_target_properties(${target} PROPERTIES
        CXX_STANDARD 17
        CXX_STANDARD_REQUIRED YES
        CXX_EXTENSIONS NO
    )
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 /permissive- /utf-8)
    elseif(CMAKE_CXX_COMPILER_ID MATCHES "^(GNU|Clang|AppleClang)$")
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endfunction()

foreach(target IN ITEMS fat32_recovery_cli fat32-recovery fat32_recovery_io fat32_recovery_fat32
                        fat32_recovery_directory fat32_recovery_integrity
                        fat32_recovery_recovery fat32_recovery_carving fat32_recovery_reporting)
    fat32_configure_cpp_target(${target})
endforeach()

include(CTest)
if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
