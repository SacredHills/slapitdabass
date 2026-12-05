#pragma once
#include "../Distortion/CircuitModels.h"
#include "../Distortion/Waveshapers.h"
#include "ToneStack.h"

namespace sidb
{
enum class AmpModel { ModernGrind = 0, TubeGrowl, SolidStateFury, NuclearFuzz, Count };

struct AmpSettings
{
    int model = 0;
    float gain = 0.5f, bass = 0.5f, mid = 0.5f, treble = 0.5f, presence = 0.5f, master = 0.5f, character = 0.5f; // 0..1
};

/** Four amplifier voices, each with its own topology. One channel, oversampled rate. */
class Amplifier
{
public:
    void prepare (double sampleRate) noexcept
    {
        fs = sampleRate;
        v1.prepare (fs); v2.prepare (fs);
        node.prepare (4.7e-9, fs);
        fastEnv.set (0.5f, 40.0f, fs);
        sagEnv.set (12.0f, 180.0f, fs);
        sustainEnv.set (3.0f, 250.0f, fs);
        reset();
        set (s);
    }

    void reset() noexcept
    {
        v1.reset(); v2.reset(); node.reset(); stack.reset();
        fastEnv.reset(); sagEnv.reset(); sustainEnv.reset();
        for (auto* f : { &hpIn, &lpA, &hpA, &hpB, &lpOut, &hpOut, &muffLp, &muffHp }) f->reset();
        for (auto* f : { &pre, &eqBass, &eqMid, &eqTreble, &eqPres }) f->reset();
        t1.reset(); t2.reset(); h1.reset(); h2.reset(); rect.reset(); smooth.reset();
    }

    void set (const AmpSettings& next) noexcept
    {
        s = next;
        model = (AmpModel) std::clamp (s.model, 0, (int) AmpModel::Count - 1);
        auto db = [] (float knob, double range) { return (knob - 0.5) * 2.0 * range; };
        static constexpr double ceilingHz[] = { 6500.0, 8000.0, 6000.0, 6000.0 };
        smooth.set (FilterType::LowPass, ceilingHz[(int) model], 0.707, 0, fs);
        drive = dbToGain (s.gain * 36.0f);
        master = dbToGain ((s.master - 0.5f) * 24.0f);

        switch (model)
        {
            case AmpModel::ModernGrind:
                hpIn.set (70.0 + 130.0 * s.character, fs); lpA.set (280.0, fs); lpOut.set (9500.0, fs);
                pre.set (FilterType::Bell, 1900.0, 0.7, 7.0 + 5.0 * s.character, fs);
                eqBass.set (FilterType::LowShelf, 110.0, 0.7, db (s.bass, 12), fs);
                eqMid.set (FilterType::Bell, 750.0, 0.9, db (s.mid, 12), fs);
                eqTreble.set (FilterType::HighShelf, 2800.0, 0.7, db (s.treble, 12), fs);
                eqPres.set (FilterType::Bell, 4200.0, 0.8, db (s.presence, 10), fs);
                break;
            case AmpModel::TubeGrowl:
                hpIn.set (35.0, fs); lpA.set (7500.0, fs); hpOut.set (28.0, fs); lpOut.set (6500.0, fs);
                pre.set (FilterType::Bell, 320.0, 0.8, 2.0 + 5.0 * s.character, fs);
                stack.set (s.treble, s.mid, s.bass, fs);
                eqPres.set (FilterType::HighShelf, 3000.0, 0.6, db (s.presence, 9), fs);
                break;
            case AmpModel::SolidStateFury:
                hpIn.set (90.0, fs); hpA.set (350.0 + 500.0 * s.character, fs); lpA.set (5200.0, fs); lpOut.set (11000.0, fs);
                pre.set (FilterType::Bell, 2600.0, 1.1, 8.0, fs);
                eqBass.set (FilterType::LowShelf, 90.0, 0.8, db (s.bass, 14), fs);
                eqMid.set (FilterType::Bell, 500.0 + 700.0 * s.character, 1.4, db (s.mid, 14), fs);
                eqTreble.set (FilterType::Bell, 2400.0, 1.0, db (s.treble, 12), fs);
                eqPres.set (FilterType::HighShelf, 4500.0, 0.7, db (s.presence, 12), fs);
                break;
            case AmpModel::NuclearFuzz:
            default:
                hpIn.set (45.0, fs); hpA.set (110.0, fs); lpA.set (6000.0, fs); lpOut.set (8500.0, fs);
                muffLp.set (500.0, fs); muffHp.set (1400.0, fs);
                eqBass.set (FilterType::LowShelf, 120.0, 0.7, db (s.bass, 12), fs);
                eqMid.set (FilterType::Bell, 800.0, 0.8, db (s.mid, 12), fs);
                eqPres.set (FilterType::HighShelf, 3500.0, 0.7, db (s.presence, 12), fs);
                break;
        }
    }

    float process (float x) noexcept
    {
        return smooth.process (voice (x)) * master;
    }

private:
    float voice (float x) noexcept
    {
        switch (model)
        {
            case AmpModel::ModernGrind:    return grind (x);
            case AmpModel::TubeGrowl:      return growl (x);
            case AmpModel::SolidStateFury: return fury (x);
            case AmpModel::NuclearFuzz:
            default:                       return nuclear (x);
        }
    }

