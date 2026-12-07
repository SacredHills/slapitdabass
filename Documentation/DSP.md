# DSP notes

All numbers come from `sidb_dsp_tests` (re-run it to reproduce). CPU figures are from a 2-core cloud
virtual machine, one thread, stereo, 48 kHz, default settings; your machine will differ.

## Latency
Latency is `3 x oversampler + limiter look-ahead (1.5 ms)`, plus about 35 ms when Transpose is not zero.
It is reported to the host and updated when settings change.

| Oversampling | Samples @48 kHz | ms | CPU |
|---|---|---|---|
| Off | 72 | 1.50 | ~6 % |
| 2x | 213 | 4.44 | ~13 % |
| 4x (default) | 237 | 4.94 | ~17 % |
| 8x | 246 | 5.12 | ~28 % |
| 16x | 249 | 5.19 | ~48 % |

There are three oversampled stages in series (bands, amplifier, final saturation). Disabled stages keep their
delay, so switching them does not change timing.

## Bands
Three parallel filters with no phase compensation. Low = cascaded one-pole low-passes at the low frequency, high = cascaded
one-pole high-passes at the high frequency (1, 2, 4 or 8 sections for 6/12/24/48 dB/oct), mid = one-pole high-pass and low-pass
two octaves either side of its centre (half as many sections as the slope setting, at least one).
They overlap, so their sum is not flat; the display plots the complex sum.

## Linkwitz-Riley crossover (not used by the plugin)
Slopes are 12, 24, 48 or 96 dB/oct. The default is 12 dB/oct for rounded, overlapping bands; steeper settings separate them more.

## Crossover phase
Linkwitz-Riley splits sum to an **all-pass**: magnitude is flat (tested to within 0.05 dB, 20 Hz to 20 kHz, all
slopes and modes) but phase rotates around the crossover points. This is inherent to this minimum-latency design.
In three-band mode the low band is passed through the upper split's all-pass so all bands stay aligned.
Once bands are processed differently (distortion, cabinet on mid/high only), their sum is no longer exactly flat;
that interaction is part of the sound and should be checked by ear.

## Aliasing
5 kHz sine, drive 0.8, non-harmonic energy below 20 kHz relative to the fundamental (dB, lower is better):

| Model | Off | 2x | 4x | 8x | 16x |
|---|---|---|---|---|---|
| Tube | -25 | -44 | -61 | -87 | -88 |
| Solid State | -15 | -23 | -29 | -77 | -89 |
| Modern Metal | -29 | -39 | -54 | -92 | -92 |
| Warm Saturation | -26 | -38 | -55 | -92 | -92 |
| Octave Grit | -28 | -44 | -61 | -89 | -89 |

The 5 kHz case is a stress test (bass fundamentals are far lower), but Solid State
benefits clearly from 8x. This measurement covers the distortion models alone, not the amplifiers.

## Nonlinear modelling
- **Modern Grind amplifier clipper**: RC node with anti-parallel diodes, trapezoidal integration, damped Newton.
- **Tube stages**: Koren 12AX7 equation solved against the plate load line (tabulated), plus grid-blocking and
  cathode-bias dynamics.
- **Tube Growl tone stack**: symbolic analysis of the passive network, bilinear transform.
- **Static curves**: first-order antiderivative antialiasing, in addition to oversampling.
- Wave digital filters were considered and not used; these circuits are small enough for direct state-space solution.

These are circuit-*inspired* models. None is validated against measurements of hardware.

## Known limitations
- Discrete changes (models, band mode, slope, oversampling) are applied under a short fade-out and fade-in.
- Filter coefficients update every 64 samples; very fast automation of EQ or crossover may be audible.
- Long (up to 0.5 s) IRs compute their FFT tail every 128 samples, a bursty load at tiny host buffers.
- Factory cabinets are synthesised filter responses, not measurements of speakers.
- The virtual microphones (`Cabinet/Microphone.h`) are designed filters: an "Original" type that is flat at the default spot, a voicing per other mic type, darkening
  towards the cone edge, proximity boost when close and one floor reflection. They are not measured and are
  bypassed for user IRs.
- EQ pass filters above 12 dB/oct are cascaded Butterworth sections; Q scales the most resonant section.
- The transpose algorithm is a simple time-domain shifter.
