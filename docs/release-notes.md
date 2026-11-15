# NetMeter candidates

## 0.2.0 saved usage history

- Added Statistics → Saved history: daily/monthly grouping, local calendar dates,
  interface/date filters, recorded-traffic charts, measured coverage and exact CSV.
- Saved usage survives restarts; session reset preserves history. Recording and
  retention controls are separate from an explicitly confirmed clear-history action.
- Bounded SQLite storage runs on its own thread, with exact integer bytes, atomic
  retry protection and a normal-exit flush. Missing data and storage errors remain
  visible. Calendar allocation uses sampler timestamps and flags clock adjustments.
- Includes the Qt SQLite driver in portable packages. Older session-only versions
  leave the new database alone; unsupported future schemas are not overwritten.
- History starts with this version. Per-app accounting is next and is not included.
  Remaining desktop/hardware/license checks still gate public release.

## 0.1.2 MVP performance update

- Avoided a costly Windows font fallback triggered by the meter menu glyph. The
  measured default-meter working set stayed near 44.9 MiB, versus roughly 75–92 MiB
  across old-build observations on the test machine; extended runtime and other desktops remain separate acceptance items.
- Runtime measurements now identify the exact executable and use isolated profiles.
- Native geometry tests wait for window exposure and settled frame bounds.
- Added the ordered roadmap with explicit daily/monthly history and per-app usage
  requirements. Both remain planned behind MVP acceptance.

## 0.1.1 usability update

- Windows click-through with tray/Statistics controls, startup/tray-loss guards,
  and second-launch recovery. Disabled on other platform backends.
- Replaced the popup session dialog with a normal, resizable Statistics window:
  Overview, Interfaces and Recent Activity; real session totals, measured-time
  averages, peaks, coverage and 1/5/15-minute charts; CSV export.
- Bounded recent samples and interface breakdown; clear system-counter labels.
- Normal exit works with Statistics open; closing Statistics keeps monitoring on.
- Persistent daily/monthly usage remains planned.

## Initial 0.1.0 candidate

Independent C++20/Qt 6 meter with actual IP Helper/rtnetlink counters, one-interface
accounting, monotonic and suspend-aware sampling, bounded gap-aware graph,
graph/mini/vertical layouts, themes/preferences, session statistics, tray/fallback,
single-instance activation and opt-in per-user login startup.

Windows MinGW/MSVC and Ubuntu Debug/Release builds/tests pass. Windows ZIP/NSIS
candidates are built locally and in CI; no release is published. Native Linux
desktop validation remains pending; the Linux AppImage builds and passes its
packaged headless startup check. Short-run Windows
working set (85.7 MiB peak) misses the 80 MiB target. See testing.md for acceptance
results and limitations. History, reports, alerts and quotas remain deferred.
