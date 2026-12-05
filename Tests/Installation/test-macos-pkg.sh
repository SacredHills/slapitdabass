#!/usr/bin/env bash
set -euo pipefail
pkg=$1
preset="$HOME/Library/Audio/Presets/SacredHills/SlapItDaBass/keep-me.sidbpreset"
mkdir -p "$(dirname "$preset")"; echo '<SIDBPreset name="keep"/>' > "$preset"
sudo installer -pkg "$pkg" -target /
for p in "/Library/Audio/Plug-Ins/VST3/Slap It Da Bass.vst3" "/Library/Audio/Plug-Ins/Components/Slap It Da Bass.component" "/Applications/Slap It Da Bass.app"; do
  test -d "$p"
  codesign --verify --deep "$p"
done
# Audio Unit validation with Apple's own validator
killall -9 AudioComponentRegistrar 2>/dev/null || true
sleep 5
auval -v aufx Sidb Shil
sudo "$(dirname "$0")/../../Packaging/macOS/uninstall.sh"
test ! -e "/Applications/Slap It Da Bass.app"
test -f "$preset"
echo "macOS installer test passed"
