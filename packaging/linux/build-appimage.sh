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
"$LINUXDEPLOY" --appdir "$stage" --plugin qt \
  --desktop-file "$root/packaging/linux/netmeter.desktop" \
  --icon-file "$root/resources/icons/netmeter.svg"
# Do not publish until dependency notices/source provision and desktop tests pass.
ARCH=x86_64 "$APPIMAGETOOL" --runtime-file "$APPIMAGE_RUNTIME" "$stage" "$root/build/NetMeter-x86_64.AppImage"
sha256sum "$root/build/NetMeter-x86_64.AppImage" > "$root/build/NetMeter-x86_64.AppImage.sha256"
