# FocusGuard for Windows — getting started

**Build type:** unsigned development preview  
**Application type:** native Windows x64 command-line utility plus an optional Windows PowerShell 5.1 AppLocker helper.  
**Not included:** a graphical interface, background service, browser extension, kernel driver, managed update service, or tamper-proof parental control.

## Before you install

- Use a supported 64-bit Windows 10/11 computer and an account allowed to elevate when changing hosts or AppLocker policy.
- Download the ZIP from the project's GitHub release or Actions artifact. Extract it to a folder you control, for example `%LOCALAPPDATA%\\Programs\\FocusGuard`.
- Read this guide and the security posture before making policy changes.
- This preview is not Authenticode-signed. Windows may display an unknown-publisher or reputation warning. Do not bypass a warning unless you have independently verified the release and its checksum from a trusted project release.
- Keep a backup of important work and ensure you can open an Administrator terminal to reverse changes.

The ZIP is portable. It contains the native executable, the optional AppLocker helper, the operating guide, security notes and recovery documentation, plus package SHA-256 checksums. It does not install a service, startup task, driver, browser extension, or scheduled task. Extracting it does not change Windows policy.

## Verify the package

From PowerShell in the extracted folder:

```powershell
Get-FileHash .\\FocusGuard.exe -Algorithm SHA256
Get-FileHash .\\FocusGuard-AppControl.ps1 -Algorithm SHA256
```

Compare these values with the checksums published alongside the exact release you downloaded. A checksum downloaded from the same untrusted source as the binary is not an independent signature.

## Check the executable

Open a normal PowerShell window:

```powershell
.\\FocusGuard.exe help
.\\FocusGuard.exe self-test
.\\FocusGuard.exe status
.\\FocusGuard.exe adult self-test
.\\FocusGuard.exe adult status
```

These commands are read-only or operate only on temporary self-test fixtures. They do not install the adult feed.

## Block or unblock individual domains

Use an elevated Windows Terminal only for changes to the system hosts file.

```powershell
# Add a domain and any needed subdomains
.\\FocusGuard.exe add example.com www.example.com

# List FocusGuard's manually managed domains
.\\FocusGuard.exe status

# Remove named domains from the manual FocusGuard section
.\\FocusGuard.exe remove example.com www.example.com

# Remove the manual FocusGuard section only
.\\FocusGuard.exe clear
```

The `clear` command removes only the manual FocusGuard section. It does not remove the adult blocklist section or other hosts-file entries.

Every successful managed hosts-file edit creates a protected backup before replacement under:

```
%ProgramData%\\FocusGuard\\Backups
```

Backups are retained; review and remove old backups manually only after confirming they are no longer needed.

## Adult-domain blocklist

The adult filter uses the HaGeZi NSFW curated feed. It is not an exhaustive or authoritative list of all adult websites and may create false positives on shared infrastructure.

First validate the feed without changing the hosts file:

```powershell
.\\FocusGuard.exe adult validate
```

Then open Windows Terminal **as Administrator** and install/update the managed adult section:

```powershell
.\\FocusGuard.exe adult update
.\\FocusGuard.exe adult status
```

To remove only the adult section:

```powershell
.\\FocusGuard.exe adult remove
```

The update is manual. It performs an HTTPS download from the fixed HaGeZi GitHub raw-content endpoint. GitHub can observe normal request metadata such as the client IP address and request time. FocusGuard does not upload your browser history or a list of visited sites.

Hosts-file filtering can be bypassed by direct-IP connections, a VPN, a proxy, DNS-over-HTTPS, or an application using its own resolver. It does not inspect URL paths, page contents, images, or media already loaded by an application. A user with local Administrator access can remove or modify the block.

## Optional application blocking (AppLocker)

The AppLocker helper is separate from the C++ executable. It supports EXE hash rules only. Run these commands in Windows PowerShell 5.1:

```powershell
powershell.exe -NoProfile -File .\\FocusGuard-AppControl.ps1 -Action Status
powershell.exe -NoProfile -File .\\FocusGuard-AppControl.ps1 -Action SelfTest
```

Before use, read [the AppLocker guide](APP-CONTROL-APPLOCKER.md). The helper refuses domain-joined machines and refuses to enable AppLocker or change the Application Identity service. It requires a pre-existing enabled local EXE rule collection and a running AppIDSvc with Automatic startup. Use it only after testing a complete AppLocker baseline in a VM or spare computer.

Preview a rule before changing policy:

```powershell
powershell.exe -NoProfile -File .\\FocusGuard-AppControl.ps1 -Action Preview -Path "C:\\Path\\App.exe" -OutFile .\\preview.xml
```

Apply or remove a managed rule only after understanding the consequences:

```powershell
powershell.exe -NoProfile -File .\\FocusGuard-AppControl.ps1 -Action Block -Path "C:\\Path\\App.exe"
powershell.exe -NoProfile -File .\\FocusGuard-AppControl.ps1 -Action List
powershell.exe -NoProfile -File .\\FocusGuard-AppControl.ps1 -Action Unblock -RuleId "GUID-FROM-LIST"
```

The helper asks for the exact confirmation word `BLOCK` or `REMOVE`. A hash rule applies to the file content, not only its pathname, and must be recreated after the executable changes. It does not stop a process that is already running. Do not block Windows shell, security, recovery, or command-line tools required to undo the policy.

## Recovery

- Adult domains: run `FocusGuard.exe adult remove` from an Administrator terminal.
- Manual domains: run `FocusGuard.exe remove domain.example` for each domain, or `FocusGuard.exe clear` to remove only the manual FocusGuard section.
- AppLocker: list the managed rules and remove the exact rule GUID using `-Action Unblock`. The helper also stores a local policy backup under `%ProgramData%\\FocusGuard\\AppLockerBackups`.
- If any operation reports a failure, stop and read the reported backup path. Do not repeatedly run write commands or manually delete unrelated hosts-file content.

Do not delete the backup directory until the system has been verified and you are certain recovery is no longer required.

## What this preview does not promise

- It does not guarantee that every adult site is blocked.
- It does not prevent a local Administrator from disabling protection.
- It does not enforce URL-level or in-app content filtering.
- It does not guarantee a total-product RAM ceiling of 15 MiB. Reported CI measurements cover the FocusGuard process on a GitHub Windows runner, not the Windows DNS Client or a complete product.
- It has not passed physical-laptop, power-loss, full DNS performance, independent security audit, or real AppLocker enforcement validation.

See [security posture](SECURITY-POSTURE.md), [adult blocklist details](ADULT-BLOCKLIST.md), and [release gates](RELEASE-CHECKLIST.md).
