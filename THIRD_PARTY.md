# Third-party components

| Component | Use | Licence |
|---|---|---|
| JUCE 8.0.9 (fetched at build time) | Plugin wrappers, GUI, FFT for display, WAV reading | AGPLv3 or commercial JUCE licence |
| VST3 SDK (bundled with JUCE) | VST3 format | See the SDK licence inside JUCE |

VST is a trademark of Steinberg Media Technologies GmbH. Audio Unit is a trademark of Apple Inc.

DSP references (ideas and published mathematics, no code copied): N. Koren, triode SPICE model;
D. Yeh and J. O. Smith, "Discretization of the '59 Fender Bassman Tone Stack", DAFx 2006 (symbolic
passive tone-stack analysis, used here with different component values); J. Parker et al.,
antiderivative antialiasing, DAFx 2016; R. Bristow-Johnson, Audio EQ Cookbook.

Factory cabinet responses are synthesised by this project's own code. No third-party impulse
responses, samples or presets are included.
