#!/usr/bin/env bash
# Removes the installed bundles. User presets are left in place.
set -euo pipefail
rm -rf "/Library/Audio/Plug-Ins/VST3/Slap It Da Bass.vst3" \
       "/Library/Audio/Plug-Ins/Components/Slap It Da Bass.component" \
       "/Applications/Slap It Da Bass.app"
for id in vst3 au app; do pkgutil --forget "com.sacredhills.slapitdabass.$id" >/dev/null 2>&1 || true; done
echo "Slap It Da Bass removed."
