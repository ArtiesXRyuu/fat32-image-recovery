# Synthetic Release benchmark method

Build `fat32-recovery` and the opt-in `part09_benchmark` target in an ordinary optimized Release build, with separate output from sanitizers and coverage. From the project root invoke:

    python -B scripts/run-benchmarks.py --runner <benchmark-executable> --program <cli-executable> --work <project-build-directory>

The script generates regular sparse images from deterministic BPB, FSInfo, FAT, directory and carving fixtures. The minimum FAT32 geometry is the small case. Exact 32, 128 and 256 MiB configurations refer to the data region. Complete image size additionally includes two FATs and reserved metadata. On Windows the script marks only its newly created fixture sparse before extending it. It measures one warm-up and three timed repetitions for every operation. Timings use C++ steady_clock in-process and Python perf_counter_ns around recovery CLI subprocess completion. The harness rechecks byte counts and exported contents outside timed sections.

Sequential file reads and SHA-256 cover the complete logical file. Signature scans cover the data region and validate two known structures. Directory traversal and deleted candidate construction share one production scan. JPEG and PNG each perform 10,000 in-memory validations per sample and use the bytes actually consumed as denominator. JSON timing uses the byte length of a formatted metadata report. End-to-end recovery includes process overhead, planning, secure stage write/readback, flush and publication of a small or 1 MiB independently known payload.

The runner records its lifetime peak resident working set with the Windows process API or Linux getrusage. This value excludes the separate CLI subprocess and combines all in-process metrics for that fixture.

Throughput is bytes divided by 1,048,576 and then by elapsed seconds. A warm operating-system cache and sparse holes affect timings. There is no cold-cache control or physical-device workload. Results describe this fixture, host and build, and do not establish a benefit from any code change. [Measurements](benchmark-results.md)
