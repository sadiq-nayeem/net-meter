# Product specification

Release 0.1 implements a compact independent network meter, not a DU Meter clone.
One selected interface supplies real RX/TX byte counters. Automatic selection
prefers an operational default route, then an operational non-loopback interface.
Manual selection remains pinned even if unavailable. All exposed adapters remain
selectable, including loopback, VPN and virtual links.

Default interval 1000 ms, configurable 500–2000 ms. Binary bytes (KiB/s, MiB/s)
or decimal bits (kbit/s, Mbit/s). Explicit warmup/disconnected/paused/error states.
No synthetic demonstration traffic. Session elapsed includes paused time; transfer
totals exclude pauses and discontinuities. Reset clears totals and the baseline.

Graph, horizontal mini and stacked vertical layouts share settings. The 60-second
graph uses blue download and green upload defaults with automatic or fixed B/s
scale. Dark/light/system themes, font scaling, opacity, resize, drag, lock, tray,
settings and session statistics are MVP features. Unsupported Wayland operations
are explained and disabled. If a tray is unavailable the window stays reachable
and its context menu provides settings, statistics and exit.

Autostart is disabled by default. One process per user owns monitoring; subsequent
launches activate it. Preferences and saved history survive restarts; current-session totals do not.

Planned, in the order specified by [roadmap.md](roadmap.md): saved daily/monthly
statistics across restarts, then per-application usage with platform-specific
collectors. Saved history is implemented in 0.2.0; 0.3.0 adds optional native app accounting, weekly grouping, quotas/alerts, reports and stopwatch on both platforms. Ordinary interface counters
cannot attribute bandwidth to processes. ADR 0003 records continued feature development after the user accepted the Windows build; outstanding release checks remain explicit.

Release 1.0: SQLite history with retention and aggregation; charts/CSV, throttled
alerts, billing-cycle quotas, stopwatch and explicit multi-interface policy.
Later candidates: connections, panels/taskbar, forecasting and optional services.
