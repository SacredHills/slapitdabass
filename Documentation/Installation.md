# Installation

No signed public release exists yet. CI produces the packages below as build artifacts.

## Windows 10 / 11 (64-bit)
Run `SlapItDaBass-<version>-Windows-x64-Setup.exe`. The VST3 goes to `C:\Program Files\Common Files\VST3`
by default (you can change it). The installer is not code-signed, so SmartScreen will warn.
Uninstall from Settings > Apps. User presets are kept.

## macOS (Apple Silicon and Intel)
Open the `.pkg`. It installs the VST3, Audio Unit and app. Unless it was built with signing credentials it is
**not signed or notarized**, and Gatekeeper will block it (System Settings > Privacy & Security > Open Anyway).
Uninstall: `sudo Packaging/macOS/uninstall.sh`.

## Linux (x86_64)
- Debian/Ubuntu: `sudo apt install ./slapitdabass_<version>_amd64.deb`
- Fedora and relatives: `sudo dnf install ./slapitdabass-<version>-1.x86_64.rpm`
- AppImage: `chmod +x SlapItDaBass-*.AppImage && ./SlapItDaBass-*.AppImage` (standalone only; for the plugin,
  copy it out of `--appimage-extract` into `~/.vst3`)

Runtime needs: ALSA, FreeType, Fontconfig, X11 with Xext, Xrandr, Xinerama and Xcursor. Packages are built on
Ubuntu 22.04, so older glibc versions are not supported.

Remove with `apt remove slapitdabass` or `dnf remove slapitdabass`. User presets are kept.
