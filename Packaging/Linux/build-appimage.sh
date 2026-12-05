#!/usr/bin/env bash
# Usage: build-appimage.sh <build-dir> <output-dir>   (needs appimagetool on PATH or $APPIMAGETOOL)
set -euo pipefail
build=$(realpath "$1"); out=$(mkdir -p "$2" && realpath "$2")
root=$(cd "$(dirname "$0")/../.." && pwd)
version=$(sed -nE 's/^project\(SlapItDaBass VERSION ([0-9.]+).*/\1/p' "$root/CMakeLists.txt")
tool=${APPIMAGETOOL:-appimagetool}
appdir=$(mktemp -d)/SlapItDaBass.AppDir
DESTDIR="$appdir" cmake --install "$build" --prefix /usr --component sidb
cp "$root/Packaging/Linux/slapitdabass.desktop" "$appdir/"
cp "$root/Assets/Icons/icon.png" "$appdir/slapitdabass.png"
printf '#!/bin/sh\nexec "$(dirname "$(readlink -f "$0")")/usr/bin/slapitdabass" "$@"\n' > "$appdir/AppRun"
chmod +x "$appdir/AppRun"
ARCH=x86_64 "$tool" --appimage-extract-and-run "$appdir" "$out/SlapItDaBass-$version-x86_64.AppImage"
