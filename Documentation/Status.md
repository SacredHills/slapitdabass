# Status against the specification (0.1.0)

Legend: **Done** = implemented and covered by an automated test or direct inspection. **Partial** = works, with
a stated gap. **Not done / not verified** = do not claim it.

| Area | State | Notes |
|---|---|---|
| Multiband engine, crossovers, solo/mute, 1/2/3 band | Done | |
| Draggable crossovers, numeric entry, spectrum | Done | Mouse interaction not covered by tests |
| Five distortion models (Tube, Solid State, Modern Metal, Warm Saturation, Octave Grit), per band, oversampling | Done | Distinct harmonics and aliasing measured; not judged by ear |
| Four amplifier models | Done | Different topologies; not judged by ear |
| Low-end engine, compressors, gate, transient shaper, limiter | Done | |
| 8-band EQ with dynamic mode and pass-filter slopes | Done | Dynamic attack/release are fixed |
| Virtual cab microphones | Partial | Filter-based approximations; not measured, not checked by ear |
| Cabinet: dual convolution, WAV import, resampling, missing-IR handling | Done | |
| Factory IR library | Partial | Six synthetic responses generated in code; no measured cabinets |
| Pitch transpose | Partial | Basic quality; needs a better algorithm for "high quality" |
| Tuner, analyser, meters, CPU readout | Done | |
| Parallel DI, pick attack, fizz control, mix-ready, width | Done | |
| Preset system | Done | Categories come from the browser selection |
| Factory presets | Partial | 16 incl. Init, level-matched on a synthetic signal; **not voiced by ear** |
| A/B, morph, undo/redo | Done | A/B slots are not saved in projects |
| Resizable, scalable GUI; tooltips; reset; typed entry | Done | High-DPI not checked on real displays |
| Automated tests | Partial | Synthetic signals only; no real bass recordings |
| Mono/stereo, 44.1-192 kHz, variable buffers | Done | |
| VST3 + Standalone (Linux) | Done | Built and tested here |
| VST3 + Standalone (Windows), VST3 + AU + Standalone (macOS) | See CI | Verified only to the extent the CI run passes |
| DEB / RPM / AppImage / Inno Setup / PKG | See CI | |
| pluginval | Not verified | Not run |
| DAW testing (REAPER, Cubase, Live, Studio One, Logic, Ardour) | Not verified | Needs the real hosts |
| Code signing and notarization | Not done | Needs owner credentials |
| Listening tests, comparison with other products | Not done | No quality claims are justified yet |

## Next
1. Listen with real DI tracks (4/5/6-string, pick, fingers, palm mutes) and revoice models and presets.
2. DAW testing on each OS; run pluginval at high strictness.
3. Better pitch shifter (pitch-synchronous or phase-vocoder).
4. Measured or physically modelled cabinet IRs that the project owns.
5. Lower latency option (minimum-phase oversampling) for tracking.
6. SIMD for the oversampler and convolver.
7. Accessibility and keyboard navigation; save A/B with the project.
