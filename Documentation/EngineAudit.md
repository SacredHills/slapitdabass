# Engine audit: Parallax-style multiband redesign

Scope: compare the current engine to the redesign brief (three independent bands, low-band bus compression, different
mid and high harmonic characters, post-distortion cabinet on mid and high only, tests by loudness-matched renders).
Inspired by the publicly documented workflow of multiband bass processors; nothing here copies any product's code.

## What already matched the brief
| Brief item | Current state |
|---|---|
| Three independent bands | Free parallel bands: low-pass, band-pass, high-pass, own frequencies and levels, 6 to 48 dB/oct |
| Low band compressor | Full compressor per band: threshold, ratio, attack, release, knee, makeup, mix; level; low band is kept clean of the amp and cab by default |
| Mid / high drive, level | Per band: model, drive, character, bias, tone, blend, drive output, 3-band EQ, level |
| Oversampling and anti-aliasing | 1x to 16x polyphase oversampling; ADAA waveshapers |
| Cabinet after distortion | Dual IR slots, level, blend, virtual mics, position and distance, pan, phase, low and high cut; affects mid and high only |

## Findings
1. **Tube model broke up when cranked (fixed).** Its two triode stages were summed in opposite polarity. Once both
   saturated, the fundamental cancelled: at drive 0.8 to 1.0 the fundamental carried about 3 % of the output power
   and the second harmonic exceeded it (THD 80 to 98 %). That is what "breaking up" sounded like. The second stage is now in phase, and the grid
   drive is limited to the valve's working range.
2. **Drive law too aggressive.** At drive 1.0 the Solid State, Modern Metal and Warm models applied 40 to 47 dB of
   small-signal gain, so everything from a fading note to fret noise was pushed to full level. The new stack models spread the gain over several
   stages (about 12 dB at low level).
3. **Mid and high shared one list of models,** so the same circuit was voiced only by EQ. Two voicings were added.
4. Single-stage models (Solid State, Warm, Octave) have no interstage filtering. They stay as options.

## Implemented in this step
* **Valve Stack (mid voicing):** three triode stages with coupling high-pass between them, an interstage low-pass,
  reduced grid-leak blocking, and a power-stage clip whose gain sags with level.
* **Hi-Gain Stack (high voicing):** high-passed input, asymmetric first clip with level-dependent gain, a soft-knee
  second clip, and a gentler third stage, with high-pass and low-pass filtering between stages.
* They are the defaults of the Init preset; factory presets keep their models until they are compared by ear.
* Test: the fundamental must remain the strongest component for every model (except Octave Grit) at drives 0.5, 0.8
  and 1.0 and levels of -35, -25 and -15 dBFS.

## Second pass: Solid State, Warm Saturation, Modern Metal
Listening found these breaking up too. Causes: drive stages multiplied (Modern Metal reached about 50 dB, Solid State 45 dB), no filtering between
stages, and the mid band feeding low-note fundamentals into hard clippers (a two-tone test showed intermodulation 10 to 26 dB above the harmonics).
Fixes: gain shared across two filtered stages, Warm Saturation without a DC-producing even term, a bounded tight filter in Modern Metal, and a
100 Hz (mid) and 250 Hz (high) input low cut ahead of the clipping stages in free-band mode. Presets re-levelled.

## Plan
1. Listening renders (loudness matched, real DI): clean low plus distorted mid; plus distorted high; old vs new
   architectures; crossover frequencies; cabinet IRs; oversampling 1x, 4x, 8x.
2. Based on the listening, move factory presets to the stack models and retune.
3. Interstage filter frequencies as user-facing "voicing" controls only if the renders show they matter.

## Not done / limits
Nothing here was judged by ear by the author. The harmonic measurements only show that stages behave; the renders are
for the listener to decide. Virtual mics are filter approximations, not measured captures.
