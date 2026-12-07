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
3. On **TONE**, drag the two crossover lines sideways, then drag the **L**, **M** and **H** points up or down to balance the band levels (double-click a point to reset it).
4. Turn on **Gate** and raise the threshold until noise disappears between notes.

## Controls
Double-click a knob to reset it. Right-click to type a value. Hover for a tooltip.

The low module has a **GR** meter showing how many dB the low-band compressor is taking off.

The top strip is always visible: input, gate, transpose, limiter ceiling and output.

| Tab | What is there |
|---|---|
| Tone | Spectrum (grey = input, orange = output), crossovers, and one big module each for low compression, mid distortion and high distortion |
| Amp | The four amp models and the amp controls |
| Cab | Two cabinets with virtual microphones, WAV IR import, blend, cuts and response preview |
| EQ | Eight bands (bell, shelves, pass, notch); drag nodes, mouse wheel for Q; slopes; dynamic mode |
| Advanced > Bands | Every per-band drive, EQ and compressor control, low-end engine, pick and fizz |
| Advanced > Dynamics | Gate, transient shaper, compressor, limiter, gain-reduction meters |
| Advanced > Output and tuner | Chromatic tuner, oversampling, transpose, output-stage options |

### Cab microphones
Each cabinet has its own virtual mic, labelled **A** or **B**. The picture shows half a speaker, from its centre
(left) to its edge (right). Drag the mic: right is darker (toward the edge), down is further away (less low-end
proximity boost). Double-click resets it. Each side also has a mic type (Original, which is the default and adds no colour until you move it, Dynamic Punch, Dynamic Warm, Dynamic Tight, Condenser, Ribbon Smooth,
Ribbon Dark), level, pan (stereo only) and polarity (**Phase**). **A / B** blends the two.

The top right of each picture shows how much of the cab sound that mic provides. With **A / B** fully at one side the
other mic is not heard.

The mics and positions are filter-based approximations, not measurements of real microphones or speakers.
Loaded IRs have leading silence and any inaudible tail trimmed automatically. The virtual mics are switched off when you load your own IR, because that file already contains its mic placement.
The response preview shows the cabinet only, without the mic filtering.

### Bands
**Free Bands** (the default) are three independent filters in parallel, as on a graphic EQ: a low-pass (L), a band-pass (M) and a high-pass (H). Drag each handle sideways to set its own frequency and up or down for its level; no handle moves another. The bands overlap with gentle 6 to 12 dB/oct slopes, so where two cross the combined response can dip, which the white curve shows. Lower the mid level to carve a dip, and move M to aim it.

**Linked 3 Band / 2 Band** use Linkwitz-Riley crossovers that always add back to a flat response; their slope is 12 (default), 24, 48 or 96 dB/oct. The factory presets use this linked mode.

### EQ slopes
High-pass and low-pass bands can be 12, 24, 36 or 48 dB/oct. Slope does not apply to other band types.

### Distortion models
Tube, Solid State, Modern Metal, Warm Saturation, Octave Grit.
**Character** does something different on each (for example second-stage amount on Tube, rectified-branch amount on Octave Grit). **Bias** shifts the operating point.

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

Presets remember the path of a custom IR. If the file is missing, a factory cabinet is used and the Cab
tab shows the missing path. Re-load the file to relink it.

Factory presets are level-matched on a synthetic test signal. They have not been tuned by ear with real basses,
so treat them as starting points.

## A/B and morph
**A** and **B** hold two complete sounds. **Copy** puts the current sound in the other slot. The slider between
them interpolates the knobs; switches and model choices flip at the middle (with a very short fade).
A/B slots are not saved with the project.
