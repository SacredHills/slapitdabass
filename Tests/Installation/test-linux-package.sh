#!/usr/bin/env bash
# Install, verify, uninstall. Run as root in a disposable machine or container.
set -euo pipefail
pkg=$(realpath "$1")
preset="$HOME/.config/SacredHills/SlapItDaBass/Presets/keep-me.sidbpreset"
mkdir -p "$(dirname "$preset")"; echo '<SIDBPreset name="keep"/>' > "$preset"

case "$pkg" in
  *.deb) apt-get update -qq; apt-get install -y -qq "$pkg" ;;
  *.rpm) dnf install -y -q "$pkg" ;;
  *) echo "unknown package: $pkg"; exit 2 ;;
esac

# only our own files may be in the package
case "$pkg" in
  *.deb) files=$(dpkg -L slapitdabass) ;;
  *.rpm) files=$(rpm -ql slapitdabass) ;;
esac
if echo "$files" | grep -E '/lib/cmake|/include/|JUCE' >/dev/null; then echo "unexpected files in package"; exit 1; fi

test -x /usr/bin/slapitdabass
test -f "/usr/lib/vst3/Slap It Da Bass.vst3/Contents/x86_64-linux/Slap It Da Bass.so"
test -f /usr/share/applications/slapitdabass.desktop
# minimal containers skip files under /usr/share/doc, so ask the package database
case "$pkg" in
  *.deb) dpkg -L slapitdabass | grep -q '/usr/share/doc/slapitdabass/LICENSE' ;;
  *.rpm) rpm -ql slapitdabass | grep -q '/usr/share/doc/slapitdabass/LICENSE' ;;
esac
for f in /usr/bin/slapitdabass "/usr/lib/vst3/Slap It Da Bass.vst3/Contents/x86_64-linux/Slap It Da Bass.so"; do
  if ldd "$f" | grep 'not found' >/dev/null; then echo "missing libraries for $f"; ldd "$f"; exit 1; fi
done

case "$pkg" in
  *.deb) apt-get remove -y -qq slapitdabass ;;
  *.rpm) dnf remove -y -q slapitdabass ;;
esac
test ! -e /usr/bin/slapitdabass
test ! -e "/usr/lib/vst3/Slap It Da Bass.vst3/Contents/x86_64-linux/Slap It Da Bass.so"
test -f "$preset"          # user presets survive uninstall
echo "package test passed: $pkg"
