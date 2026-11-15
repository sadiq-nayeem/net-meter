# Implementation plan

## Scope and stop condition

Deliver Release 0.1: a real-counter floating meter using one shared core and Qt UI,
Windows/Linux adapters, deterministic tests, CI, and reproducible packaging recipes.
No history database, reports, alerts, quotas, per-process attribution, or background
service until the mandatory MVP is functional and validated. Shipping is gated by
the acceptance matrix below; implementation alone does not constitute validation.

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
The requested saved daily/monthly statistics and per-application usage are both
planned, following the MVP acceptance gate. The 0.1.2 checkpoint resolves the
observed default-meter memory miss and passes the complete hosted Windows/Linux
Debug/Release matrix. Native desktop/hardware and extended-run acceptance remain
next, before introducing a history database or per-application collector.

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
| 7 History | Not started | Future storage/history | SQLite buckets, per-interface epochs, retention/migrations | MVP validation complete |
| 8 Reports/alerts/stopwatch | Not started | Future reports/alerts | CSV, charts, quota cycles, deduplication, stopwatch tests | History schema and MVP validation |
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
before publication. Phases 7–8 remain deferred until the MVP gate passes.
