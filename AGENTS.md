# NetMeter engineering guidance

NetMeter is an independently implemented C++20 / Qt 6 Widgets bandwidth meter.
Read docs/implementation-plan.md and docs/architecture.md before changing behavior.

- Preserve the pure C++ monitoring core; widgets consume normalized samples only.
- Windows IP Helper and Linux rtnetlink live in separate compilation units.
- Never subtract counters across interfaces, resets, missing samples, pause, or excessive gaps.
- Use steady_clock for measurements; only valid deltas contribute to session totals.
- Monitor one interface at a time. Never silently aggregate VPN and physical interfaces.
- Bound graph history by both time and count; show gaps as gaps.
- OS enumeration runs on the sampler thread. UI and QSettings stay on the GUI thread.
- Do not force position or stacking on Wayland. Disable unsupported settings visibly.
- Keep every hidden-window path recoverable; without a tray, closing quits.
- Autostart is opt-in, per-user, and errors must be visible.
- No packet capture, telemetry, proprietary assets, or DU Meter dependencies.
- Build with CMake, run CTest after meaningful changes, record actual results in docs/testing.md.
- Do not claim Linux desktop validation from offscreen tests or a Windows build.
- Release 1.0 history/quotas/alerts are deferred until the MVP acceptance matrix passes.
- Do not push or publish without explicit user authorization.
- Commit tested changes at logical checkpoints. Keep generated binaries, local
  tools and validation logs ignored; use Actions artifacts for build outputs.

Use `cmake --preset debug`, `cmake --build --preset debug`, and
`ctest --preset debug` with Qt on CMAKE_PREFIX_PATH. See README for Windows setup.
