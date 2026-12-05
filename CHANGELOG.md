# Changelog

Versions follow semantic versioning.

## 0.1.0 (development, unreleased)

First working version.
- Three/two/full-band engine with Linkwitz-Riley 12/24/48 dB/oct crossovers.
- Ten distortion models, four amplifier models, 2x-16x oversampling.
- Gate, transient shaper, per-band and master compression, 8-band dynamic EQ, limiter.
- Dual cabinet convolution with six synthetic factory responses and WAV import.
- Transpose, tuner, parallel DI, width, A/B, morph, undo, preset browser, 16 factory presets.
- Drive and amp voicing: rounded clipping corners, treble roll-off after clipping, and gain sag and bias drift that
  follow playing level, to sound less digital.
- Fixed: Mid and High drives were far too weak at real band levels, so there was almost no distortion with the amp
  off. Tube is now a three-stage high-gain circuit; Modern Djent uses it with the amp off.
- Low-band gain-reduction meter on the Tone page. Much more distinct mic types and distance; mics that are not in
  the mix are flagged.
- Tone page: larger display with draggable L/M/H band levels. Cab mics now follow the pointer and are labelled.
- Simpler interface: Tone, Amp, Cab, EQ and Advanced tabs.
- Two draggable virtual cab microphones with six types, position, distance, pan and polarity. These replace the
  earlier `cab_a_tone` / `cab_b_tone` parameters (changed before any release).
- 12/24/36/48 dB/oct slopes for EQ high-pass and low-pass bands.
- VST3, AU and Standalone targets; Windows, macOS and Linux packaging scripts and CI.
