# Secure recovery output transaction

The caller selects an existing trusted output directory. The application applies the reader's namespace and component-validation rules to the directory and accepts only a bounded ASCII basename at the output writer boundary. Candidate metadata and names from the image cannot supply path separators or generate an arbitrary local path.

The writer opens and verifies every directory component relative to a pinned parent. It creates an exclusive new staging object within the selected directory and verifies it through the opened handle. It handles partial writes, checks exact length and flushes data. Before publishing it reopens the selected path and compares the directory identity, then verifies staging type, link count and size again. Publication uses the staging object itself and an atomic no-replace operation. The staging handle remains open until publication to preserve object identity.

## Windows

Directory opens use read attributes and handle-relative native traversal. The final directory must be an ordinary resident directory and is opened without delete sharing. The same supported resident Cloud Files ancestor policy as the reader applies. Junctions, symbolic links and other unsupported reparses are denied. A fresh random staging name is opened with `NtCreateFile` using exclusive `FILE_CREATE`, read attributes, write and delete access. It is held without write or delete sharing. Only this new handle is written. Type and link count are checked before writing and before publication.

The staging file is flushed with `FlushFileBuffers`. The native `NtSetInformationFile(FileRenameInformation)` request uses a simple basename and a null root, so renaming occurs within the staging file's own directory. `ReplaceIfExists` is false. Discard marks the exact owned staging handle for deletion via `FileDispositionInfo`. It never removes a staging name from an unrelated path. Handle-close and disposition errors are checked. The Windows backend does not guarantee directory entry durability on abrupt system loss. [Microsoft native file rename contract](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ntifs/ns-ntifs-_file_rename_information)

## Linux

The writer walks directories with `openat`, `O_DIRECTORY` and `O_NOFOLLOW`. An unnamed `O_TMPFILE` inode is allocated in the verified directory and opened with mode 0600. It has no writable name for another process to replace. The platform must support linkable `O_TMPFILE` and a verified procfs descriptor directory. A descriptor-relative `linkat` follows only the kernel-owned staging descriptor reference and gives the pinned destination directory the new basename. An existing destination produces `EEXIST`. The writer checks file `fsync` before publication, and checks close and directory `fsync` after publication. An unnamed inode disappears when its last descriptor closes after failure. [Linux staging open](https://man7.org/linux/man-pages/man2/open.2.html) · [Linux linkat publication](https://man7.org/linux/man-pages/man2/linkat.2.html)

## Scope and failure semantics

The directory must be controlled by the caller and have an operating system and filesystem that honor the documented native operations. The application reduces path substitution exposure but does not isolate the process from hostile peers with equivalent privileges. A parent can be renamed after a path recheck, especially on Linux. The file operation still uses the verified directory object. Other actors may write or remove a published file afterwards. No-clobber publication protects existing directory entries including aliases and hard links at the time of publication. Failure before publication leaves the final name untouched. Following publication, close or directory-sync failure is reported without attempting rollback against a potentially changed path. Process termination, power failure and storage implementations can affect persistence. Windows may retain a private staging name after abrupt termination or a disposition failure.

## Part 07 reuse

Carving uses the same path syntax resolver, opened-directory checks, exclusive staging and exact-byte transfer as recovery. Each export reruns structure validation within the previously verified extent and rechecks the image snapshot before publish. Completed publications are preserved when subsequent outputs fail. The transaction validates directory identity per export. The batch requires a stable input and destination under the caller's control. Windows native-link and Linux native runtime exceptions remain recorded. [Part 07 tests](part-07-report.md)

## Part 08 staging readback

The Windows staging handle and the Linux unnamed inode are opened with read and write access to that newly created object. The transaction flushes and verifies size, rereads the protected handle with existing bounded native reads and requires an exact SHA-256 match with accepted writes. The staging handle remains pinned through publication, and the native no-replacement and cleanup policies are unchanged. Report files use the same transaction. Runtime verification on Linux remains open. [Integrity scopes](integrity-engine.md)
