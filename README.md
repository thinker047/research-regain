# FocusGuard for Windows

A small, local-first Windows focus and blocking prototype inspired by the public behavior of Regain. This is an independent project; it does not contain Regain's proprietary code.

**Unsigned development preview — not production-approved.**

## What is implemented

- Native x64 C++ command-line utility for managed Windows hosts-file domain rules.
- Optional curated adult-domain feed updater using the HaGeZi NSFW list.
- Separate PowerShell 5.1 AppLocker helper for narrowly scoped EXE hash deny rules, subject to strict prerequisites.
- Managed hosts sections, atomic replacement, pre-change backups, restricted backup-directory permissions and manual recovery commands.
- Windows CI for compilation, parser/self-tests, live feed validation, memory probes and package creation.

## What is not implemented

- No graphical user interface.
- No resident service, scheduled task, browser extension, WFP driver, or automatic enforcement against a determined local administrator.
- No URL/path/content inspection or guaranteed block of all adult websites.
- No automatic feed scheduler, allowlist UI, or signed updater.
- AppLocker is not integrated into the C++ menu and does not build or enable a machine-wide allow policy.

## Get started

1. Download the Windows x64 ZIP from the project's [GitHub releases](https://github.com/thinker047/research-regain/releases) or the latest successful Actions artifact.
2. Extract it to a folder you control.
3. Read [Getting started](docs/GETTING-STARTED.md) before changing Windows policy.
4. Run the read-only checks first:

```powershell
.\\FocusGuard.exe help
.\\FocusGuard.exe self-test
.\\FocusGuard.exe adult self-test
.\\FocusGuard.exe adult validate
```

Use an elevated Windows Terminal for hosts-file changes:

```powershell
.\\FocusGuard.exe add example.com
.\\FocusGuard.exe status
.\\FocusGuard.exe remove example.com
```

Adult-domain blocking is separate and opt-in:

```powershell
.\\FocusGuard.exe adult update
.\\FocusGuard.exe adult status
.\\FocusGuard.exe adult remove
```

The AppLocker helper is a separate, optional Windows PowerShell 5.1 script. Do not use it without first reading [the AppLocker guide](docs/APP-CONTROL-APPLOCKER.md) and testing an existing complete AppLocker baseline in a VM or spare computer.

## Security, performance and limits

The updater downloads a curated list from a fixed HTTPS endpoint, validates the feed and accepts only hostname rules. It backs up the original hosts file before replacing a managed section. GitHub can see normal HTTP request metadata for a feed download; FocusGuard does not upload browsing history.

Hosts-file blocking can be bypassed by direct IP, browser/app-specific DNS, DNS-over-HTTPS, VPNs, proxies and tunnels. Shared hosting domains can cause false positives. A local Administrator can remove the restrictions.

The recorded CI process measurements are 4.42 MiB idle working set / 0.86 MiB private bytes and 10.92 MiB working set / 2.14 MiB private bytes during adult-feed validation on one GitHub-hosted Windows runner. These do not measure Windows DNS Client cache memory or the total product on a laptop.

The package is unsigned. Physical Windows validation, DNS performance testing, real AppLocker enforcement testing and independent security review remain release gates. See [security posture](docs/SECURITY-POSTURE.md) and [release checklist](docs/RELEASE-CHECKLIST.md).

## Project documentation

- [Getting started and recovery](docs/GETTING-STARTED.md)
- [Native Windows MVP](docs/WINDOWS-MVP.md)
- [AppLocker application control](docs/APP-CONTROL-APPLOCKER.md)
- [Adult-domain blocking](docs/ADULT-BLOCKLIST.md)
- [Security posture](docs/SECURITY-POSTURE.md)
- [Release readiness checklist](docs/RELEASE-CHECKLIST.md)
- [Research documentation index](docs/README.md)
