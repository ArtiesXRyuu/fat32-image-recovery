# Security policy

## Supported scope

Windows x64 is the primary target. The current version is a release candidate; Linux x86-64 is experimental. Use only authorized regular, resident FAT32 volume images with stable contents and an existing trusted local destination directory.

## Reporting

Report suspected vulnerabilities privately to the repository owner using an agreed private channel. Include the affected commit/version, a minimal synthetic reproducer and observed behavior. Do not submit personal disk images, secrets or sensitive recovered content. A private security advisory may be used if enabled.

## Boundaries

The input is opened read-only. Native component checks reject unsupported redirects, and output uses exclusive staging, SHA-256 readback and no-replace publication. Resource limits reduce but do not eliminate denial-of-service risk. No physical device access, repair, formatting or in-place recovery is supported. Equivalent-privilege processes and abrupt power loss are outside complete protection; source and output directories must remain under caller control. No claim of forensic or cryptographic certification is made.

Live Windows symbolic link, junction, hard-link and cloud-only placeholder verification remains incomplete; lexical/test-double checks do not substitute for live tests. Do not disable OS security features to execute an unsigned candidate. Linux O_TMPFILE/linkat verification remains pending. See [threat model](docs/threat-model.md), [output security](docs/output-security.md), [security audit](docs/security-audit.md) and [release gate](docs/release-readiness.md).
