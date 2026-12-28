# Windows native MVP: FocusGuard

**Status:** unsigned x64 command-line development preview. The latest branch-head CI run passed its build, parser/self-tests, live-feed validation, AppLocker helper checks, memory probes, and packaging. This remains a prototype, not a production security product.

## What is implemented

`FocusGuard.exe` is a native x64 C++ console program. It manages a dedicated section of the Windows hosts file and provides a curated adult-domain updater.

Manual domain commands:

- `add hostname [hostname ...]` adds IPv4 `0.0.0.0` and IPv6 `::` mappings.
- `list` / `status` displays entries managed by the manual FocusGuard section.
- `remove hostname [hostname ...]` removes selected managed hostnames.
- `clear` removes only the manual FocusGuard section.
- `self-test` runs non-privileged validation tests.

Adult-domain commands:

- `adult validate` downloads and validates the configured feed without changing hosts.
- `adult update` installs or refreshes the separate adult-domain section (Administrator required).
- `adult status` reports the installed adult section.
- `adult remove` removes only the adult section (Administrator required).
- `adult self-test` validates parser and temporary section-rewrite fixtures.

Run `FocusGuard.exe help` for the command summary. Read [Getting started](GETTING-STARTED.md) before making system changes.

## Write-safety behavior

- Uses the Windows system directory to locate the hosts file.
- Requires an Administrator token before managed hosts writes.
- Refuses malformed or duplicated managed markers rather than guessing.
- Rewrites only the relevant FocusGuard-managed section; unrelated content is preserved.
- Writes a temporary sibling file, flushes it, and uses `ReplaceFileW` with write-through semantics.
- Creates a protected backup before every managed hosts-file edit. Backup failure aborts the edit.
- The backup directory DACL grants full control only to SYSTEM and local Administrators.
- Flushes the Windows DNS resolver cache when the resolver API is available.
- Does not create hidden services, scheduled tasks, drivers, startup entries, or background network activity.

## Known bypasses and limitations

This is hosts-file hostname blocking, not comprehensive traffic filtering. It can be bypassed by:
- DNS-over-HTTPS or other application-controlled resolvers;
- VPNs, proxies, tunnels, direct IP connections, or cached resolver state;
- applications that ignore the system hosts resolution path;
- existing browser connections established before a rule was added.

The hosts file does not enforce URL paths, page content, media content, or per-browser policy. Adult coverage is a maintained curated feed, not a promise that every adult site is covered. Shared hosting domains can create false positives.

## Application blocking companion

An opt-in AppLocker helper is supplied separately as `scripts/FocusGuard-AppControl.ps1`. It can preview, add, list and remove one hash-based deny rule for an EXE file. It is not integrated into the C++ command menu. It refuses domain-joined machines and will not enable AppLocker, change service startup, or build a broad allow-list. The local EXE collection must already be enabled and AppIDSvc must already be Running with Automatic startup. Read [the AppLocker guide](APP-CONTROL-APPLOCKER.md) and test the full baseline in a VM before using it.

## Build and memory validation

The Windows Actions workflow builds an x64 Release executable with CMake/MSVC; runs native and adult parser/hosts-section tests; validates the live feed; parses and self-tests the AppLocker helper; measures the executable's idle and feed-validation process memory; creates the portable ZIP and publishes SHA-256 checksums.

Latest branch-head CI run: [52349803751](https://github.com/thinker047/research-regain/actions/runs/52349803751).

| Command | Peak working set | Peak private bytes |
|---|---:|---:|
| Idle 15-second process probe | 4.43 MiB | 0.87 MiB |
| `adult validate` | 10.87 MiB | 2.13 MiB |

Executable size: **366,592 bytes**. These are single-run measurements from a GitHub-hosted Windows runner. They measure the FocusGuard process only, not total product memory, PowerShell, Windows DNS Client cache memory, or the effect of loading the full hosts file into the OS resolver. Do not treat them as a laptop performance guarantee or a total-system 15 MiB ceiling.

## Safety and release posture

The binary is unsigned. CI does not execute the final system hosts-file replacement against a real user's Windows installation. Actual backup/restore, power-loss recovery, concurrent file writers, DNS latency/cache impact and AppLocker enforcement require controlled Windows VM and physical-device validation. A local Administrator can remove or alter these controls. Do not deploy strict AppLocker policy on a daily-use machine until a complete allow baseline and emergency recovery route have been tested.

See [Security posture](SECURITY-POSTURE.md), [Adult-domain blocking](ADULT-BLOCKLIST.md), [Getting started](GETTING-STARTED.md), and [Release checklist](RELEASE-CHECKLIST.md).
