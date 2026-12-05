# Releasing

1. Update the version in `CMakeLists.txt` (semantic versioning) and `CHANGELOG.md`.
2. Resolve the licence question in `LICENSE` first.
3. Tag `vX.Y.Z` and push. `release.yml` runs all builds, tests and install tests, then creates a **draft**
   GitHub release with installers, `SHA256SUMS.txt` and `BUILD_INFO.txt`. Review it and publish by hand.

## macOS signing and notarization
Requires an Apple Developer Program membership. Add these repository secrets:

| Secret | Value |
|---|---|
| `MACOS_CERTIFICATES_P12` | base64 of a .p12 holding both Developer ID certificates |
| `MACOS_CERTIFICATES_PASSWORD` | its password |
| `MACOS_APP_IDENTITY` | `Developer ID Application: Name (TEAMID)` |
| `MACOS_INSTALLER_IDENTITY` | `Developer ID Installer: Name (TEAMID)` |
| `NOTARY_APPLE_ID`, `NOTARY_TEAM_ID`, `NOTARY_PASSWORD` | Apple ID, team ID, app-specific password |

The script prints `NOTARIZED:` only after Apple accepts and the ticket is stapled. Never state that a build is
notarized without that line. This path has not been exercised yet.

## Windows
The installer and binaries are unsigned. Add `signtool` steps once a code-signing certificate exists.
