# Feature roadmap

Work proceeds in this order. A feature is complete only when its implementation,
tests, recorded results, and relevant packaged output agree. Existing statistics
remain session-only until persistent history is delivered.

| Order | Feature | Status | Acceptance |
|---|---|---|---|
| 1 | Lightweight, reliable MVP | In progress | 0.1.2 short-run meter memory target passes after the menu-font fix; finish desktop, hardware, extended-run, and dependency checks in the implementation plan. Keep unvalidated platforms explicit. |
| 2 | Saved daily and monthly statistics | Planned; depends on MVP acceptance | Store accepted byte deltas in SQLite; survive restarts; show daily/monthly download, upload and combined totals, charts, date ranges and per-interface filtering; export CSV; provide bounded retention and visible storage errors. |
| 3 | Per-application usage, like Android | Planned; depends on validated collection design and saved history | An Apps page with application identity, current download/upload rates, session/day/month totals and sorting. Validate Windows first, then implement a separate Linux collector; show unavailable capabilities honestly. |
| 4 | Billing cycles, quotas and alerts | Planned | Configurable cycle dates, usage thresholds, notifications without duplication, and tests around boundary/reset conditions. Requires persistent history. |
| 5 | Reports and stopwatch | Planned | Date-range reports and separately resettable timed measurements, with export and clear scope. |

## Saved history requirements

- Persist only accepted, measured traffic from the selected interface. Pauses,
  resets, suspend/resume, missing samples and interface changes must not introduce
  fabricated bytes or double counting.
- Record UTC observation intervals and interface/continuity identity. Define local
  day/month boundaries and timezone/DST/clock-change behavior before the schema is
  finalized. Test midnight, month/year changes, leap days and restarts.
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

This roadmap does not waive the MVP gate in AGENTS.md or authorize publication.
The detailed acceptance matrix and actual outcomes remain in
[implementation-plan.md](implementation-plan.md) and [testing.md](testing.md).