    // Parallel clean low-mids with a tight, diode-clipped upper path.
    float grind (float x) noexcept
    {
        const float clean = lpA.lp (x);
        const float e = fastEnv.process (x);
        float d = hpIn.hp (x);
        d = pre.process (d);
        d *= 1.0f / (1.0f + std::max (0.0f, e - 0.3f) * 0.5f);   // fast transient control
        const float c = (float) node.process (d * drive * 2.0 / 3300.0, 3300.0);
        const float out = h1.process (c * 1.9) * 0.55f + clean * 0.55f;
        return lpOut.lp (eqPres.process (eqTreble.process (eqMid.process (eqBass.process (out)))));
    }

    // Two triode stages, passive tone stack, push-pull output with supply sag and transformer.
    float growl (float x) noexcept
    {
        float y = v1.process (pre.process (hpIn.hp (x)), 1.5f + 3.0f * std::sqrt (drive), 0.0f);
        y = v2.process (lpA.lp (y), 1.0f + 0.6f * std::sqrt (drive), -0.3f);
        y = stack.process (y) * 4.0f;
        const float sag = 1.0f / (1.0f + (0.3f + 0.9f * s.character) * sagEnv.v);
        const float p = y * (0.8f + 1.4f * s.gain) * sag;
        const float push = (float) (std::tanh (p + 0.18f) - std::tanh (-p + 0.18f)) * 0.5f;
        sagEnv.process (push);
        return eqPres.process (lpOut.lp (hpOut.hp (push))) * 0.8f;
    }

    // Op-amp gain stage with mid-focused feedback and a hard-railed high-damping power section.
    float fury (float x) noexcept
    {
        const float in = hpIn.hp (x);
        const float focus = lpA.lp (hpA.hp (pre.process (in)));
        const float stage1 = h1.process (in * 1.5f + focus * drive * 1.2f);
        float y = eqPres.process (eqTreble.process (eqMid.process (eqBass.process (stage1))));
        y = h2.process (y * (1.0f + 2.5f * s.gain));
        return lpOut.lp (y) * 0.6f;
    }

    // Sustaining compressor, rectified octave, two saturating stages and a LP/HP blend tone.
    float nuclear (float x) noexcept
    {
        const float in = hpIn.hp (x);
        const float level = sustainEnv.process (in);
        const float held = in * std::min (12.0f, 0.25f / (level + 0.02f));
        const float oct = rect.process (held) - 0.6f * level / (level + 0.02f) * 0.25f;
        const float mixed = hpA.hp (held * (1.0f - 0.5f * s.character) + oct * s.character * 1.4f);
        float y = t1.process (mixed * drive * 2.0f + 0.1f);
        y = t2.process (lpA.lp (y) * (3.0f + 20.0f * s.gain) - 0.2f);
        const float toned = muffLp.lp (y) * (1.0f - s.treble) * 1.4f + muffHp.hp (y) * s.treble;
        return lpOut.lp (eqPres.process (eqMid.process (eqBass.process (toned)))) * 0.55f;
    }

    AmpSettings s;
    AmpModel model = AmpModel::ModernGrind;
    double fs = 192000.0;
    float drive = 1.0f, master = 1.0f;
    TriodeStage v1, v2;
    DiodeNode node;
    PassiveToneStack stack;
    Envelope fastEnv, sagEnv, sustainEnv;
    OnePole hpIn, lpA, hpA, hpB, lpOut, hpOut, muffLp, muffHp;
    Biquad pre, eqBass, eqMid, eqTreble, eqPres, smooth;
    Adaa<TanhShape> t1, t2;
    Adaa<KneeShape> h1, h2;
    Adaa<RectShape> rect;
};
/** Loudness compensation per amp model and gain setting, measured once off the audio thread
    with the same two-tone signal used for the distortion models. */
class AmpCalibration
{
public:
    static const AmpCalibration& get() { static const AmpCalibration c; return c; }
    float gain (int model, float amount) const noexcept
    {
        const float p = std::clamp (amount, 0.0f, 1.0f) * (kPoints - 1);
        const int i = std::min ((int) p, kPoints - 2);
        const auto& row = g[(size_t) std::clamp (model, 0, 3)];
        return row[(size_t) i] + (p - (float) i) * (row[(size_t) i + 1] - row[(size_t) i]);
    }
private:
    static constexpr int kPoints = 5;
    std::array<std::array<float, kPoints>, 4> g {};
    AmpCalibration()
    {
        constexpr double fs = 96000.0;
        constexpr int len = 24000, skip = 14400;
        for (int m = 0; m < 4; ++m)
            for (int p = 0; p < kPoints; ++p)
            {
                Amplifier a;
                a.prepare (fs);
                a.set ({ m, (float) p / (kPoints - 1), 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f });
                double in2 = 0, out2 = 0;
                for (int n = 0; n < len; ++n)
                {
                    const float x = (float) (0.13 * std::sin (2 * kPi * 110.0 * n / fs) + 0.06 * std::sin (2 * kPi * 660.0 * n / fs));
                    const float y = a.process (x);
                    if (n >= skip) { in2 += x * x; out2 += y * y; }
                }
                g[(size_t) m][(size_t) p] = (float) std::clamp (std::sqrt (in2 / std::max (out2, 1.0e-12)), 0.05, 8.0);
            }
    }
};
} // namespace sidb
