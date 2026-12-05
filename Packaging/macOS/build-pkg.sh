#!/usr/bin/env bash
# Usage: build-pkg.sh <artefacts/Release dir> <output-dir>
# Optional signing (all or nothing for a distributable build):
#   MACOS_APP_IDENTITY        "Developer ID Application: Name (TEAMID)"
#   MACOS_INSTALLER_IDENTITY  "Developer ID Installer: Name (TEAMID)"
#   NOTARY_APPLE_ID, NOTARY_TEAM_ID, NOTARY_PASSWORD (app-specific password)
set -euo pipefail
art=$(cd "$1" && pwd); mkdir -p "$2"; out=$(cd "$2" && pwd)
root=$(cd "$(dirname "$0")/../.." && pwd)
version=$(sed -nE 's/^project\(SlapItDaBass VERSION ([0-9.]+).*/\1/p' "$root/CMakeLists.txt")
work=$(mktemp -d)
name="Slap It Da Bass"

add() {  # <component id> <bundle> <install location>
  local id=$1 bundle=$2 dest=$3 stage="$work/root-$1"
  mkdir -p "$stage"; cp -R "$bundle" "$stage/"
  if [[ -n "${MACOS_APP_IDENTITY:-}" ]]; then
    codesign --force --deep --timestamp --options runtime \
      --entitlements "$root/Packaging/macOS/entitlements.plist" --sign "$MACOS_APP_IDENTITY" "$stage/$(basename "$bundle")"
  else
    codesign --force --deep --sign - "$stage/$(basename "$bundle")"   # ad-hoc, not distributable
  fi
  pkgbuild --analyze --root "$stage" "$work/$id.plist" >/dev/null
  # apps get a relocatable-bundle entry (turn it off); plugin bundles may have none
  /usr/libexec/PlistBuddy -c "Set :0:BundleIsRelocatable false" "$work/$id.plist" >/dev/null 2>&1 || true
  pkgbuild --root "$stage" --component-plist "$work/$id.plist" --identifier "com.sacredhills.slapitdabass.$id" \
    --version "$version" --install-location "$dest" "$work/$id.pkg"
}
add vst3 "$art/VST3/$name.vst3" "/Library/Audio/Plug-Ins/VST3"
add au "$art/AU/$name.component" "/Library/Audio/Plug-Ins/Components"
add app "$art/Standalone/$name.app" "/Applications"

mkdir -p "$work/res"; cp "$root/LICENSE" "$work/res/LICENSE.txt"
cat > "$work/distribution.xml" <<XML
<?xml version="1.0" encoding="utf-8"?>
<installer-gui-script minSpecVersion="2">
  <title>Slap It Da Bass $version</title>
  <license file="LICENSE.txt"/>
  <options customize="always" hostArchitectures="arm64,x86_64"/>
  <choices-outline><line choice="vst3"/><line choice="au"/><line choice="app"/></choices-outline>
  <choice id="vst3" title="VST3 plugin"><pkg-ref id="com.sacredhills.slapitdabass.vst3"/></choice>
  <choice id="au" title="Audio Unit"><pkg-ref id="com.sacredhills.slapitdabass.au"/></choice>
  <choice id="app" title="Standalone application"><pkg-ref id="com.sacredhills.slapitdabass.app"/></choice>
  <pkg-ref id="com.sacredhills.slapitdabass.vst3">vst3.pkg</pkg-ref>
  <pkg-ref id="com.sacredhills.slapitdabass.au">au.pkg</pkg-ref>
  <pkg-ref id="com.sacredhills.slapitdabass.app">app.pkg</pkg-ref>
</installer-gui-script>
XML
pkg="$out/SlapItDaBass-$version-macOS-universal.pkg"
sign=()
[[ -n "${MACOS_INSTALLER_IDENTITY:-}" ]] && sign=(--sign "$MACOS_INSTALLER_IDENTITY" --timestamp)
productbuild --distribution "$work/distribution.xml" --resources "$work/res" --package-path "$work" ${sign[@]+"${sign[@]}"} "$pkg"

if [[ -n "${MACOS_INSTALLER_IDENTITY:-}" && -n "${NOTARY_APPLE_ID:-}" ]]; then
  xcrun notarytool submit "$pkg" --apple-id "$NOTARY_APPLE_ID" --team-id "$NOTARY_TEAM_ID" --password "$NOTARY_PASSWORD" --wait
  xcrun stapler staple "$pkg"
  echo "NOTARIZED: $pkg"
else
  echo "WARNING: $pkg is NOT signed/notarized; Gatekeeper will block it on other Macs."
fi
