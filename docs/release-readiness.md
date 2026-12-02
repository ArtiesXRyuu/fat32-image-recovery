# Part 09 release gate

The Windows and Part 10 status is recorded with the [acceptance evidence](part-09-report.md). Final cross-platform release requires the exact current portable package to be tested on a supported Linux filesystem under an ordinary unprivileged account. No Part 05.2 result extends to Parts 06–09.

- Linux Debug and Release CTest, reader and live symlink/hard-link behavior, native O_TMPFILE/linkat publication, ASan, UBSan, leak checks, fuzzing, coverage and benchmarks remain NOT RUN in the Windows workspace. WSL reported unavailable with exit 1.
- Windows live symbolic links, junction, hard-link and cloud-only placeholder cases remain exceptions. Lexical and transaction-double outcomes remain separately identified.
- The Part 01 backup status remains USER CONFIRMED — NOT INDEPENDENTLY VERIFIED. Application license and release distribution rights require a decision.
- Obtain manifest-bound Linux logs, inspect native no-overwrite and failure behavior, and evaluate these gates in Part 10 only when authorized.

No release operation is included in this QA work.
