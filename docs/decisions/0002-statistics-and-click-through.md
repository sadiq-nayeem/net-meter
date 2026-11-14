# ADR 0002: Statistics workspace and recoverable click-through

2026-11-15, requested by the user while testing Windows.

Replace the small session dialog with an independent, normally decorated,
resizable QMainWindow. Overview contains totals, current/average/peak rates,
measured-time coverage and a 1/5/15-minute graph. Interfaces separates accepted
session accounting from clearly labeled cumulative OS counters. Recent Activity
shows the latest 120 updates; CSV exports the real session snapshot and those
updates. Data is in-memory; daily/monthly persistence remains a separate decision.

The core supplies accepted elapsed duration and per-interface session aggregates.
Averages use only measured time, excluding pause, baseline and missing intervals.
The graph retains at most 1802 samples / 15 minutes, with gaps preserved. Interface
breakdown is bounded to 128 identities and explicitly reports truncation if reached.

Use existing blue/green traffic hues, system fonts, graphite/paper backgrounds,
quiet borders and left-aligned data. A narrow navigation rail and normal window
controls provide desktop workspace behavior. Keep the chart as the visual focus;
show no fabricated history or empty future-feature tabs. Tables handle long names
and smaller windows by eliding/scrolling. Closing Statistics leaves monitoring on.

Click-through uses Qt::WindowTransparentForInput on the Windows platform plugin.
It requires an available tray and is disabled on other backends for now. Preferences
are opt-in. Tray and Statistics are independent interactive windows; a missing tray
immediately disables the option. Relaunching NetMeter also disables it before
activating the meter. This recovery invariant takes priority over saved preferences.

Reference: https://doc.qt.io/qt-6/qt.html#WindowType-enum
