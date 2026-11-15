# Implementation plan

## Scope and stop condition

Deliver Release 0.1: a real-counter floating meter using one shared core and Qt UI,
Windows/Linux adapters, deterministic tests, CI, and reproducible packaging recipes.
Original MVP sequencing deferred history and later features until acceptance.
On 2026-11-15 the user reported the Windows build working and requested remaining
features sequentially. ADR 0003 records proceeding with history development while
outstanding cross-platform/hardware/distribution checks remain release gates.
Implementation alone does not constitute completed platform validation.

## Initial audit (2026-11-14)

The supplied F:/Projects/net-meter directory was empty, with no Git metadata or
existing changes. Windows host. Python 3.11 and Git available. Qt, CMake, Ninja,
MSVC, and GCC were not on PATH. WSL reports not installed. Local development tools
are being provisioned under ignored .tools without changing system configuration.
Provisioned successfully: CMake 4.4.4, Ninja 1.13.2, Qt 6.8.3, MinGW GCC 13.1,
NSIS 3.13; Zig 0.14.1 used only for Linux object compilation. These local tools
remain ignored and are unnecessary when using an existing compatible toolchain.

## Phases and dependencies

The ordered feature list and acceptance criteria live in [roadmap.md](roadmap.md).
Saved daily/monthly statistics are implemented in 0.2.0; local and hosted tests
and Windows/Linux candidate packaging pass. Per-application usage follows as its own
collector milestone. User Windows acceptance is recorded as feedback, not proof
of detailed Linux/hardware checks. The 0.1.2 memory fix remains in place.
### Requested follow-up: Windows usability (2026-11-15)

Implemented: recoverable click-through, a full Statistics window, accepted-duration
averages/coverage, bounded per-interface session accounting and recent activity,
longer live chart windows and CSV. Acceptance: no input trap, independent Statistics
window, correct pause/reset accounting, bounded memory, tested native Windows flags,
and real-data visual verification. Saved daily/monthly history is not yet included.
Local Debug/Release validation passes: 24 core, 3 live provider, 17 UI and 7 native
Windows Qt Test cases plus an independent headless Statistics startup/exit check.
The versioned 0.1.1 folder leaves the user's running 0.1.0 installation untouched.
Hosted Windows/MSVC and Ubuntu Debug/Release checks pass at fbc5e16; the Windows
and Linux candidate workflow also passes, including packaged Linux headless startup.

| Phase | Status | Tasks / files | Coverage and acceptance | Dependencies / limitations |
|---|---|---|---|---|
| 0 Audit/specification | Complete | AGENTS.md; docs/{requirements,architecture,platform-support,testing}.md; decisions/0001-mvp.md | Boundaries, risks, and acceptance recorded | Empty Windows workspace; no Linux runtime |
| 1 Bootstrap | Complete | CMakeLists.txt, presets, main.cpp, CI | Windows MinGW/MSVC and Ubuntu Debug/Release builds/tests pass; headless Linux startup passes | Real compositor behavior remains in Phase 6 |
| 2 Providers | Complete | core/INetworkProvider.h; platform/{windows,linux} | Both live provider tests pass in CI; Windows OS comparison recorded; Linux runtime counters available | Hardware/VPN transitions remain in Phase 6 |
| 3 Sampling | Complete | core/{RateCalculator,AdapterSelector,SessionTracker,SamplingEngine,TrafficSampler,SampleBuffer} | Deterministic edge cases, suspend-aware boot uptime, worker timer/session tests pass | Real hardware transitions tracked in Phase 6 |
| 4 Meter UI | Complete | ui/{MeterWindow,TrafficGraph}; storage/Settings | All layouts captured with real data; themes/settings; gap rendering and layout tests pass | Native desktop interaction and DPI matrix beyond 125% remain in Phase 6 |
| 5 Desktop integration | In progress | ui/{SettingsDialog,TrayController,SingleInstance,StatisticsWindow}; platform desktop integration | Two-process activation, recovery, tray menu signals/fallback pass; autostart implemented | Login startup, native tray/window interaction and Linux compositor tests pending |
| 6 MVP validation | In progress | tests; scripts/validate-runtime.py; docs/testing.md | Windows CTest, OS comparison and short resource measurements pass/recorded | Linux/hardware/extended runtime pending; 0.1.2 short-run meter memory target passes |
| 7 History | Complete for the requested 0.2.0 slice | storage/{HistoryTypes,HistoryStore,HistoryService}; ui/HistoryPage; tests/storage | Exact accepted deltas, UTC/calendar grouping, retention/caps, thread ownership, retries, restart and error visibility | ADR 0003; platform/distribution release gates remain |
| 8 Applications/reports/alerts/stopwatch | Implemented; automated platform and candidate checks pass in 0.3.0 | core app/stopwatch/alert models; native collectors; ui/FeaturePages; storage/Analytics | Metadata attribution, history domains, reports/export, quota cycles, persisted warning deduplication, stopwatch/laps | Native permission dialogs, desktop/hardware and publication gates remain |
| 9 Packaging | In progress | packaging; release workflow | Windows ZIP/NSIS and Linux AppImage generated in CI; packaged Linux startup passes; SHA256/license texts included | Exact dependency/source-provision audit and native desktop acceptance remain publication gates |

## Mandatory MVP acceptance matrix

Each row will receive an actual result in docs/testing.md. Pending results remain
release blockers; no invented cross-platform or performance success claims.

