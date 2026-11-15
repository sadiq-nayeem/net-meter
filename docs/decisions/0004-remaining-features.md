# ADR 0004: Remaining desktop features on both platforms

Accepted for development 2026-11-15. The user explicitly requested all remaining
roadmap features for both Windows and Linux. Continue from ADR 0003 through app
accounting, billing quotas/alerts, reports and stopwatch. This authorizes feature
development and private-repository checkpoints, not public release or invented
desktop acceptance.

Choose separate metadata-only native collectors: private ETW system logging on
Windows and cgroup v2 BPF accounting on Linux. Ordinary interface monitoring stays
unprivileged. Collection is opt-in for the current run, and the privileged helper
has no settings, persistent service or packet payload access. Required privileges
and incomplete attribution are visible. Never add app bytes to interface quotas.
Keep the original database schema compatible by using a separate app history file.

Implement the shared tools in Qt/C++ so both platforms have the same UI and
accounting rules. Preserve one monitored interface at a time, as required by the
engineering guidance. Historical scope can include interfaces selected over time;
this does not enable simultaneous VPN/physical aggregation. Advanced 2.0 candidates
such as connections, taskbar/panel integration and remote services remain outside
this roadmap. Original native desktop, hardware, extended-run and distribution
license checks remain publication gates and must be reported separately.
