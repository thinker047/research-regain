# Adult-content domain blocking

**Status:** native updater implementation preview. The source is curated and updateable; no list can guarantee coverage of every adult website.

## Source selected

- Project: HaGeZi DNS Blocklists — https://github.com/hagezi/dns-blocklists
- Feed: https://raw.githubusercontent.com/hagezi/dns-blocklists/main/adblock/nsfw.txt
- Purpose: adult-content / NSFW domain blocking.
- The feed inspected on 2026-12-28 reported version 2026.1228.0810.35 and 314,143 entries.
- The feed's project repository is GPL-3.0. Its source inventory documents upstream sources and their individual licences. The feed is downloaded at runtime and is not copied into this repository. Review the current licence and source attribution before redistributing feed data or building a commercial derivative:
  - Project licence: https://github.com/hagezi/dns-blocklists/blob/main/LICENSE
  - Source inventory: https://github.com/hagezi/dns-blocklists/blob/main/sources.md
  - NSFW section: https://github.com/hagezi/dns-blocklists#nsfw

This is a community-maintained domain collection, not an authoritative global catalogue. It may miss newly created sites, contain stale entries, or block domains used by mixed-purpose services.

## Commands

Open Windows Terminal as Administrator for update or removal. Read-only commands do not require elevation.

Check installed state:

```powershell
.\FocusGuard.exe adult status
```

Download and validate the current source without changing hosts:

```powershell
.\FocusGuard.exe adult validate
```

Install/update the adult-domain blocklist:

```powershell
.\FocusGuard.exe adult update
```

Remove only the adult-domain blocklist section:

```powershell
.\FocusGuard.exe adult remove
```

Run parser self-tests:

```powershell
.\FocusGuard.exe adult self-test
```

The update is manual; it does not run on a schedule or install a background service.

## How the updater handles the list

1. Downloads only from the fixed HTTPS hostname raw.githubusercontent.com and fixed HaGeZi feed path. It does not accept a user-supplied URL.
2. Uses WinHTTP's normal TLS certificate validation. It does not disable certificate checks.
3. Disables redirects where the Windows WinHTTP SDK supports the redirect policy option; any unexpected non-200 response is rejected.
4. Limits the downloaded feed to 16 MiB and individual rule lines to 1,024 bytes.
5. Requires the expected Adblock Plus header, HaGeZi NSFW title, licence metadata, version metadata, and declared entry count.
6. Accepts only exact rules of the form ||hostname^. It rejects URL paths, wildcard syntax, IP literals, malformed host labels, and unexpected rule syntax. More than ten unsupported rules causes validation to fail.
7. Requires a plausible entry range and requires the parsed count to match the feed's own declared count.
8. Streams the source and hosts-file rewrite. The full 5.9 MB feed is not loaded into an in-memory domain set.
9. Writes only a dedicated FocusGuard adult block section, preserving lines outside that section.
10. Creates a backup under %ProgramData%\FocusGuard\Backups before replacing the hosts file; uses same-directory atomic replacement and flushes the DNS resolver cache.

For an elevated update, the downloaded feed is staged in the protected ProgramData\FocusGuard\Backups directory before validation and installation, so an unprivileged process under the same account cannot replace the temporary feed during the privileged write. The downloaded domains are written in batches of eight hostnames per IPv4 line and eight per IPv6 line. Windows hosts entries support one or more hostnames per address. For the inspected feed this produces an estimated managed block of about 10.02 MiB before existing hosts-file content and comments.

## Coverage and bypass limitations

This is hosts-file filtering, not full traffic inspection:
- A site can use a new or unlisted domain.
- Direct IP connections can avoid domain resolution.
- Applications using their own DNS stack, DoH, VPNs, proxies, or tunnels may avoid the Windows system hosts lookup.
- Already-established connections may continue until closed.
- This does not inspect URL paths, page content, images, or media; it blocks hostnames.
- A multi-purpose CDN or hosting domain may serve both adult and legitimate content. A domain-wide block can create false positives.
- It does not block local files, downloaded media, or content inside an app that does not use blocked hostnames.

Do not describe this as "all adult sites blocked". It is a broad curated feed with known coverage gaps.

## Privacy and security

- The app does not upload browsing history, browser history, or the list of domains the user visits.
- Updating sends one HTTPS GET request to raw.githubusercontent.com. GitHub may observe the client's IP address, request time, and download metadata as part of normal hosting.
- No external telemetry or analytics SDK is included.
- The updater validates data as domain names only; the feed cannot specify arbitrary IP destinations or commands.
- The original hosts file is backed up before each successful update/removal.
- The updater refuses malformed or duplicate FocusGuard adult markers.
- The blocklist can be removed with the documented adult remove command.
- An administrator can modify the hosts file and disable this protection.

## Memory and system impact

The updater streams the feed with bounded buffers; it does not retain 314,143 domains in a C++ set. CI measures the validation command's working set/private bytes and fails if either reaches 15 MiB.

This is not a measurement of the Windows DNS Client service's resolver-cache memory, nor a complete-product measurement. Windows loads hosts mappings into the DNS client cache, so a large hosts file can add operating-system memory use and may affect name-resolution performance. The approx. 10 MiB hosts block needs testing on actual laptops for boot, DNS lookup latency, sleep/resume, and network changes. The process target does not guarantee the entire operating system remains under 15 MiB additional memory.

## Recovery

Use `FocusGuard.exe adult remove` from an elevated terminal. The command removes only the FocusGuard adult section and leaves the manual FocusGuard block and unrelated hosts-file rows intact. A backup remains in %ProgramData%\FocusGuard\Backups.

## Initial Windows CI validation results

On 2026-12-28, GitHub-hosted Windows x64 CI run [52349803751](https://github.com/thinker047/research-regain/actions/runs/52349803751) compiled the executable, ran the native and adult-parser self-tests, downloaded and validated the live feed, parsed the AppLocker helper, and completed package creation. The live feed reported version **2026.1228.0810.35**, **314,143** valid rules, and **5,943,306 bytes**. The resulting hosts block is estimated at approximately **10.02 MiB** using batches of eight names per IPv4 and IPv6 mapping line.

Peak process measurements from the final recorded run:

| Command | Peak working set | Peak private bytes |
|---|---:|---:|
| Idle 15-second probe | 4.43 MiB | 0.87 MiB |
| `adult validate` (network download + streaming parse) | 10.87 MiB | 2.13 MiB |

Executable size: **366,592 bytes**. These figures are from one GitHub-hosted Windows runner, not from your laptop. The updater's final hosts-file replacement operation and the Windows DNS Client cache impact have not yet been measured on a physical device.
