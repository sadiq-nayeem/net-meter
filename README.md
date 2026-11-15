# NetMeter

A lightweight, independently implemented Windows/Linux bandwidth meter written
in C++20 and Qt 6 Widgets. Measures actual interface byte counters without packet
capture, telemetry or DU Meter components. Ordinary interface monitoring requires no administrator privileges.

MVP implementation is under validation. See [implementation status](docs/implementation-plan.md)
and [executed test results](docs/testing.md); Linux desktop compatibility and release
readiness must not be inferred from the presence of CI or packaging files.

Version 0.3.0 adds Applications, Reports, Data plan, Alerts and Stopwatch pages
in the full Statistics window on Windows and Linux. Saved history now also has
weekly grouping. Application accounting is optional and requests OS permission;
its saved day/month ranges stay separate from interface totals. See
[accounting permissions and coverage](docs/app-accounting.md).

Version 0.2.0 adds **Saved history** to Statistics: daily/monthly charts and totals,
date/interface filters, history CSV, recording controls, and 30–1095-day retention
(default 365 days). Data survives restarts; session reset keeps saved history.
Recording begins with this version and cannot reconstruct older NetMeter sessions.

Version 0.1.2 fixes costly Windows menu-font fallback; the measured default-meter
working set was about 45 MiB on the test machine. The 0.3.0 default-meter check is 45.88–46.11 MiB; see the validation log for scope.

The ordered [feature roadmap](docs/roadmap.md) includes saved daily/monthly history
and per-application usage statistics. Outstanding platform and distribution checks remain release gates.

Features: graph/mini/vertical layouts, 60-second traffic graph, manual/default-route
interface selection, binary bytes or decimal bits, session totals/peaks, pause,
themes/colors/opacity/font scaling, frameless drag/resize, settings, tray/fallback,
single-instance activation and optional per-user login startup.

Version 0.1.1 adds a normal, resizable Statistics window with Overview, Interfaces
and Recent Activity pages, measured-time averages and peaks, coverage, a 1/5/15-minute
live graph and CSV export. Data is kept for the running session; daily/monthly
persistent history is available separately in 0.2.0.

On Windows, enable **Click-through meter** in the tray, Statistics → View, or
settings. It requires a usable tray. Turn it off from the tray or Statistics, or
launch NetMeter again to restore interactive input. Statistics remains interactive.
Enable **Always on top** as well when you want the meter to stay above other apps.
Other platform backends show click-through as unavailable.

The runnable Windows 0.3.0 candidate is
`dist/NetMeter-0.3.0/bin/netmeter.exe`; ZIP and NSIS installer candidates are in
`dist/`. They include the Qt runtime. Publication is still gated by the remaining
validation and dependency audit. The older application folders are preserved.
Exit a running older version before launching the new build; single-instance activation otherwise shows the existing process.

