# Slap It Da Bass: user manual

## Signal path

Input trim -> gate -> transpose -> transient shaper -> crossover ->
- **Low**: compressor, saturation, 3-band EQ, low transient, sub enhance, sub cut
- **Mid**: compressor, distortion, 3-band EQ, harmonics
- **High**: compressor, distortion, 3-band EQ, dynamic fizz control

Mid and high go through the amplifier and cabinet. The low band bypasses both unless **Low Via Amp** is on.
Then: pick-attack layer -> 8-band EQ -> compressor -> final saturation -> mix-ready EQ -> parallel DI ->
width -> output trim -> limiter.

## Quick start
1. Set **Input** so your hardest notes peak around -12 to -6 dBFS.
2. Load a preset (click its name in the top bar).
3. On **MAIN**, drag the two crossover lines, then balance the Low, Mid and High **Level** knobs.
4. Turn on **Gate** and raise the threshold until noise disappears between notes.

## Controls
Double-click a knob to reset it. Right-click to type a value. Hover for a tooltip.

| Page | What is there |
|---|---|
| Main | Spectrum (grey = input, orange = output), crossovers, band essentials, amp, cabinet |
| Bands | Every per-band drive, EQ and compressor control, low-end engine, pick and fizz |
| Dynamics | Gate, transient shaper, compressor, limiter, gain-reduction meters |
| Cabinet | Dual cabinets, microphone-style tone and distance, WAV IR import, response preview |
| EQ | Eight bands (bell, shelves, pass, notch); drag nodes, mouse wheel for Q; dynamic mode |
| Tuner & tools | Chromatic tuner, oversampling, transpose, output-stage options |

### Distortion models
Tube, Solid State, Asymmetric, Diode, Fuzz, Overdrive, Hard Clip, Soft Clip, Multistage, Modern Metal.
**Character** does something different on each (for example second-stage amount on Tube, bias starvation on
Fuzz, clean/clipped balance on Overdrive). **Bias** shifts the operating point.

### Amplifiers
- **Modern Grind**: clean low-mids in parallel with a tight diode-clipped upper path. Character moves the tight filter.
- **Tube Growl**: two triode stages, passive tone stack, push-pull output with supply sag. Character sets sag and low-mid push.
- **Solid State Fury**: mid-focused op-amp gain and hard-railed output. Character moves the mid focus.
- **Nuclear Fuzz**: sustainer, rectified octave, two saturating stages. Treble is a low/high blend. Character adds octave.

On Tube Growl, Bass/Mid/Treble interact like a passive stack, so flat is not at 12 o'clock.

### Dynamic EQ
Turn on **Dynamic** for a bell or shelf. **Dyn Range** is the extra gain applied when the signal around that
frequency is well above **Dyn Thresh** (the full amount is reached 12 dB above it).

### Transpose
Shifts up to one octave either way. It adds about 35 ms of latency and is best for tracking convenience;
large shifts and chords will show artefacts.

## Presets
Factory presets are read-only. **Save As** stores a user preset in the category selected in the browser.
Search, favourites, rename, delete, import and export are in the browser. User preset folders:

| OS | Folder |
|---|---|
| Windows | `%APPDATA%\SacredHills\SlapItDaBass\Presets` |
| macOS | `~/Library/Audio/Presets/SacredHills/SlapItDaBass` |
| Linux | `~/.config/SacredHills/SlapItDaBass/Presets` |

Presets remember the path of a custom IR. If the file is missing, a factory cabinet is used and the Cabinet
page shows the missing path. Re-load the file to relink it.

Factory presets are level-matched on a synthetic test signal. They have not been tuned by ear with real basses,
so treat them as starting points.

## A/B and morph
**A** and **B** hold two complete sounds. **Copy** puts the current sound in the other slot. The slider between
them interpolates the knobs; switches and model choices flip at the middle (with a very short fade).
A/B slots are not saved with the project.
