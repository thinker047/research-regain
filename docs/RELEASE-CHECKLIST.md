# Release readiness and acceptance gates

**Review date:** 2026-12-28  
**Current disposition:** development preview only; not approved as a production security product.

This checklist separates automated evidence from validation that requires a real Windows environment or a signing identity. A successful compile is not proof that privileged Windows policy changes are safe.

## Verified by the current Windows CI run

- [x] x64 Release compilation completes.
- [x] Native command parser self-test completes.
- [x] Adult-feed parser and temporary hosts-section rewrite self-test completes.
- [x] Live HaGeZi feed download and declared-entry-count validation completes.
- [x] AppLocker PowerShell syntax parse and non-mutating helper self-test complete.
- [x] Idle and adult-feed validation process memory probes complete below the 15 MiB process threshold.
- [x] Windows ZIP package is created.

Recorded branch-head run 52349803751: 4.43 MiB idle working set / 0.87 MiB private bytes; 10.87 MiB adult-feed validation working set / 2.13 MiB private bytes. The repeated build for the release-notes workflow update is run 52350065768. These are one hosted runner's measurements and not a product-wide or OS-wide memory guarantee.

## Implemented protections (source-level)

- [x] Administrator check before hosts-file writes.
- [x] Separate markers for manual and adult host blocks.
- [x] Refuse malformed or duplicated managed markers.
- [x] Build a sibling temporary hosts file and use ReplaceFile with write-through semantics.
- [x] Back up the original hosts file before every successful managed hosts edit; fail closed if a backup cannot be created.
- [x] Protect hosts backup directories with a DACL granting full control only to SYSTEM and local Administrators.
- [x] Fixed HTTPS feed host and path; normal TLS certificate validation.
- [x] Bound feed size, line size, hostname syntax and supported rule count.
- [x] Require feed metadata and parsed entry count to agree before replacement.
- [x] Downloaded feed is staged in the protected directory during an elevated update.
- [x] AppLocker helper requires pre-existing local policy prerequisites, explicit confirmation, backup, concurrency check and post-change verification.
- [x] No browsing-history upload, telemetry SDK, resident service, startup task, or kernel driver is added.

## Still required before a production release

- [ ] Sign the executable and PowerShell release with a real Authenticode code-signing identity; verify signatures during distribution.
- [ ] Publish checksums and a signed release manifest through a separately trusted release process.
- [ ] Test install, update, removal, rollback and restore on supported Windows 10/11 physical systems.
- [ ] Test non-English Windows paths, standard-user accounts, UAC denial, antivirus interference and concurrent hosts-file writers.
- [ ] Test recovery after forced termination and simulated power interruption.
- [ ] Measure DNS lookup latency, boot/logon, sleep/resume, Windows DNS Client cache memory and network changes with the full adult list.
- [ ] Exercise actual AppLocker enforcement in an isolated VM with a complete allow baseline, a standard user, audit logs and recovery access.
- [ ] Add UI-managed allow exceptions and test that exceptions cannot accidentally weaken unrelated rules.
- [ ] Obtain independent review of privileged file operations and AppLocker policy changes.
- [ ] Decide and publish supported Windows versions, update cadence, backup-retention behavior, support policy and licence terms.
- [ ] Complete a user-facing GUI only if it can preserve the performance and recovery requirements; the current product is command-line only.

## Go/no-go rule

Do not call the product production-ready or deploy it broadly until every production gate above has evidence attached to a release. The current ZIP is an unsigned preview for controlled testing. Do not use AppLocker on a daily-use computer until a recoverable baseline is proven in a VM or spare device.
