# Validation log — 2026-11-14

## Environment and reproduction

Windows 11 x64 (kernel build 26300), Intel Core 7 150U, 12 logical processors,
31.69 GiB RAM. Python 3.11.9, CMake 4.4.4, Ninja 1.13.2, Qt 6.8.3, MinGW GCC
13.1.0. Tools are local under ignored .tools. Git was initialized in the empty
workspace. No commit, push or publication was performed.

Dot-source scripts/dev-env.ps1, build Debug/Release presets and run CTest. Windows
full suites require normal named-pipe permissions: the sandbox denied QLocalServer
listener creation, so they were run outside it. This was not bypassed by removing
the single-instance check. Tests use temporary preferences and lock directories.
Login startup was not enabled on the user's system.

WSL/Linux is not installed. Hosted CI was not triggered: no remote was supplied,
and pushing was not authorized. CI configuration is not evidence of CI success.

## Executed results

| Check | Result | Evidence / limitation |
|---|---|---|
| Windows Debug and Release builds | Pass | CMake + MinGW, application and all test targets |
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
| Full Linux app / CTest | Pending | Ubuntu CI configured; object compilation does not prove Qt linking/runtime |
| X11 / Wayland / GNOME / KDE | Pending | Capability gating implemented; no local compositor |
| Windows packaging | Pass | CPack ZIP, NSIS 3.13 installer and SHA256 candidates; installer not installed on user's system |
| Linux AppImage | Pending | Pinned tools, checksum-verifying fetch script, AppDir recipe and manual workflow; not executed locally |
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

This is a functional Windows candidate, not a fully validated 0.1 release. Run
hosted Windows/MSVC and Ubuntu builds, real desktop/tray/window/login behavior,
hardware transitions and extended runtime. Profile the memory miss. Complete the
exact Qt/runtime/plugin license inventory and corresponding-source provision
before distributing. Only then accept the MVP and proceed to history/reports/alerts.
