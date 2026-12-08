# Changelog

Versions follow semantic versioning.

## 0.1.0 (development, unreleased)

First working version.
- Three/two/full-band engine with Free parallel bands with independent L/M/H handles and a separate 6/12/24/48 dB/oct slope for each band.
- Three distortion models (Tube, Solid State, Modern Metal), no separate amp stage (multiband distortion, cabinet, advanced pages), 2x-16x oversampling.
- Gate, transient shaper, per-band and master compression, 8-band dynamic EQ, limiter.
- Dual cabinet convolution with eleven synthetic factory responses (five fitted to the tonal curves of reference 8x10 and SVT captures, filters are our own) and WAV import.
- Transpose, tuner, parallel DI, width, A/B, morph, undo, preset browser, 16 factory presets.
- Drive, amp and factory presets are those of the first build (later reworks were reverted after listening).
- Mics add an "Original" type, the default, which adds no colour at the default position and distance.
- Loaded IRs are trimmed: leading silence and the inaudible tail are removed so a recorded cab stays in time with
  the low band.
- Low-band gain-reduction meter on the Tone page. Much more distinct mic types and distance; mics that are not in
  the mix are flagged.
- Tone page: larger display with draggable L/M/H band levels. Cab mics now follow the pointer and are labelled.
- Simpler interface: Tone, Amp, Cab, EQ and Advanced tabs.
- Two draggable virtual cab microphones with six types, position, distance, pan and polarity. These replace the
  earlier `cab_a_tone` / `cab_b_tone` parameters (changed before any release).
- 12/24/36/48 dB/oct slopes for EQ high-pass and low-pass bands.
- VST3, AU and Standalone targets; Windows, macOS and Linux packaging scripts and CI.
