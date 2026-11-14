# Windows packages

Build Release and pass CTest first. With the matching Qt bin directory on PATH:

```powershell
cmake --install build/release --prefix "$PWD/dist/NetMeter"
cpack --config build/release/CPackConfig.cmake -C Release -G ZIP -B dist
# Requires NSIS (makensis) on PATH:
cpack --config build/release/CPackConfig.cmake -C Release -G NSIS -B dist
```

Qt's deployment script invokes windeployqt to collect required shared libraries,
plugins, compiler runtime and platform integration. Test the staged application
with development Qt removed from PATH. The installer creates shortcuts and an
uninstaller; login autostart is controlled only inside the application.

Uncheck launch-at-login before uninstalling or moving a portable build. Never
enable startup in an installer without explicit user choice. Complete the exact
dependency license inventory and source provision in THIRD_PARTY_NOTICES.md
before distributing. These recipes build local candidates and never publish.
