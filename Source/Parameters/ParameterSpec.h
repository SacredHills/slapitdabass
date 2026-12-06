#pragma once
#include "../DSP/Engine.h"
#include <functional>
#include <string>
#include <vector>

namespace sidb
{
enum class ParamKind { Float, Bool, Choice };

/** One automatable parameter. The ID is permanent: presets and DAW projects depend on it. */
struct ParamSpec
{
    std::string id, name, unit;
    ParamKind kind = ParamKind::Float;
    float min = 0, max = 1, def = 0, centre = 0;      // centre != 0 gives a skewed range
    std::vector<std::string> choices;
    std::function<float& (EngineParams&)> ref;
};

inline const std::vector<std::string>& distModelNames()
{
    static const std::vector<std::string> n { "Tube", "Solid State", "Asymmetric", "Diode", "Fuzz", "Overdrive",
                                              "Hard Clip", "Soft Clip", "Multistage", "Modern Metal",
                                              "Dual Op-Amp", "Warm Saturation", "Octave Grit" };
    return n;
}
inline const std::vector<std::string>& ampModelNames()
{
    static const std::vector<std::string> n { "Modern Grind", "Tube Growl", "Solid State Fury", "Nuclear Fuzz" };
    return n;
}

inline std::vector<ParamSpec> buildParameterSpecs()
{
    std::vector<ParamSpec> v;
    EngineParams defaults;
    using Ref = std::function<float& (EngineParams&)>;
    auto add = [&] (std::string id, std::string name, ParamKind kind, float lo, float hi, std::string unit, float centre,
                    std::vector<std::string> choices, Ref ref)
    {
        const float def = ref (defaults);
        v.push_back ({ std::move (id), std::move (name), std::move (unit), kind, lo, hi, def, centre, std::move (choices), std::move (ref) });
    };
    auto F = [&] (std::string id, std::string name, float lo, float hi, std::string unit, Ref r, float centre = 0)
    { add (std::move (id), std::move (name), ParamKind::Float, lo, hi, std::move (unit), centre, {}, std::move (r)); };
    auto B = [&] (std::string id, std::string name, Ref r) { add (std::move (id), std::move (name), ParamKind::Bool, 0, 1, "", 0, {}, std::move (r)); };
    auto C = [&] (std::string id, std::string name, std::vector<std::string> ch, Ref r)
    { const float hi = (float) ch.size() - 1; add (std::move (id), std::move (name), ParamKind::Choice, 0, hi, "", 0, std::move (ch), std::move (r)); };
#define R(field) [] (EngineParams& p) -> float& { return p.field; }

    F ("in_gain", "Input", -24, 24, "dB", R (inputGain));
    F ("out_gain", "Output", -24, 24, "dB", R (outputGain));
    B ("bypass", "Bypass", R (bypass));
    C ("oversampling", "Oversampling", { "Off", "2x", "4x", "8x", "16x" }, R (oversampling));

    B ("gate_on", "Gate", R (gateOn));
    F ("gate_thresh", "Gate Threshold", -90, 0, "dB", R (gateThreshold));
    F ("gate_attack", "Gate Attack", 0.05f, 20, "ms", R (gateAttack), 1);
    F ("gate_hold", "Gate Hold", 0, 500, "ms", R (gateHold), 80);
    F ("gate_release", "Gate Release", 10, 1000, "ms", R (gateRelease), 150);
    F ("gate_range", "Gate Range", 0, 90, "dB", R (gateRange));
    F ("gate_hyst", "Gate Hysteresis", 0, 18, "dB", R (gateHysteresis));

    F ("transpose", "Transpose", -12, 12, "st", R (transpose));
    F ("trans_attack", "Transient Attack", -1, 1, "", R (transAttack));
    F ("trans_sustain", "Transient Sustain", -1, 1, "", R (transSustain));
    F ("trans_sens", "Transient Sensitivity", 0, 1, "", R (transSensitivity));
    F ("trans_out", "Transient Output", -12, 12, "dB", R (transOutput));

    C ("band_mode", "Band Mode", { "3 Band", "2 Band", "Full Band" }, R (bandMode));
    F ("xover_low", "Low/Mid Crossover", 60, 600, "Hz", R (xoverLow), 200);
    F ("xover_high", "Mid/High Crossover", 600, 5000, "Hz", R (xoverHigh), 1600);
    C ("xover_slope", "Crossover Slope", { "12 dB/oct", "24 dB/oct", "48 dB/oct" }, R (xoverSlope));

    const char* ids[3] = { "low", "mid", "high" };
    const char* names[3] = { "Low", "Mid", "High" };
    for (int i = 0; i < 3; ++i)
    {
        const std::string id = std::string (ids[i]) + "_", n = std::string (names[i]) + " ";
        auto band = [i] (EngineParams& p) -> BandParams& { return i == 0 ? p.low : i == 1 ? p.mid : p.high; };
#define BR(field) [band] (EngineParams& p) -> float& { return band (p).field; }
        B (id + "dist_on", n + "Drive On", BR (distOn));
        C (id + "model", n + "Model", distModelNames(), BR (model));
        F (id + "drive", n + "Drive", 0, 1, "", BR (drive));
        F (id + "character", n + "Character", 0, 1, "", BR (character));
        F (id + "bias", n + "Bias", -1, 1, "", BR (bias));
        F (id + "tone", n + "Tone", 0, 1, "", BR (tone));
        F (id + "blend", n + "Blend", 0, 1, "", BR (blend));
        F (id + "dist_out", n + "Drive Output", -18, 18, "dB", BR (distOutput));
        F (id + "eq_low", n + "EQ Low", -12, 12, "dB", BR (eqLow));
        F (id + "eq_mid", n + "EQ Mid", -12, 12, "dB", BR (eqMid));
        F (id + "eq_high", n + "EQ High", -12, 12, "dB", BR (eqHigh));
        F (id + "level", n + "Level", -24, 18, "dB", BR (level));
        B (id + "solo", n + "Solo", BR (solo));
        B (id + "mute", n + "Mute", BR (mute));
        B (id + "comp_on", n + "Comp", BR (comp.on));
        F (id + "comp_thresh", n + "Comp Threshold", -60, 0, "dB", BR (comp.threshold));
        F (id + "comp_ratio", n + "Comp Ratio", 1, 20, ":1", BR (comp.ratio), 4);
        F (id + "comp_attack", n + "Comp Attack", 0.1f, 100, "ms", BR (comp.attack), 10);
        F (id + "comp_release", n + "Comp Release", 10, 1000, "ms", BR (comp.release), 150);
        F (id + "comp_knee", n + "Comp Knee", 0, 24, "dB", BR (comp.knee));
        F (id + "comp_makeup", n + "Comp Makeup", 0, 24, "dB", BR (comp.makeup));
        F (id + "comp_mix", n + "Comp Mix", 0, 1, "", BR (comp.mix));
#undef BR
    }
    B ("low_preserve", "Clean Low Preserve", R (lowCleanPreserve));
    F ("sub_cut", "Sub Cut", 15, 80, "Hz", R (subCut));
    F ("sub_enhance", "Sub Enhance", 0, 1, "", R (subEnhance));
    F ("low_transient", "Low Transient", -1, 1, "", R (lowTransient));
    F ("mid_harmonics", "Mid Harmonics", 0, 1, "", R (midHarmonics));
    F ("fizz_amount", "Fizz Control", 0, 1, "", R (fizzAmount));
    F ("fizz_freq", "Fizz Frequency", 2000, 10000, "Hz", R (fizzFreq), 4500);
    F ("pick_attack", "Pick Attack", 0, 1, "", R (pickAttack));

    B ("amp_on", "Amp", R (ampOn));
    C ("amp_model", "Amp Model", ampModelNames(), R (ampModel));
    F ("amp_gain", "Amp Gain", 0, 1, "", R (ampGain));
    F ("amp_bass", "Amp Bass", 0, 1, "", R (ampBass));
    F ("amp_mid", "Amp Mid", 0, 1, "", R (ampMid));
    F ("amp_treble", "Amp Treble", 0, 1, "", R (ampTreble));
    F ("amp_presence", "Amp Presence", 0, 1, "", R (ampPresence));
    F ("amp_master", "Amp Master", 0, 1, "", R (ampMaster));
    F ("amp_character", "Amp Character", 0, 1, "", R (ampCharacter));
    B ("amp_low", "Low Band Through Amp/Cab", R (ampIncludeLow));

    B ("cab_on", "Cabinet", R (cabOn));
    F ("cab_blend", "Cab Blend", 0, 1, "", R (cabBlend));
    F ("cab_lowcut", "Cab Low Cut", 20, 400, "Hz", R (cabLowCut), 80);
    F ("cab_highcut", "Cab High Cut", 2000, 20000, "Hz", R (cabHighCut), 7000);
    F ("cab_output", "Cab Output", -18, 18, "dB", R (cabOutput));
    std::vector<std::string> irs;
    for (int i = 0; i < kNumFactoryIrs; ++i) irs.push_back (factoryIrName (i));
    std::vector<std::string> mics;
    for (int i = 0; i < kNumMics; ++i) mics.push_back (micName (i));
    C ("cab_a_ir", "Cabinet A", irs, R (cabA.ir));
    F ("cab_a_level", "Cabinet A Level", -24, 12, "dB", R (cabA.level));
    C ("cab_a_mic", "Cabinet A Mic", mics, R (cabA.mic));
    F ("cab_a_pos", "Cabinet A Mic Position", 0, 1, "", R (cabA.position));
    F ("cab_a_dist", "Cabinet A Mic Distance", 0, 1, "", R (cabA.distance));
    F ("cab_a_pan", "Cabinet A Pan", -1, 1, "", R (cabA.pan));
    B ("cab_a_phase", "Cabinet A Phase Invert", R (cabA.phase));
    C ("cab_b_ir", "Cabinet B", irs, R (cabB.ir));
    F ("cab_b_level", "Cabinet B Level", -24, 12, "dB", R (cabB.level));
    C ("cab_b_mic", "Cabinet B Mic", mics, R (cabB.mic));
    F ("cab_b_pos", "Cabinet B Mic Position", 0, 1, "", R (cabB.position));
    F ("cab_b_dist", "Cabinet B Mic Distance", 0, 1, "", R (cabB.distance));
    F ("cab_b_pan", "Cabinet B Pan", -1, 1, "", R (cabB.pan));
    B ("cab_b_phase", "Cabinet B Phase Invert", R (cabB.phase));

    B ("eq_bypass", "EQ Bypass", R (eqBypass));
    for (int i = 0; i < kEqBands; ++i)
    {
        const std::string id = "eq" + std::to_string (i + 1) + "_", n = "EQ " + std::to_string (i + 1) + " ";
#define ER(field) [i] (EngineParams& p) -> float& { return p.eq[(size_t) i].field; }
        B (id + "on", n + "On", ER (on));
        C (id + "type", n + "Type", { "Bell", "Low Shelf", "High Shelf", "High Pass", "Low Pass", "Notch" }, ER (type));
        F (id + "freq", n + "Frequency", 20, 20000, "Hz", ER (freq), 640);
        F (id + "gain", n + "Gain", -18, 18, "dB", ER (gain));
        F (id + "q", n + "Q", 0.1f, 10, "", ER (q), 1);
        B (id + "dyn", n + "Dynamic", ER (dynamic));
        F (id + "thresh", n + "Dyn Threshold", -60, 0, "dB", ER (threshold));
        F (id + "range", n + "Dyn Range", -18, 18, "dB", ER (range));
        C (id + "slope", n + "Slope", { "12 dB/oct", "24 dB/oct", "36 dB/oct", "48 dB/oct" }, ER (slope));
#undef ER
    }

    B ("comp_on", "Compressor", R (comp.on));
    F ("comp_thresh", "Comp Threshold", -60, 0, "dB", R (comp.threshold));
    F ("comp_ratio", "Comp Ratio", 1, 20, ":1", R (comp.ratio), 4);
    F ("comp_attack", "Comp Attack", 0.1f, 100, "ms", R (comp.attack), 10);
    F ("comp_release", "Comp Release", 10, 1000, "ms", R (comp.release), 150);
    F ("comp_knee", "Comp Knee", 0, 24, "dB", R (comp.knee));
    F ("comp_makeup", "Comp Makeup", 0, 24, "dB", R (comp.makeup));
    F ("comp_mix", "Comp Mix", 0, 1, "", R (comp.mix));
    F ("comp_detector", "Comp Peak/RMS", 0, 1, "", R (compDetector));
    F ("comp_rms", "Comp RMS Window", 1, 100, "ms", R (compRmsWindow), 15);
    F ("comp_schp", "Comp Sidechain HP", 20, 400, "Hz", R (compSidechainHp), 90);
    F ("comp_link", "Comp Stereo Link", 0, 1, "", R (compLink));

    F ("sat_amount", "Final Saturation", 0, 1, "", R (satAmount));
    B ("mix_ready", "Mix-Ready EQ", R (mixReady));
    F ("parallel_di", "Parallel DI", 0, 1, "", R (parallelDi));
    F ("width", "Stereo Width", 0, 2, "", R (width));
    F ("mono_below", "Mono Below", 60, 500, "Hz", R (monoBelow));
    B ("limiter_on", "Limiter", R (limiterOn));
    F ("limiter_ceiling", "Limiter Ceiling", -12, 0, "dB", R (limiterCeiling));
    F ("limiter_release", "Limiter Release", 10, 1000, "ms", R (limiterRelease), 100);
#undef R
    return v;
}

inline const std::vector<ParamSpec>& parameterSpecs()
{
    static const std::vector<ParamSpec> specs = buildParameterSpecs();
    return specs;
}
} // namespace sidb
