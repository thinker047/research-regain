# Memory and performance budget

## The 15 MB requirement needs a boundary

A target of less than 15 MB RAM for the **entire product** (UI + service + driver + runtime + caches) is not a responsible promise before implementation and measurement. Kernel pool, mapped pages, shared libraries, and working-set trimming complicate simple process totals.

Treat 15 MB as an aspirational budget for the always-on **user-mode enforcement core**, measured separately from UI and kernel allocations. Publish both private bytes and working set; report peak and steady-state.

## Proposed budget (hypothesis, not measurement)

| Component | Budget hypothesis |
|---|---:|
| Service code/data + policy index | 5 MB |
| IPC buffers and bounded event queue | 1 MB |
| Domain rule index / hot cache | 4 MB |
| Runtime overhead / allocator slack | 3 MB |
| Reserve | 2 MB |
| **Core total target** | **15 MB** |

Large blocklists can exceed this budget. Use compact normalized suffix structures, memory-mapped read-only datasets only after measurement, bounded LRU caches, and avoid retaining raw event histories. UI memory is excluded and must be reported separately.

## Measurement protocol

- Record Windows edition/build, architecture, CPU, RAM, policy-set size, number of active filters, and build configuration.
- Measure idle, active focus session, policy reload, burst traffic, sleep/resume, network switch, and long-duration soak.
- Use Windows Performance Recorder/Analyzer, Process Explorer, Performance Monitor, and driver pool counters as appropriate.
- Report private working set, working set, private bytes, commit size, nonpaged/paged pool attributable to driver, CPU, context switches, and p50/p95/p99 decision latency.
- Repeat at least five runs; report median and worst observed peak.
- Include cold start and steady-state; do not use memory trimming as a way to disguise actual allocation.
- Verify no unbounded growth under repeated policy updates and connection churn.

## Performance acceptance gates

- No blocking decision on the UI thread.
- Bounded queues and backpressure; drop diagnostics before enforcement state.
- Policy reload is atomic; no interval with unintended allow-all.
- Benchmark domain lookup at 10k, 100k, and 1M rules.
- Stress IPv4/IPv6, TCP/UDP, QUIC, DNS cache, high connection churn, and concurrent app launches.

## Initial Windows measurements (single CI host)

On 2026-12-28, the x64 Release command-line process was measured in a 15-second idle probe on a GitHub-hosted Windows runner. The latest recorded run reported **3.86 MiB peak working set** and **0.75 MiB peak private bytes**; the executable file was **306,688 bytes**. The native self-test passed. The AppLocker helper's PowerShell parser check and non-mutating self-test also passed, but the AppLocker policy-writing path was not exercised on a real client machine.

These are single-host idle observations, not laptop validation, active-session measurements, or a complete-product total. The PowerShell helper is a one-shot administrative tool, not resident; its transient memory has not been measured. Windows' Application Identity service is an OS component and is not counted as FocusGuard process memory. Keep the 15 MB product-wide target open until repeated idle/active laptop tests and full component accounting are complete.

## Adult feed validation measurement

The native `adult validate` command downloaded and streamed the 5.94 MB HaGeZi NSFW feed on a GitHub-hosted Windows x64 runner. Peak working set was **10.92 MiB** and peak private bytes were **2.14 MiB**. This includes WinHTTP and parsing, but not the final hosts-file write or the Windows DNS Client cache after installation. The executable file size for that build was 366,080 bytes. Repeat the measurements on physical laptops before treating the 15 MB target as a product guarantee.
