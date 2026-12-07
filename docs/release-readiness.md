# Windows-first release gate

Target: stable v1.0.0 on Windows x64. Candidate source version: 1.0.0-rc.1. The prior Part 09 cross-platform gate remains historical evidence in [Part 09 report](part-09-report.md).

| Gate | Status at preparation |
|---|---|
| Part 09 private source publication | Verified at b1ad478aa59eb8da9079b4d815d7fddd6d3cde00 |
| Historical Windows Debug/Release/ASan | 44 PASS, 3 NOT RUN each; not fresh candidate results |
| Candidate Windows CI and packaged executable | PASS for recorded run [46950795946](https://github.com/ArtiesXRyuu/fat32-image-recovery/actions/runs/46950795946) at `151bb95ff5d0991fc071f799a2c7e7e5403b83a8`: Debug/Release validation and candidate archive checks passed. This is not a fresh run of subsequent documentation revisions. |
| Native Windows symlink/junction/hard-link and cloud-only placeholders | Open; alternative tests are not live verification |
| Application license | MIT approved 2026-12-02; third-party distribution rights remain separate |
| Stable tag and GitHub Release | Not created |
| Current Linux native runtime | Experimental, not a Windows-only release blocker |

Before promoting the candidate, verify actual Windows CI outcomes, the exact tested source revision, runtime dependencies, candidate archive checksums and extracted executable behavior. Review unexecuted native scenarios; restrict support to resident regular files and trusted local destinations and retain unresolved high-severity defects as blockers. Do not treat skipped cases as passing. The independently verified older Parts 02–05 Linux baseline does not validate the current code. Part 01 backup status remains USER CONFIRMED — NOT INDEPENDENTLY VERIFIED.

MIT is approved for independently authored materials. No stable release is implied by candidate source publication. See [SECURITY.md](../SECURITY.md) and [Part 10 report](part-10-report.md).
