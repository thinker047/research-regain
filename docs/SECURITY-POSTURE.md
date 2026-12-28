# Security posture: implementation status

**Review date:** 2026-12-28  
**Scope:** current native Windows hosts-file implementation, AppLocker helper, and adult-domain updater.

## Controls present in code

| Area | Current control | Remaining limitation |
|---|---|---|
| Privileged writes | Hosts edits require an Administrator token | A determined administrator can edit or remove the policy |
| Hosts integrity | Only explicitly marked FocusGuard sections are rewritten | No tamper-resistant service or driver |
| Atomicity | New file is written beside hosts and replaced atomically | Filesystem/OS failure can still interrupt an operation |
| Recovery | Manual and adult hosts edits back up the original hosts file before replacement; backup directory DACL allows SYSTEM and Administrators only | Recovery is manual; backups need retention management |
| Feed source | Fixed HTTPS GitHub raw host and fixed path; no user-controlled URL | Trust depends on source account, GitHub, TLS and DNS/proxy configuration |
| Feed validation | Strict Adblock domain-rule syntax, hostname checks, byte/count/line limits, metadata and declared-count match | No detached signature from feed publisher |
| Feed data | Only hostnames are accepted; rules cannot specify arbitrary IPs, commands or URL paths | A malicious list could still deny access to legitimate domains |
| Network transfer | One GET request; no browsing or process history is uploaded | GitHub sees normal request metadata such as client IP and access time |
| App control | AppLocker helper requires pre-existing enabled local EXE policy and explicit confirmation | Actual AppLocker enforcement is not yet validated on a user's laptop |
| Telemetry | No analytics/telemetry SDK | Windows itself and GitHub may produce their own platform logs |

## Threat boundaries

### Protected against casual mistakes
- Normal UI/user-context activity cannot write the protected hosts file without elevation.
- A malformed or duplicated FocusGuard marker causes the updater to stop rather than guess where to edit.
- The adult updater will not apply arbitrary downloaded text: it accepts only exact hostname rules.
- An unexpected feed header, excessive file size, count mismatch, excessive unsupported syntax, or failed HTTPS request aborts before hosts replacement.
- Existing hosts content outside the adult marker section is copied to the new file unchanged.

### Not protected against
- Local Administrator, SYSTEM, kernel-level malware, offline disk modification, or a user booting another operating system.
- A failure of the backup storage or disk itself; backups are local and are not an independent recovery medium.
- Browser-specific DoH, VPN, proxy, direct IP connections, alternate network stacks or applications bypassing the Windows system hosts resolver.
- A compromised or malicious upstream feed publisher. The updater uses HTTPS and strict syntax validation, but the feed is not independently signed.
- Newly created adult websites or domains not present in the chosen feed.
- False positives, especially domains shared by adult and legitimate services.

## Additional security work before production

1. Authenticode-sign release binaries and verify update provenance.
2. Add a reviewed updater manifest/signature mechanism if the upstream publisher offers a stable signed channel.
3. Test hosts replacement and backup/restore on supported Windows builds and non-English Windows installations.
4. Test concurrent hosts-file writers, antivirus interference, and recovery after power loss.
5. Validate the AppLocker policy-writing path in an isolated VM with an existing policy and non-admin test account.
6. Add explicit per-domain allow exceptions and a safe management UI before broad deployment.
7. Measure Windows DNS Client cache memory, lookup latency, and boot/logon impact for the 314k-domain list.
8. Perform independent security review of all privileged operations.

## Release posture

The application remains unsigned development software. The adult-domain updater is optional and manually invoked. The command-line utility does not create a service, startup task, driver, firewall rule, DNS resolver change, or browser extension. Both manual and adult hosts-file edits now require a successful local backup before replacement. See [Getting started](GETTING-STARTED.md) for operating and recovery steps and [Release checklist](RELEASE-CHECKLIST.md) for outstanding acceptance gates.
