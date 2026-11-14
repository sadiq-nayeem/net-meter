# Validation log — 2026-11-14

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
