# Slap It Da Bass

Multiband bass processor for modern metal (and clean and vintage tones). VST3, Audio Unit and Standalone,
written in C++20 with JUCE. **Status: 0.1.0, in development.** See [Documentation/Status.md](Documentation/Status.md)
for exactly what is done, what is partial and what has not been verified.

## Build

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release          # downloads JUCE 8.0.9
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure   # Linux without a display: prefix with xvfb-run -a
```

Add `-DSIDB_JUCE_PATH=/path/to/JUCE` to use a local checkout, or `-DSIDB_BUILD_PLUGIN=OFF` to build only the
DSP engine and its tests (no JUCE needed). Built plugins are in `build/SlapItDaBass_artefacts/Release/`.

Linux build packages (Ubuntu/Debian): `ninja-build libasound2-dev libjack-jackd2-dev libx11-dev libxext-dev
libxrandr-dev libxinerama-dev libxcursor-dev libxcomposite-dev libfreetype-dev libfontconfig1-dev libgl1-mesa-dev`

## Documentation

- [User manual](Documentation/UserManual.md)
- [Installation](Documentation/Installation.md)
- [Developer guide](Documentation/Developer.md)
- [DSP notes: latency, phase, aliasing](Documentation/DSP.md)
- [Releasing and signing](Documentation/Releasing.md)
- [Status and roadmap](Documentation/Status.md)

## Licence

Not yet chosen; see [LICENSE](LICENSE). Read it before distributing binaries, because JUCE has its own terms.
