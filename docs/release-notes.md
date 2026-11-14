# 0.1.0 candidate

Independent C++20/Qt 6 meter with actual IP Helper/rtnetlink counters, one-interface
accounting, monotonic and suspend-aware sampling, bounded gap-aware graph,
graph/mini/vertical layouts, themes/preferences, session statistics, tray/fallback,
single-instance activation and opt-in per-user login startup.

Windows MinGW/MSVC and Ubuntu Debug/Release builds/tests pass. Windows ZIP/NSIS
candidates are built locally and in CI; no release is published. Native Linux
desktop validation remains pending; the Linux AppImage builds and passes its
packaged headless startup check. Short-run Windows
working set (85.7 MiB peak) misses the 80 MiB target. See testing.md for acceptance
results and limitations. History, reports, alerts and quotas remain deferred.
