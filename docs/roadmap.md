# Feature roadmap

Work proceeds in this order. A feature is complete only when its implementation,
tests, recorded results, and relevant packaged output agree. Session statistics remain in memory; saved usage history is a separate view.

| Order | Feature | Status | Acceptance |
|---|---|---|---|
| 1 | Lightweight, reliable MVP | In progress | 0.1.2 short-run meter memory target passes after the menu-font fix; finish desktop, hardware, extended-run, and dependency checks in the implementation plan. Keep unvalidated platforms explicit. |
| 2 | Saved daily and monthly statistics | Implemented and validated in 0.2.0 | Store accepted byte deltas in SQLite; survive restarts; show daily/monthly download, upload and combined totals, charts, date ranges and per-interface filtering; export CSV; provide bounded retention and visible storage errors. |
| 3 | Per-application usage, like Android | Implemented and automatically validated in 0.3.0 | An Apps page with application identity, current download/upload rates, session/day/month totals and sorting. Validate Windows first, then implement a separate Linux collector; show unavailable capabilities honestly. |
| 4 | Billing cycles, quotas and alerts | Implemented and automatically validated in 0.3.0 | Configurable cycle dates, usage thresholds, notifications without duplication, and tests around boundary/reset conditions. Requires persistent history. |
| 5 | Reports and stopwatch | Implemented and automatically validated in 0.3.0 | Date-range reports and separately resettable timed measurements, with export and clear scope. |

## Saved history requirements

- Persist only accepted, measured traffic from the selected interface. Pauses,
  resets, suspend/resume, missing samples and interface changes must not introduce
  fabricated bytes or double counting.
- Record UTC observation intervals and interface identity; preserve core continuity barriers by storing accepted deltas only. Define local
  day/month boundaries using the query timezone, including DST; flag clock changes.
  Midnight, month/year changes, leap days and restarts have deterministic coverage.
- Batch database work on a dedicated worker; keep the GUI and sampler responsive.
  Bound queues and retention. Make failed writes, unavailable history and schema
  incompatibilities visible; never silently discard or relabel missing coverage.
- Session reset must not delete saved history. Clearing history is a separate,
  explicit operation. History starts when recording is implemented/enabled; past
  NetMeter sessions cannot be reconstructed from current adapter counters.

## Per-application requirements

- Interface counters cannot identify applications. Use separate platform collectors
  with normalized output and metadata-only accounting; no packet contents, packet
  capture, telemetry or external monitoring service.
- Investigate supported Windows attribution/event APIs and Linux accounting hooks.
  Document required permissions, coverage, overhead and supported OS versions before
  choosing the implementation. Any elevated component needs its own explicit design;
  ordinary interface monitoring must remain usable without it.
- Handle multiple processes belonging to one app, process exit/restart and PID
  reuse, TCP/UDP and IPv4/IPv6. Keep unattributed traffic and dropped-event coverage
  visible. Do not claim application totals exactly match interface/ISP totals
  without evidence, or double-count VPN encapsulation.
- Only save per-app history once application identity and accounting are validated.
  Disabled/unavailable collection must not look like measured zero traffic.

The user accepted the working Windows build for continued feature development on
2026-11-15 and requested sequential implementation. ADR 0003 records advancement
to history development while preserving outstanding platform/distribution checks
as release gates. No unperformed check is marked passed and publication remains
separately authorized.
The detailed acceptance matrix and actual outcomes remain in
[implementation-plan.md](implementation-plan.md) and [testing.md](testing.md).


0.3.0 implements the five requested roadmap slices for Windows and Linux. The
initial Windows/MSVC and Ubuntu Debug/Release CI run 43718611786 passed, including
required privileged ETW/eBPF TCP/UDP IPv4/IPv6 attribution checks. Final helper,
threshold persistence, weekly grouping and package checks are recorded in
[testing.md](testing.md). Native desktop/hardware and publication gates remain.


Final 0.3.0 code checkpoint: 70e3456. Hosted Windows/MSVC and Ubuntu Debug/Release
run 43720733775 passes, including mandatory native collector checks. Candidate
run 43720735081 passes both platforms, and the Linux AppImage is saved locally in
`dist/linux/0.3.0`. Windows ZIP/NSIS and Linux AppImage hashes and actual resource
measurements are recorded in testing.md. The five requested feature slices are
implemented; the separate native desktop/hardware/distribution gates stay open.
