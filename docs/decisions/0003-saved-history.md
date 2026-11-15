# ADR 0003: Saved usage history

Accepted for development 2026-11-15. The user reported that the Windows build is
working and explicitly asked to implement the remaining features sequentially.
Proceed with saved history as the next development milestone. Unverified Linux
desktop, hardware, extended-run and distribution checks remain release gates;
this decision neither marks them passed nor authorizes publication.

Use Qt SQL's SQLite driver on a dedicated storage thread. The existing pure C++
sampler still owns continuity and rates. Persist only its accepted integer deltas;
never recover a baseline from saved counters or subtract between historical rows.
Adding accepted deltas across continuity epochs is safe; raw counter subtraction
across epochs remains forbidden. Session reset does not clear saved history.

The sampler stamps UTC before GUI delivery, so queued updates retain their date
even if the UI is delayed. Store UTC minute/interface aggregates, exact unsigned decimal byte strings, measured
milliseconds and uncertainty/capping flags. SQLite's INTEGER is signed, so byte
counts must not be converted through floating point or signed 64-bit storage.
Split intervals at UTC minute boundaries with exact integer conservation. Calendar
views use the query's current system timezone, including DST. Splits across a
calendar boundary are proportional estimates within the measured interval.
Wall-clock discontinuities do not change measured rates; affected history intervals
are marked. Retention uses the device's UTC clock; a wrong device date can affect
date grouping/expiry. No external time service is used.

Flush at five-second intervals, on queries, configuration changes and normal exit.
Keep one ordered in-flight batch token in the transaction so its immediate retry
cannot double count. Queues retain at most 4096 intervals, query wakeups coalesce,
and SQLite uses a bounded busy timeout. Storage failure keeps monitoring usable,
raises visible warnings, and marks overflow loss persistently when storage recovers.
Unexpected termination may lose the last uncommitted batch. No infinite raw-sample
log or automatic historical reconstruction is attempted.

Default retention is 365 days, configurable from 30 to 1095 days. Keep at most one
million minute/interface rows and cap the database at 256 MiB, plus bounded normal
WAL/checkpoint overhead. Pruning is visible. A clear-history command confirms
deletion, clears queued saved data and resumes from a complete subsequent interval;
it does not reset the current session.

Schema 1 is created only in an empty database. Unknown/unversioned foreign schemas
and future versions are rejected without replacing their tables. Older NetMeter
builds ignore this new file and preserve unknown QSettings keys. Rollback keeps
the database for a compatible build; it does not export older session-only builds
into the new schema. Future schema migrations require their own preservation proof.

Saved history is local and per-user (or inside the chosen portable data directory).
It contains interface identity/name and traffic counts, not packet contents. Per-app
collection is the next independent feature and is not inferred from interface data.
