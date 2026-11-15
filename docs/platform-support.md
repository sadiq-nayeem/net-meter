# Platform support

| Platform | Intended behavior | Validation |
|---|---|---|
| Windows 11 x64 | IP Helper, per-user Run key, tray, native system drag/resize, topmost | Builds/tests, real-data captures, OS comparison and packaged startup pass; native interactions pending |
| Windows 10 x64 | Same code; selected Qt/toolchain support required | Not validated |
| Ubuntu 24.04 x64 X11 | rtnetlink, XDG autostart, tray when supplied by desktop, WM topmost hints | Full Debug/Release builds, live provider/CTest and offscreen startup pass; actual desktop unvalidated |
| Ubuntu Wayland | rtnetlink; compositor-driven drag/resize; saved size only | No local Wayland compositor |
| KDE / GNOME | Tray support depends on desktop/extensions; visible fallback always available | Manual desktop tests pending |

Wayland disables exact position restore, position lock and always-on-top options.
Click-through is currently Windows-only and requires a usable system tray. The
Statistics window remains interactive and uses ordinary native window chrome.
On Wayland its saved size can be restored; saved absolute position is not forced.
It does not attempt compositor-specific security workarounds. Opacity is a request
and depends on compositor support. X11 stacking hints also remain WM requests.
Monitor removal clamps visible geometry on supported positioning platforms.

Linux requires 64-bit interface statistics (available on supported target kernels).
No root permission is needed for interface monitoring. VPN split-default routes (/1 rather than /0), policy
routing tables and simultaneous IPv4/IPv6 routes can make automatic selection an
approximation; manual selection is authoritative. Linux IDs may change when links
are recreated. No ARM-specific assumptions are intended, but ARM64 is untested.
Multipath routes without a single RTA_OIF also use automatic-selection fallback.


Optional per-app collection in 0.3.0 uses elevated ETW on Windows and cgroup v2
BPF/libbpf on Linux. Runtime capability and permission failures are visible and do
not disable ordinary monitoring. See [app-accounting.md](app-accounting.md).
Shared reports, billing cycles, alerts, saved app ranges and stopwatch are Qt
Widgets on both platforms. Hosted live collector tests pass for TCP/UDP and
IPv4/IPv6; these do not prove native desktop permission dialogs or compositor UI.
