# Linux candidate packaging

On Ubuntu 24.04 x86_64 after Release build and CTest:

```sh
python3 packaging/linux/fetch-tools.py
. build/appimage-tools/env.sh
export QMAKE="$(command -v qmake6)"
bash packaging/linux/build-appimage.sh
QT_QPA_PLATFORM=offscreen APPIMAGE_EXTRACT_AND_RUN=1 build/NetMeter-x86_64.AppImage --smoke-test
```

The manifest pins official linuxdeploy, its Qt plugin, appimagetool 1.9.1 and the
type-2 runtime by SHA256. Digests were obtained from official GitHub release asset
metadata on 2026-11-14. Some upstream tools use mutable continuous release URLs;
if those change, fetching fails closed. Review upstream asset metadata and update
the manifest explicitly; never drop verification to get a build through.

The Qt plugin collects runtime dependencies into AppDir. The recipe explicitly
includes offscreen and Wayland platform/client integration plugins alongside X11;
otherwise linuxdeploy defaults to X11 alone. AppImage startup uses the
outer APPIMAGE path for opt-in login startup, rather than its temporary mount path.
Check bundled Wayland platform plugins on real GNOME/KDE desktops. An offscreen
smoke test verifies startup only. Ubuntu 24.04 builds are not claimed compatible
with distributions providing an older glibc. Complete license/source provision
before distributing. No release is automatically published.
