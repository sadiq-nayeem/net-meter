# Architecture

`INetworkProvider::snapshot()` returns a coherent collection of adapters, counters,
a preferred default-route adapter, and a diagnostic. Each counter has a monotonic
timestamp and adapter ID. One snapshot avoids repeated OS dumps per sample.

Windows uses GetIfTable2 and GUID identities; routes use GetIpForwardTable2 for
IPv4 and IPv6 and include interface metrics. Linux uses unprivileged NETLINK_ROUTE
RTM_GETLINK / IFLA_STATS64 and route dumps. Linux identity combines index, name,
and link address; no claim of persistence across recreated interfaces is made.
Failures invalidate continuity instead of reporting zero traffic as a measurement.

The pure C++ `RateCalculator` owns counter continuity. `AdapterSelector` chooses
one interface (manual never silently falls back). `SessionTracker` accumulates only
accepted integer deltas. `TrafficSampler` orchestrates these on a QThread using a
QTimer. Provider calls and bounded netlink receives never run in the UI thread.

Sampling uses steady_clock. A gap exceeding max(5 seconds, 3 sample intervals),
counter decrease, interface change, invalid interval, disconnect, or pause resets
the baseline. Baseline samples are explicitly invalid; no rate or session charge
is fabricated for unobserved periods. Undetectable device counter resets that
already exceed the previous value remain a limitation of cumulative counters.
Providers also include suspend-aware boot uptime (GetTickCount64 / CLOCK_BOOTTIME).
If that advances more than steady_clock by over one second, the next reading is a
gap. This handles suspend on Linux where CLOCK_MONOTONIC excludes sleeping time.

The Qt UI receives one normalized update with adapters, rates, and session state.
Numeric labels and QPainter graph share this data. History is bounded by 60 seconds
and a hard 256 sample cap. Paths break on invalid points and excessively spaced
timestamps. Rendering is triggered by samples and window/exposure events.
Changing the actual selected adapter clears the graph instead of relabeling old
traffic as belonging to a new interface. Light mode darkens configured series hues
to maintain contrast against its background.

Preferences use versioned QSettings keys. Current session totals are in-memory.
Future SQLite history must use wall-clock bucket timestamps alongside interface
identity, epoch and accepted deltas, transaction batches on a separate worker,
bounded retention and migrations. Raw infinite high-frequency storage is excluded.

Single-instance activation uses a per-user local server and a lock. The primary
process owns the lock and removes stale endpoints only while holding it. Secondary
instances send a show request; a failed connection never creates a second sampler.
The primary acknowledges activation before a secondary reports success. Tests use
a real second process, since synchronous same-thread pipe clients block the server.

Platform desktop adapters own autostart. Qt window flags implement Windows/X11
topmost requests. Wayland position restoration and forced stacking are disabled;
system move/resize delegates to the compositor. Geometry is clamped to a visible
screen on startup and after screen changes. No usable tray means no hide-to-tray.

No packet capture, administrator privileges, data upload, or external monitoring
services. Interface counters include LAN and encapsulation; they are not billing
records and are never indiscriminately summed.
