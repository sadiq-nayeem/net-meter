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
Numeric labels and QPainter graphs share this data. The floating graph retains
60 seconds / 256 samples. The independent Statistics QMainWindow retains up to
15 minutes / 1802 samples, with 1/5/15-minute views and 120 recent activity records.
Paths break on invalid points and excessively spaced timestamps. Rendering is
triggered by samples and window/exposure events.
Changing the selected adapter clears the floating graph. The Statistics graph
covers selected interfaces over time and preserves adapter-switch gaps. Light mode darkens configured series hues
to maintain contrast against its background.

Preferences use versioned QSettings keys. Current session totals are in-memory.
Accepted interval durations feed measured-time averages, coverage and per-interface
session totals in the pure C++ SessionTracker. The breakdown retains 128 identities;
if exceeded, a visible notice and CSV note explain that overall totals remain
complete. Statistics keeps collecting bounded recent data while hidden. Resetting
the session clears its graph and activity via the normalized session start epoch.
CSV contains exact integer session bytes, rates in B/s and UTC sample timestamps;
system counters are separately labeled in the UI and never silently counted.
Saved history uses HistoryService/HistoryWorker and a Qt SQL SQLite connection
created, used and destroyed on a dedicated thread. Widgets consume HistoryResult
aggregates. A coalescing mailbox holds at most 4096 accepted intervals and one
pending query; no SQL runs under the GUI thread or sampler. Writes batch every five
seconds and flush on normal shutdown. One transaction token protects ordered retry
of an in-flight batch. Failure/backpressure is visible on the meter, tray tooltip
and Saved history page. Recovered queue loss is recorded in database metadata.

The sampler stamps normalized updates with UTC observation time before GUI delivery;
wall time never drives rates. HistoryStore schema 1 holds UTC minute/interface buckets and metadata. Byte values
are exact unsigned decimal text; additions saturate visibly instead of wrapping.
The core remains the sole owner of baseline/epoch continuity: persistence adds only
accepted deltas and never subtracts counters. Time at minute/day boundaries is
allocated proportionally with integer conservation. Local daily/monthly views
regroup UTC minutes using the current system timezone, including DST; clock jumps
are flagged. Missing periods remain unrecorded, distinct from measured idle zero.

Default retention is 365 days (30–1095 configurable), with a one-million bucket cap
and a 256 MiB SQLite page quota plus WAL overhead. Retention follows the device UTC
clock. History queries span at most three years, interface choices are limited to
256 most recently observed identities, and output rows are bounded by the date
range. Session reset preserves history. Explicit history clearing is confirmed and
resumes recording at a complete interval. Unsupported schemas fail visibly without
replacing existing tables; older session-only binaries ignore the new database.
See decisions/0003-saved-history.md for durability and rollback limits.

Single-instance activation uses a per-user local server and a lock. The primary
process owns the lock and removes stale endpoints only while holding it. Secondary
instances send a show request; a failed connection never creates a second sampler.
The primary acknowledges activation before a secondary reports success. Tests use
a real second process, since synchronous same-thread pipe clients block the server.

Platform desktop adapters own autostart. Qt window flags implement Windows/X11
topmost requests. Wayland position restoration and forced stacking are disabled;
system move/resize delegates to the compositor. Geometry is clamped to a visible
screen on startup and after screen changes. No usable tray means no hide-to-tray.
Windows click-through uses Qt::WindowTransparentForInput only when a tray is
available. Tray menus and Statistics are independent interactive windows. Losing
tray availability or launching a second instance restores interactive meter input.
Other platform backends disable click-through visibly. Ordinary window closing
hides reusable widgets; accepted close events let explicit application quit finish
when Statistics is open. The application disables implicit last-window shutdown.

Interface monitoring requires no administrator privileges, packet capture, data
upload or external service. Interface counters include LAN and encapsulation;
they are not billing records and are never indiscriminately summed.

## Application accounting and analysis tools (0.3.0)

`AppAccounting`, `Stopwatch` and `AlertRules` are pure C++ models. The optional
application collector is a separate Qt Core-only process: Windows ETW/TDH and
Linux cgroup v2/libbpf CO-RE live in separate platform units. Only an explicitly
started helper requests elevated permission. A bounded, authenticated local pipe
carries normalized deltas; OS peer identity, configuration revisions, epochs,
sequence numbers and monotonic timestamps guard scope and continuity. The GUI
retains at most 2048 application identities. Helpers never read packet payloads,
persist a service, or change traffic policy. See app-accounting.md for coverage,
privileges, attribution limits and the Linux socket-owner accounting semantics.

`app-usage.sqlite` is separate from interface history and reuses schema 1. It
contains compound interface/application identities and accepted byte deltas, not
process paths or raw events. Both databases share recording/retention preferences
but have independent clear operations. Original schema-1 files stay compatible.
History requests coalesce independently on at most eight consumer channels; app
entity summaries are bounded. Calendar grouping supports days, ISO Monday weeks
and months with date-range clipping; rates still use steady_clock exclusively.

Reports compare equal-length calendar ranges with exact CSV and self-contained
HTML/SVG exports. Quotas read interface history for explicit scope and a persisted
billing timezone; day 29–31 clamps to the month's last date. Threshold decisions
use integer arithmetic. GUI-thread QSettings persist plan/cycle delivery masks
and a bounded 200-entry alert log. Daily/monthly thresholds and quota warnings do
not re-arm merely because the app restarts, history is cleared, or tracking is
toggled. Speed alerts require sustained valid samples and a monotonic cooldown;
gaps, pause, stale updates and interface changes reset accumulation. Notifications
are opt-in, with the local alert list remaining available without a tray.

Stopwatch totals are independent of session/history reset. Only accepted intervals
fully contained after Start/Resume count; elapsed and measured coverage are shown
separately. It keeps at most 32 cumulative laps and resets on process exit.