| Area | Acceptance |
|---|---|
| Build | Same repository builds shared core and UI on Windows x64 and Ubuntu 24.04 x64 |
| Counters | Actual 64-bit IP Helper/rtnetlink readings; stable IDs; clear operational state |
| Selection | Auto route selection, manual list, disappearance/reappearance without fallback double counting |
| Rates | Elapsed monotonic time, bounded interval 500–2000 ms, safe discontinuities |
| Session | Only valid deltas counted, reset, duration, combined totals, peaks |
| Graph | 60 seconds, bounded capacity, two configurable colors, auto/fixed scale, no gap interpolation |
| Layout | Frameless draggable/resizable graph, mini, vertical; readable high DPI |
| Appearance | Light/dark/system, opacity, font scale, context actions |
| Desktop | Recoverable hiding, tray menu/fallback, position lock, supported topmost, multi-monitor recovery |
| Lifecycle | Single instance activation, persistent versioned settings, optional per-user login startup |
| Wayland | Unsupported position/topmost disabled; compositor-driven movement/resize |
| Testing | Deterministic core, live provider, UI state/recovery tests; Windows/Linux CI |
| Performance | Record host and actual idle CPU/memory; extended run and hardware transitions pending if unavailable |
| Distribution | Independently packaged runtime; MIT application and dependency/license obligations documented |

## Phase reporting

For every completed milestone update status/files, executed checks and outcomes,
limitations, and next dependency here and in docs/testing.md. Keep untested desktop
behavior distinct from deterministic and headless validation.

### Current engineering summary

- Phase 0 complete: audit, specification, architecture, ADR, platform matrix and
  acceptance criteria created. No existing changes replaced.
- Phases 1–2 complete: Windows MinGW/MSVC and Ubuntu builds, live providers and
  automated tests pass. Real Linux compositor and hardware validation remains.
- Phase 3 complete: integer deltas precede rate conversion; missing/reset/paused/
  adapter/suspend epochs are never charged. Deterministic and worker tests pass.
- Phase 4 complete: normalized data feeds Qt/QPainter layouts, settings and session
  views. Windows captures inspected; no artificial demonstration traffic.
- Phase 5 implemented with automated proof: acknowledged two-process activation,
  per-user locking, tray controls and fallback. Native inspection timed out at app
  access approval; actual desktop interaction/startup remains to be tested.
- Phase 6: five CTest entries cover 51 Qt Test cases on Windows, including native
  flags, recovery and screen bounds. The 0.1.2 default-meter working set measures
  44.80–44.94 MiB after fixing expensive font fallback (previous 0.1.1 baseline:
  91.57–91.59 MiB). Short-run memory acceptance passes on this host; open Statistics,
  extended runs, native Linux desktops and hardware transitions remain separate.
- Phase 9: independent Windows candidates built locally; installer not installed.
  Windows and Linux candidate packaging also passes in hosted run 43609472484;
  the AppImage is available under local dist/linux. Tools/runtime are hash-pinned;
  startup verification includes the packaged offscreen plugin.

Release 0.1 is **not fully accepted**. The user authorized a push to the private
repository https://github.com/sadiq-nayeem/net-meter; hosted CI now passes. Next:
real Linux/Windows desktop/hardware tests and the exact dependency/source audit
before publication. Saved history proceeds under the latest user direction (ADR 0003); the 0.3.0 candidate implements per-app collection, quotas/alerts, reports and stopwatch under ADR 0004.

### Saved history milestone — 2026-11-15

The user reports the Windows build working and requests sequential feature
implementation. Added normal daily/monthly saved usage, date/interface filtering,
coverage, chart/CSV, local recording controls, retention and separate history clear.
Qt SQL/SQLite runs on a dedicated worker with a bounded mailbox and exact unsigned
byte storage. Sampler-owned UTC timestamps survive GUI delivery delays. Session
reset never erases saved data. Compatibility and failure tests cover schema guards,
atomic retries, limits, clock changes, DST/leap/year boundaries and normal-exit flush.
See docs/testing.md for the actual final results; no Linux compositor acceptance
or publication is inferred from these changes.

0.2.0 acceptance: 71 local Qt cases plus two startup checks pass in Debug/Release;
hosted Windows/MSVC and Ubuntu Debug/Release all pass at 0fcc7f1. Candidate Windows
and Linux packaging also pass, including creation of schema 1 from the bundled
AppImage driver. Per-application collection is now the next feature milestone.


### Remaining-feature implementation — 2026-11-15

The user requests all remaining roadmap features for Windows and Linux (ADR 0004).
Both native metadata collectors and all shared Statistics pages are implemented.
Schema-1 interface history remains compatible; app history is a separate domain.
The first cross-platform Debug/Release CI matrix and privileged TCP/UDP IPv4/IPv6
attribution tests passed at 6a1950b (run 43718611786). Final validation, package
paths and exact limitations are maintained in docs/testing.md. This is feature
implementation, not a declaration that the original MVP publication gates passed.


Final code 70e3456: full Windows/MSVC and Ubuntu Debug/Release CI 43720733775 and
Windows/Linux packaging 43720735081 pass. Required native ETW/eBPF TCP/UDP
IPv4/IPv6 attribution passes without skips. Final local Debug/Release CTest passes
11/11 entries, Windows runtime/ZIP/NSIS are generated and checked, and the Linux
AppImage is downloaded with its checksum verified. Inactive feature pages are
created on first Statistics open; enabled background quotas/alerts initialize at
startup. Default-meter memory is 45.88–46.11 MiB on the recorded short run. See
testing.md for exact evidence and the still-open manual/publication gates.