Updated Linux x86-64 AppImage and Windows packages are built as private
[candidate workflow artifacts](https://github.com/sadiq-nayeem/net-meter/actions/runs/43720735081).
The Linux 0.3.0 candidate is kept in `dist/linux/0.3.0/`, with its SHA256 file. Generated packages and local tools are excluded from Git.
After copying the AppImage to Linux, run `chmod +x NetMeter-x86_64.AppImage` and
`./NetMeter-x86_64.AppImage`. Ubuntu builds/tests and packaged headless startup
pass; native Wayland/X11 desktop validation remains pending.

## Build

Requires CMake 3.24+, C++20 compiler and Qt 6.4+ Core, Gui, Widgets, Network, SQL (SQLite driver) and
Test development libraries. Tested local toolchain: Qt 6.8.3 / MinGW 13.1.

Windows local setup (all tools kept inside ignored `.tools`):

```powershell
python -m venv .tools/venv
.tools/venv/Scripts/python -m pip install aqtinstall==3.3.0 cmake ninja
.tools/venv/Scripts/python -m aqt install-qt windows desktop 6.8.3 win64_mingw -O .tools/Qt --archives qtbase
.tools/venv/Scripts/python -m aqt install-tool windows desktop tools_mingw1310 qt.tools.win64_mingw1310 -O .tools/Qt
. ./scripts/dev-env.ps1
cmake --preset debug
cmake --build --preset debug --parallel 4
ctest --preset debug
./build/debug/netmeter.exe
```

MSVC 2022 is also supported: use a matching Qt `msvc2022_64` build, set
`CMAKE_PREFIX_PATH`, and configure with Visual Studio 17 2022 / x64. Do not mix
MinGW and MSVC Qt libraries.

Ubuntu 24.04:

```sh
sudo apt-get install build-essential cmake ninja-build qt6-base-dev qt6-base-dev-tools qt6-wayland libqt6sql6-sqlite libgl1-mesa-dev libxkbcommon-dev clang libbpf-dev libelf-dev pkg-config
cmake --preset debug
cmake --build --preset debug --parallel 4
ctest --preset debug
./build/debug/netmeter
```

Use the `release` preset for an optimized build. A Qt-free core/provider build is
also available with `-DNETMETER_BUILD_APP=OFF -DBUILD_TESTING=OFF`.

## Controls and accounting

Drag the meter to move it, use borders/the bottom-right grip to resize, and
right-click anywhere for layouts, settings, adapter selection, pause, session
statistics and exit. The graph header also has a menu button. `Ctrl+,` opens
settings; `Ctrl+Q` exits. A tray icon is provided where supported. Without a tray,
hiding is disabled and closing exits. A second launch shows the existing meter.

Only one interface is counted. VPNs, virtual adapters and local traffic can differ
from ISP-billed usage. Missing/reset/disconnected/paused samples and excessive
gaps are not charged to the session or drawn as valid graph data. Session duration
includes pauses; totals last until reset or exit. Rates use actual elapsed monotonic
time. The next sample after any continuity break establishes a fresh baseline.

Wayland delegates movement/resizing to the compositor and disables exact position
restore, position lock and always-on-top. Tray and opacity support vary by desktop.
See [platform limitations](docs/platform-support.md).

## Packaging and license

[Windows ZIP/NSIS](packaging/windows/README.md) and
[Linux AppImage recipe](packaging/linux/build-appimage.sh) are supplied.
The manually triggered release workflow builds candidates without publishing.
MIT covers application source. Dynamic Qt and runtime dependencies carry separate
obligations; read [third-party notices](THIRD_PARTY_NOTICES.md) before distribution.
History, application usage, reports, alerts, quotas and stopwatch are implemented for the 0.3.0 candidate. Formal release acceptance remains gated by the checks above.

## Saved history storage

History uses `history.sqlite` in Qt's per-user local application data directory,
or in the directory passed to `--data-dir`. Exit NetMeter before copying the
database for backup. Live backups require a SQLite-aware backup or consistent
snapshot that includes its WAL; copying the database alone is insufficient.
Older builds ignore the file. Clear saved history is separate from Reset session.
Recent uncommitted traffic may be lost on an unexpected shutdown. Recording gaps
and clock corrections are shown explicitly; these counters are not ISP billing
records. Per-app usage uses a separate `app-usage.sqlite`; back it up with the same care.

## Statistics tools

- **Applications:** explicitly Start collection; Windows may prompt through UAC,
  Linux through polkit (`pkexec`). A compatible Linux cgroup v2/BTF kernel is
  required. Sort session rates/totals, choose saved daily/monthly/custom ranges,
  export CSV, and stop collection independently. Unattributed traffic stays visible.
- **Reports:** choose dates and interface scope, compare the preceding range,
  inspect daily coverage and charts, and export CSV or a standalone HTML report.
- **Data plan:** enable a GB allowance, billing day, download/upload metric and
  interface scope. Configure early/critical percentages. Remaining usage is an
  estimate from recorded samples, not an ISP allowance.
- **Alerts:** configure sustained speed, daily/monthly usage thresholds, optional
  connection loss and cooldown. Desktop notifications are off by default; alerts
  also stay in a local list with CSV export. Period warnings survive restarts.
- **Stopwatch:** Start/Pause/Resume/Reset, byte totals, measured averages, coverage,
  up to 32 cumulative laps and CSV. Elapsed includes network gaps while running;
  stopwatch state resets on exit without erasing saved history.

Global history recording and retention also apply to app history. Collection
starts only when requested; historical per-app data cannot be recovered from
ordinary interface counters. Native UAC/polkit, Wayland/X11 desktop behavior,
VPN/hardware transitions and extended resource validation remain separate checks.
