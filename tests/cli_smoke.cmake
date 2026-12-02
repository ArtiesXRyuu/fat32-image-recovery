set(arguments "")
set(expected_exit 2)
set(expected_output "")

if(SCENARIO STREQUAL "help")
    set(arguments --help)
    set(expected_exit 0)
    set(expected_output [=[FAT32 Image Recovery
Usage: fat32-recovery [--help | --version | info <image> | list <image> | deleted <image>]
       fat32-recovery recover <image> --id <candidate> --output <directory> [--format json|text]
       fat32-recovery carve <image> --type <jpeg|png|all> --output <directory> [--format json|text]
       fat32-recovery report <image> [--format json|text] [--hash-image|--hash-volume] [--output directory]
       fat32-recovery verify <file> [--expected-sha256 digest] [--offset N --length N] [--format json|text]

  --help     Show this help.
  --version  Show the application version.
  info       Inspect a read-only FAT32 volume image.
  list       List active files and directories recursively.
  deleted    List deleted file candidates (metadata only).
  recover    Export an eligible inferred contiguous extent.
  carve      Export structurally validated JPEG or PNG extents.
  report     Inspect FAT32 metadata and optionally hash or export a report.
  verify     Compute SHA-256 or compare it with a supplied digest.
]=])
    set(expected_error "")
elseif(SCENARIO STREQUAL "version")
    set(arguments --version)
    set(expected_exit 0)
    set(expected_output "fat32-recovery ${EXPECTED_VERSION}\n")
    set(expected_error "")
elseif(SCENARIO STREQUAL "invalid_argument")
    set(arguments --unexpected)
    set(expected_error "error: invalid argument. Use --help for usage.\n")
elseif(SCENARIO STREQUAL "unknown_command")
    set(arguments unknown-command)
    set(expected_error "error: unknown command. Use --help for usage.\n")
elseif(SCENARIO STREQUAL "missing_command")
    set(expected_error "error: missing command. Use --help for usage.\n")
elseif(SCENARIO STREQUAL "extra_argument")
    set(arguments --version surplus)
    set(expected_error "error: expected exactly one argument. Use --help for usage.\n")
elseif(SCENARIO STREQUAL "conflicting_options")
    set(arguments --help --version)
    set(expected_error "error: expected exactly one argument. Use --help for usage.\n")
else()
    message(FATAL_ERROR "Unknown test scenario: ${SCENARIO}")
endif()

execute_process(
    COMMAND "${PROGRAM}" ${arguments}
    RESULT_VARIABLE result
    OUTPUT_VARIABLE actual_output
    ERROR_VARIABLE actual_error
    TIMEOUT 10
)

if(NOT result MATCHES "^-?[0-9]+$")
    message(FATAL_ERROR "CLI did not return a process exit code (${result}).\nStderr:\n${actual_error}")
endif()

string(REPLACE "\r\n" "\n" actual_output "${actual_output}")
string(REPLACE "\r\n" "\n" actual_error "${actual_error}")

if(NOT result STREQUAL "${expected_exit}"
   OR NOT actual_output STREQUAL "${expected_output}"
   OR NOT actual_error STREQUAL "${expected_error}")
    message(FATAL_ERROR
        "${SCENARIO}: expected exit code ${expected_exit}, got ${result}.\n"
        "Expected stdout:\n${expected_output}Actual stdout:\n${actual_output}"
        "Expected stderr:\n${expected_error}Actual stderr:\n${actual_error}"
    )
endif()
