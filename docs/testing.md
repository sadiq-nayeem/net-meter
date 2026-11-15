# Validation log — 2026-11-14

## 0.3.0 final candidate — 2026-11-15

Feature implementation at **70e3456** is validated by hosted run
[43720733775](https://github.com/sadiq-nayeem/net-meter/actions/runs/43720733775):
Windows/MSVC and Ubuntu Debug/Release all pass. Required Windows ETW JUnit checks
report **6 cases, 0 failures, 0 skips**; Linux's privileged cgroup-BPF test likewise
passes TCP/UDP over IPv4/IPv6, including attribution to the test executable.
Authenticated helper rejection/shutdown, independent history consumers, exact
app-history scope, weekly/year boundaries, quota integer thresholds, persisted
daily/monthly/quota warnings, deferred UI and stopwatch isolation are covered.

Local final Windows MinGW/Qt 6.8.3 Debug and Release both pass **11/11 CTest
entries**, in 25.99 and 20.89 seconds respectively. Each has 101 Qt cases: 97 pass
and four live ETW rows explicitly skip because the local token lacks permission;
the two standalone startup checks also pass. Hosted required-mode native tests,
rather than these local skips, establish actual collection on the CI hosts.

[Candidate run 43720735081](https://github.com/sadiq-nayeem/net-meter/actions/runs/43720735081)
passes both Windows and Linux packaging, including the native window tests that
failed in the superseded candidate run below. No test was disabled. The Linux
AppImage contains libbpf/libelf and Qt SQLite, passes packaged offscreen startup
and schema verification, and has been downloaded and checksum/ZIP-CRC verified.

Local outputs (generated/ignored):

- `dist/NetMeter-0.3.0/bin/netmeter.exe`, SHA256
  `aab692410c71906c41f076c8be6e513ee463aa0cc512906d1bf98f8dcce5c8f1`.
- `dist/NetMeter-0.3.0-win64.zip`, 16,914,793 bytes, SHA256
  `83aaf8d0b6300ad24e886248e1cf070c90a251f531b56deef6c82f24423df04c`.
- `dist/NetMeter-0.3.0-win64.exe` (NSIS), 13,424,553 bytes, SHA256
  `f3071c2fc7bddc69dd039b0b89a9a418be2c9ecb1884876771a01c6b00ba56c7`.
- `dist/linux/0.3.0/NetMeter-x86_64.AppImage`, 36,997,624 bytes, SHA256
  `ebb4fe2f63482dbdcbd5d28381a6df09518d03ae13f3db50e30c140e2f3f5d77`.
  Artifact 14164826136, linux-staged-candidate. The adjacent local checksum file
  uses the portable basename instead of the build runner's absolute path.

All five new Windows pages were captured from the final deployed executable using
its bundled Qt, with development search paths removed. Images are under ignored
`build/validation-v030/final/`; actual provider data was used, without seeded UI
data. ZIP CRC, package SHA256 and clean-path extracted-ZIP startup pass. The NSIS
installer was generated, not installed. Older version folders and the user's
running app were preserved.

Final default-meter resource check on this Windows host (12 logical processors,
31.69 GiB RAM), exact deployed hash above, 5-second warmup / 30-second measurement:
**45.88–46.11 MiB working set**, 13.18–13.45 MiB private commit, 0.265625 process
CPU seconds = **0.8854% of one logical processor / 0.07378% of the machine**.
Normal exit and capture passed without development Qt paths. Statistics was not
opened, app collection and background alerts/quotas were off; opening the larger
window or enabling collectors has a different resource scope. This restores the
short-run default-meter target, not extended-runtime or every-workflow acceptance.

Remaining release gates: actual Linux Wayland/X11 desktop and permission-dialog
interaction, native hardware/VPN/suspend transitions, extended runs and exact
dependency/source-provision audit. App accounting has documented attribution
limits; unavailable collection is not measured zero. No Linux desktop validation
or public release is claimed from CI/headless tests. The requested roadmap
features are implemented for both platforms; these validation gates remain open.

## 0.3.0 feature checkpoint — 2026-11-15

Added optional Windows ETW/Linux cgroup-BPF application accounting, separate saved
app history, reports/comparison/HTML and CSV, billing-cycle quotas, deduplicated
quota warnings, sustained speed/disconnect alerts, optional desktop notifications,
and an independent stopwatch with bounded laps. See app-accounting.md for scope.

Local Windows MinGW/Qt 6.8.3 Debug configured and built. `ctest --preset debug`
passed 10/10 entries in 22.94 seconds. Four native app-collector traffic rows were
explicitly skipped: StartTrace returned Windows error 5 (access denied). This is
not live collector validation. Feature boundary cases, feature-page integration,
storage/history, native window checks and history/statistics startup passed.
Hosted privileged collector checks and updated packages are pending here.

Follow-up: initial CI run 43718611786 at 6a1950b passed all four Windows/MSVC and
Ubuntu Debug/Release jobs, including mandatory native ETW/eBPF TCP/UDP IPv4/IPv6
accounting. The Linux privileged step reports 6 passed, 0 failed, 0 skipped.
Windows required-mode execution also succeeded; final CI additionally checks its
JUnit counts explicitly because console test output is not emitted on that host.

Final feature Debug checks (including weekly year-edge clipping, configurable
critical quota decisions, local peer checks, wrong-auth helper exit, disconnect
shutdown, and daily/monthly/quota warning restart/toggle persistence): 11/11 CTest
entries passed in 22.48 seconds. JUnit contains 101 Qt cases: 97 passed and four
local ETW permission skips, plus the two independent application startup checks.
Current native Windows page capture was inspected using the windows plugin;
offscreen Windows screenshots have font boxes and are not visual acceptance.

At e0f3af6, CI run 43720033602 passed Windows/MSVC and Ubuntu Debug/Release,
including mandatory native accounting. The first candidate run 43720035154 built
and smoke-tested Linux successfully, but its Windows job failed the existing
native window_input check; the separate Windows matrix passed. That candidate
workflow did not preserve the failing JUnit details. Added failure-log retention
for subsequent candidate runs; no test was disabled or silently retried.

Windows local Release passed 11/11 entries in 23.20 seconds. The first deployed
binary (SHA256 cac1a8da9e7dcbf9f117bb64cdd34c3a03bba4933587c243eb1d3600d0534c29)
started all five new pages without development Qt paths, created both schema-1
databases, and passed extracted-ZIP startup/CRC/SHA256 checks. Its default-meter
working set was 50.38–50.57 MiB, above the previous target. Consequently, inactive
feature pages are now deferred until Statistics first opens. Enabled saved quota
or alert rules still initialize immediately. The UI test checks both deferred
construction and eager background warning delivery. Updated Debug CTest passed
11/11 in 25.99 seconds; final Release/package/resource results follow below.

## 0.2.0 saved history — 2026-11-15

The user reports that the Windows build is working and explicitly requests the
remaining features sequentially. ADR 0003 records proceeding with history while
unperformed Linux/hardware/publication checks remain release gates.

Local Qt 6.8.3 / MinGW Debug and Release builds pass without new compiler warnings.
All seven CTest entries pass: 24 core, 3 provider, 19 UI, 17 history and 8 native
Windows Qt Test cases (71 total including setup/cleanup), plus separate Statistics
and History startup/capture/exit checks. Zero failures/errors/skips. Final elapsed
times: Debug 22.48 seconds, Release 20.10 seconds. Qt's SQLite runtime reports
3.49.1; Linux's packaged driver is checked separately in the candidate workflow.

History tests exercise exact UINT64_MAX accounting without floating-point storage,
minute/midnight splits, daily/monthly filters, leap/year boundaries, New York DST,
transaction rollback, ordered retry idempotency, corruption, unknown future/foreign
schemas, recorded idle zero versus absent data, retention and bucket caps, disabled
recording, bounded write-failure queues, clear/reset separation and normal-exit
flush of retried plus newer data. Sub-millisecond accepted intervals retain every
byte; their displayed duration has millisecond resolution. A sampler-owned UTC timestamp test proves delayed
GUI delivery plus a clock change does not relabel a sample's original date.
Retention changes apply even while recording is off. UI tests cover 23-hour-day
coverage, exact/injection-safe CSV, stale-response/export protection, monthly
labels, newest-first rows, controls, and visible storage failures.

The staged runtime includes Qt6Sql.dll and plugins/sqldrivers/qsqlite.dll; unused
remote SQL plugins are excluded. Native isolated launches use real Wi-Fi samples
with development Qt removed from PATH. Daily then monthly views both exit normally;
persisted totals grow across restart (RX 66,152 → 74,155 B; TX 431,895 → 433,113 B;
measured duration 20,973 → 27,974 ms). Data from prior validation launches is kept,
not replaced with synthetic demonstration history. Captures and JSON proof live
under ignored build/validation-v020. Older application folders are preserved.
An actual 0.1.2 launch against the isolated new profile left history.sqlite's SHA256
unchanged and preserved the new history preferences. Reopening 0.2.0 retained the
schema and recorded data and produced a verified dark monthly capture.

The Release candidate before the final sub-millisecond edge-case fix measured 45.58–45.75 MiB working set and
13.02–13.18 MiB private commit across 30 seconds after a five-second warmup, with
history recording active and Statistics unopened. CPU time reported no increment
in this short interval; this is not proof of zero CPU use. An earlier 0.2.0
candidate measured 0.171875 CPU seconds / 30 seconds (0.5729% of one core / 0.04774%
of this machine's 12-logical-processor capacity) and 45.57–45.74 MiB working set. These are
observational short desktop runs, not an extended-runtime or full-history-size
benchmark. Both captures and normal exit succeeded. No working-set trimming or
metric substitution was used.

Hosted validation at implementation commit 0fcc7f1 passes all four Windows/MSVC
and Ubuntu Debug/Release jobs:
https://github.com/sadiq-nayeem/net-meter/actions/runs/43702625897
Both non-publishing candidate jobs pass:
https://github.com/sadiq-nayeem/net-meter/actions/runs/43702626178
The AppImage successfully creates a schema-1 database with its bundled SQLite
driver; a separate Python SQLite check verifies the schema after headless startup; native compositor interaction
remains unvalidated. Local ZIP/NSIS SHA256 values match, the ZIP executable matches
the tested Release and staged executable, and Qt6Sql/qsqlite are present. User
history files are not included in the archive. The extracted Windows ZIP also passes CRC verification, native History startup,
normal exit and schema-1 creation using only its bundled runtime. The installer
was built, not installed.

The shipped executable's final short resource run (SHA256 in performance-shipped/
performance.json) measured 45.64–45.86 MiB working set, 13.03–13.23 MiB private commit,
and 0.453125 CPU seconds over 30 seconds: 1.5104% of one logical processor or
0.12587% of this 12-logical-processor machine's capacity. The whole-machine reading
is below 1%; a one-core interpretation is above 1% in this observation. Earlier
runs differ; no zero-CPU or universal resource claim is made. Normal timed capture
and exit pass. Extended runtime and large retained datasets remain separate tests.

## 0.1.2 MVP performance follow-up — 2026-11-15

Both requested features are explicitly queued in roadmap.md: saved daily/monthly
history, followed by per-application statistics. The MVP gate remains in effect.
The first implementation item is the open default-meter memory target.

The packaged 0.1.1 baseline on the same Windows host measured 91.57–91.59 MiB
working set over 30.015 seconds after a five-second warmup. CPU time was 0.078125
seconds (0.2603% of one logical processor / 0.02169% of 12-processor capacity).
Private commit was 32.0 MiB; it is not substituted for working set.

Qt font diagnostics showed fallback from Segoe UI. QRawFont confirmed that U+22EF
(the meter menu's mathematical midline ellipsis) is missing from that font, while
U+2026 (ordinary ellipsis) and the down arrow are supported. An isolated QLabel
probe without font preloading measured 36.61 / 78.81 / 36.66 MiB for ordinary /
midline / ordinary ellipsis runs, respectively. Font preloading altered the
behavior, so it was removed from the A/B probe. The production change uses the
ordinary ellipsis; normal font fallback for adapter names and other text stays on.
See Qt's font-matching documentation: https://doc.qt.io/qt-6/qfont.html

The staged 0.1.2 Release build measured 44.80–44.94 MiB working set and 11.79–11.91
MiB private commit over a 30.0-second interval after five seconds warmup. This
passes the <80 MiB default-meter target in this short run. CPU time reported no
increment during the interval; that is not proof of literally zero CPU use.
Statistics was constructed but not opened, matching normal meter startup. This is
not a bound on the cost of an open Statistics window, every machine, or long runs.
No working-set trimming, generated traffic, user-process termination, or measurement
metric substitution was used. The bundled runtime launched, captured real data,
and exited normally with development Qt removed from PATH.

The runtime harness now requires --executable, records its SHA256, uses unique
profiles/captures, accepts bounded timing options, reports both CPU denominators
and both memory metrics, and cleans up only its own validation child on failure.
Help, Python compilation and rejection of zero/NaN/overlong timing inputs pass.
Example (psutil installed in the local development Python environment):

```powershell
.tools/venv/Scripts/python.exe scripts/validate-runtime.py --executable dist/NetMeter-0.1.2/bin/netmeter.exe --output build/validation-v012/after
```

Logs, font probes, screenshots and measurements are ignored under
build/validation-v012. The user's existing application folders remain untouched.
The initial Debug run caught a native screen-fit assertion checking after a fixed
30 ms; the test now waits for window exposure and eventual containment, retaining
the same assertion and reporting both available/frame rectangles on failure.
The full rerun passes all five CTest entries in Debug (17.03 seconds) and Release
(15.47 seconds): 24 core, 3 provider, 17 UI and 7 native Windows cases, plus the
independent headless Statistics startup/exit check; zero failures or skips.
A second old-build run with the revised harness measured 74.96–75.13 MiB and
0.390625 CPU seconds over 30 seconds (1.3021% of one core / 0.1085% of machine
capacity). Its variation from the first baseline reinforces that these desktop
runs are observational, not a controlled cross-machine benchmark. A repeated
0.1.2 run stayed at 44.85–44.86 MiB (private commit 11.95–11.96 MiB), again reporting
no CPU-time increment in its 30-second interval. Normal capture/exit succeeded.
Final Windows ZIP and NSIS candidates have independently verified SHA256 values;
the ZIP executable matches the staged and tested Release executable.
Hosted run 43666998934 passed all four Windows/MSVC and Ubuntu Debug/Release jobs
at implementation commit 11a1aa1:
https://github.com/sadiq-nayeem/net-meter/actions/runs/43666998934
This confirms cross-platform builds/tests; it does not close the outstanding
Linux compositor, physical hardware, open-Statistics resource, or extended-run gates.

## 0.1.1 follow-up validation — 2026-11-15

The user requested Windows click-through and a full Statistics window. Changes
are described in ADR 0002. Local Qt 6.8.3 / MinGW Debug and Release builds pass.
All five CTest entries pass in both configurations: 24 core, 3 provider, 17 UI
and 7 native Windows Qt Test cases (51 total, including setup/cleanup), plus a
separate headless Statistics startup/capture/exit check. No failures or skips.
Latest CTest elapsed times: 23.51 seconds Debug and 19.52 seconds Release.

New checks cover measured-duration averages, pause/reset exclusion, the bounded
128-interface breakdown, 15-minute history capacity, hidden-window collection,
CSV escaping/units, independent Statistics input, and meter close/reopen behavior.
Native Windows tests verify WS_EX_TRANSPARENT is reversible in all three layouts,
tray menus and Statistics remain interactive, lack of tray disables the flag,
relaunch clears persisted click-through, and an oversized Statistics window fits
the available desktop. This checks native flags and application lifecycle; a
human click-through exercise on the user's desktop is still useful.

Real-data Overview and Interfaces captures use isolated profiles and the bundled
runtime with development Qt removed from PATH. One Interfaces capture timed out
during parallel packaging; two isolated reproductions completed normally. All
three page startup/exit paths now have native regression coverage. Captures and
logs are under ignored build/validation-v011. The original user process under
dist/NetMeter was not stopped or overwritten. New candidates use
dist/NetMeter-0.1.1 and NetMeter-0.1.1-win64 ZIP/NSIS filenames.

A shutdown defect found during capture was fixed: ignoring the meter's close
event stopped QApplication's close-all-windows sequence before it could close
the independent Statistics window. Accepted close events hide reusable widgets,
while quitOnLastWindowClosed(false) preserves monitoring during ordinary closes.

Follow-up theme regression: an explicit Light theme previously reused the cached
system palette, which could be dark. Both palettes are now explicit, native Qt 6.8
scheme hints follow the choice, and both windows derive their colors from the
application palette. A rendered-pixel regression switches Dark/Light twice with
an originally dark system palette.

Hosted run 43628327307 passed Ubuntu Debug/Release and Windows/MSVC Debug.
Windows/MSVC Release hit the eight-second first native capture deadline; the
remaining native cases passed. The exact delay was not established. Native
captures now allow 20 seconds and report child initialization/capture/shutdown
milestones on failure; all assertions remain enabled. The total suite deadline
covers three such launches. This does not establish a specific root cause.

Commit fbc5e16 passed all four hosted Windows/MSVC and Ubuntu Debug/Release jobs:
https://github.com/sadiq-nayeem/net-meter/actions/runs/43629251201
The updated non-publishing candidate workflow also passed both platforms:
https://github.com/sadiq-nayeem/net-meter/actions/runs/43629385756
The Linux job includes packaged AppImage headless startup; compositor behavior
remains unvalidated. Local final light/dark Statistics captures use real Wi-Fi
samples and exit normally with only the bundled Qt runtime on PATH. Both Windows
ZIP/NSIS SHA256 files match; the ZIP executable matches the tested Release build.

The downloaded 0.1.1 AppImage is verified locally at
dist/linux/0.1.1/NetMeter-x86_64.AppImage: 35,731,960 bytes, ELF x86-64 /
AppImage type 2. Its SHA256 matches the workflow checksum:
`204a39eb6ebe0928a2f6fae30b8da1659280517f6cb3bf9de93b9cbd7f8eba54`.

This update provides in-memory session statistics and CSV. Persistent daily/monthly
history remains planned. The 0.1.0 resource measurements below have not been
repeated for the expanded 0.1.1 window and must not be treated as new measurements.

## Initial 0.1.0 validation

## Environment and reproduction

Windows 11 x64 (kernel build 26300), Intel Core 7 150U, 12 logical processors,
31.69 GiB RAM. Python 3.11.9, CMake 4.4.4, Ninja 1.13.2, Qt 6.8.3, MinGW GCC
13.1.0. Tools are local under ignored .tools. Git was initialized in the empty
workspace. The initial implementation was validated locally before the user
authorized committing and pushing to the private GitHub repository.

Dot-source scripts/dev-env.ps1, build Debug/Release presets and run CTest. Windows
full suites require normal named-pipe permissions: the sandbox denied QLocalServer
listener creation, so they were run outside it. This was not bypassed by removing
the single-instance check. Tests use temporary preferences and lock directories.
Login startup was not enabled on the user's system.

WSL/Linux is not installed locally. Following push authorization, the private
repository is https://github.com/sadiq-nayeem/net-meter. The first hosted CI run
passed all four Windows/MSVC and Ubuntu Debug/Release jobs. The latest code commit
594be81 also passed all four jobs:
https://github.com/sadiq-nayeem/net-meter/actions/runs/43609467480

## Executed results

| Check | Result | Evidence / limitation |
|---|---|---|
| Windows Debug and Release builds | Pass | Local MinGW and hosted MSVC 2022; application and all test targets |
| Debug and Release CTest | Pass | core, provider and UI suites; XML logs under build/{debug,release}/*-results.xml |
| Rate/selection/session logic | Pass | Idle/burst/jitter, 64-bit boundaries, zero/backward time, decrease/reset/wrap, adapter switching, invalid/missing counters, disconnect/reconnect, pause/resume, reset, saturation |
| Suspend timing | Pass, simulated | Excessive steady-time gap and boot-time/steady-time divergence; actual suspend hardware test pending |
| Graph bounds/gaps | Pass | 256 cap, 60-second pruning, pixel assertions for explicit invalid and missing intervals, clear on adapter identity changes |
| Preferences/layout/recovery | Pass | Roundtrip/corrupt bounds, all three layouts at 1.5 font scale, long names, missing pinned adapter, offscreen/oversized geometry, show/hide |
| Worker/lifecycle | Pass | Timer on worker thread, pause/resume; actual second process activates primary and exits |
| Tray menu/fallback wiring | Pass | Pause/settings/statistics/exit/adapter signals and availability-dependent hide action |
| Live Windows provider | Pass | Unique GUIDs, valid monotonic timestamps, actual 64-bit counters and operational state; default route selects Wi-Fi |
| Staged runtime startup | Pass | Development Qt/MinGW removed from child PATH; bundled libraries/plugins load; real-data capture and normal timed shutdown |
| Visual captures | Pass | Inspected light/dark graph, mini, vertical, settings and session-statistics PNGs in build/validation at 125% desktop scaling |
| Native mouse/tray interaction | Pending | Computer-use app access approval timed out; Qt tests/captures do not prove native drag/resize/tray behavior |
| Linux core/provider compilation | Pass, cross-target only | Verified official Zig 0.14.1; all four core units and LinuxNetworkProvider.cpp compile to Linux x86-64 objects without warnings |
| Full Linux app / CTest | Pass | Hosted Ubuntu 24.04 Debug/Release builds, all CTest suites and offscreen application startup checks |
| X11 / Wayland / GNOME / KDE | Pending | Capability gating implemented; no local compositor |
| Windows packaging | Pass | CPack ZIP, NSIS 3.13 installer and SHA256 candidates; installer not installed on user's system |
| Linux AppImage | Pass, headless startup | Built on Ubuntu 24.04 with X11/offscreen/Wayland client plugins; packaged startup check passes; compositor interactions pending |
| Login startup | Pending | Run/XDG implementation, AppImage outer path handling; integration not enabled on user's system |
| Hardware / extended run | Pending | Ethernet/VPN, physical disconnect, actual suspend, monitor unplug and long runtime |

Linux cross-compile command: `zig c++ -target x86_64-linux-gnu -std=c++20 -Wall
-Wextra -Wpedantic -Isrc -c SOURCE -o OBJECT`. Windows also has a Qt-free
core/provider CMake configuration with app/testing disabled.

Expected offscreen warnings report unsupported opacity, size-hint propagation and
raising, plus no bundled font directory on Windows. Native captures successfully
use system fonts. Qt deployment reports absent translations and optional DX
compiler files; the English-only raster Widgets runtime launched successfully.
No Vulkan features are used. These warnings are not desktop compatibility proof.

Final totals: 21 core, 3 provider and 12 UI Qt Test cases, including setup/cleanup:
36 per configuration, zero failures/skips. Final CTest times: 2.09 seconds Debug,
1.26 seconds Release.

Final package verification also passed: independently recomputed ZIP/installer
SHA256 values match their checksum files; the ZIP contains its required Qt DLLs,
qwindows plugin and LGPL text. The extracted ZIP app launched and exited normally
with development Qt removed from PATH. Python validation/packaging scripts parse
successfully; source/test/config trailing-whitespace checks found no issues.

## Hosted candidate packaging follow-up

Commit 594be81 passed the complete Ubuntu/Windows Debug/Release CI matrix and
both candidate packaging jobs:
https://github.com/sadiq-nayeem/net-meter/actions/runs/43609472484

The first AppImage built but failed packaged startup because linuxdeploy included
only xcb. The fix explicitly adds offscreen and Wayland platform plugins plus
Wayland client integration plugins and their dependencies. The corrected AppImage
passes `QT_QPA_PLATFORM=offscreen APPIMAGE_EXTRACT_AND_RUN=1 ... --smoke-test` on
Ubuntu 24.04. The Linux artifact is available in that run and copied locally under
dist/linux with a verified SHA256. This proves packaged startup, not actual
GNOME/KDE/X11/Wayland desktop behavior. No GitHub release was published.

Verified local AppImage: 35,678,712 bytes; SHA256
`a16ceaa12deca4d09b35c2a63a7714fa0236093a548b24baa2e236a3273d3bb5`.
ELF x86-64 and AppImage type-2 headers were checked after download. The local
checksum file uses a portable filename for `sha256sum -c` on Linux.

## Windows counter comparison

Read-only Get-NetAdapterStatistics snapshots bracket a six-second netmeter_probe
run. Wi-Fi results:

| Source | Received before | Received after | RX delta | TX delta |
|---|---:|---:|---:|---:|
| Windows command (wider window) | 1,462,938,626 | 1,462,940,256 | 1,630 B | 653 B |
| NetMeter provider (six seconds) | 1,462,938,626 | 1,462,940,120 | 1,494 B | 567 B |

The first counters match exactly. The final Windows command follows the final
provider read; its extra 136 RX / 86 TX bytes are consistent with the wider window.
This demonstrates real counter agreement, not exact instantaneous rate agreement.
Raw JSON and seven probe rows are in ignored build/validation. No traffic was
generated to inflate a demo.

## Measured resources

scripts/validate-runtime.py launched the staged Release app, warmed up five seconds,
then collected six working-set samples over 30.016 seconds at the default 1000 ms
interval. Normal timed capture/exit succeeded. Other desktop applications were
running; this is an observational short run, not a controlled benchmark.

- CPU: 0.5625 CPU seconds; 1.874% of one logical processor, or 0.156% of this
  12-logical-processor machine's total capacity. State the denominator when comparing.
- Working set: 85.26–85.72 MiB (85.26, 85.58, 85.72, 85.72, 85.72, 85.72).
- Total-capacity CPU is below 1%; a one-core interpretation exceeds that target.
  Working set **misses the <80 MiB target**. No trimming or substitution of private
  memory for working set was used to disguise this result.
- Bounded graph storage is tested. Short-run stability does not prove absence of
  all leaks; extended runtime and profiling remain open.

## Release gate

This is a candidate, not a fully validated 0.1 release. Hosted Windows/MSVC and
Ubuntu builds/tests pass. Test real desktop/tray/window/login behavior, hardware
transitions and extended runtime. Profile the memory miss. Complete the
exact Qt/runtime/plugin license inventory and corresponding-source provision
before distributing. Only then accept the MVP and proceed to history/reports/alerts.
