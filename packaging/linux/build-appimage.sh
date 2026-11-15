#!/usr/bin/env bash
set -euo pipefail
# Prerequisites: release build, linuxdeploy + Qt plugin, appimagetool, Qt qmake.
# Supply independently acquired, checksum-verified tools; do not run as root.
: "${LINUXDEPLOY:?Set LINUXDEPLOY to a verified linuxdeploy executable}"
: "${APPIMAGETOOL:?Set APPIMAGETOOL to a verified appimagetool executable}"
: "${APPIMAGE_RUNTIME:?Set APPIMAGE_RUNTIME to a verified type-2 runtime}"
: "${QMAKE:?Set QMAKE to the qmake6 executable matching the build}"
root="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
stage="$root/build/AppDir"
cmake --install "$root/build/release" --prefix "$stage/usr"
export QMAKE
export APPIMAGE_EXTRACT_AND_RUN=1
export EXTRA_PLATFORM_PLUGINS="libqoffscreen.so;libqwayland-egl.so;libqwayland-generic.so${EXTRA_PLATFORM_PLUGINS:+;$EXTRA_PLATFORM_PLUGINS}"
qt_plugins="$("$QMAKE" -query QT_INSTALL_PLUGINS)"
extra_dependencies=()
mkdir -p "$stage/usr/plugins/sqldrivers"
cp "$qt_plugins/sqldrivers/libqsqlite.so" "$stage/usr/plugins/sqldrivers/"
extra_dependencies+=(--deploy-deps-only "$stage/usr/plugins/sqldrivers")
# Qt's deployment plugin defaults to X11. Wayland also loads client integration
# plugins dynamically; preserve their layout and deploy their ELF dependencies.
for category in wayland-decoration-client wayland-graphics-integration-client wayland-shell-integration; do
  if [[ -d "$qt_plugins/$category" ]]; then
    mkdir -p "$stage/usr/plugins/$category"
    cp -a "$qt_plugins/$category/." "$stage/usr/plugins/$category/"
    extra_dependencies+=(--deploy-deps-only "$stage/usr/plugins/$category")
  fi
done
test -s "$stage/usr/plugins/sqldrivers/libqsqlite.so"
"$LINUXDEPLOY" --appdir "$stage" --plugin qt "${extra_dependencies[@]}" \
  --desktop-file "$root/packaging/linux/netmeter.desktop" \
  --icon-file "$root/resources/icons/netmeter.svg"
for platform in libqxcb.so libqoffscreen.so libqwayland-egl.so libqwayland-generic.so; do
  test -s "$stage/usr/plugins/platforms/$platform"
done
# Do not publish until dependency notices/source provision and desktop tests pass.
ARCH=x86_64 "$APPIMAGETOOL" --runtime-file "$APPIMAGE_RUNTIME" "$stage" "$root/build/NetMeter-x86_64.AppImage"
sha256sum "$root/build/NetMeter-x86_64.AppImage" > "$root/build/NetMeter-x86_64.AppImage.sha256"
