#pragma once
#include "CircuitModels.h"
#include "Waveshapers.h"

namespace sidb
{
enum class DistModel { Tube = 0, SolidState, ModernMetal, WarmSaturation, OctaveGrit, ValveStack, HiGainStack, Count };
inline constexpr int kNumDistModels = (int) DistModel::Count;

struct DistSettings
{
    int model = 0;
    float drive = 0.3f;      // 0..1
    float character = 0.5f;  // 0..1, model specific
    float bias = 0.0f;       // -1..1
    float tone = 0.6f;       // 0..1
    float inputLowCutHz = 0.0f;   // keeps low-note fundamentals out of the clipping stages (0 = off)
};

/** One channel of the nonlinear engine. Runs at the (over)sampled rate. */
class Distortion
{
public:
    void prepare (double sampleRate) noexcept
    {
        fs = sampleRate;
        t1.prepare (fs); t2.prepare (fs);
        env.set (2.0f, 60.0f, fs);
        dc.set (8.0, fs);
        octLp.set (2500.0, fs);
        t3.prepare (fs); t1b.prepare (fs); t2b.prepare (fs);
        for (auto* t : { &t1b, &t2b, &t3 }) t->setBlocking (0.2f);
        sagEnv.set (5.0f, 120.0f, fs);
        cHp1.set (90.0, fs); cHp2.set (150.0, fs); iLp1.set (5500.0, fs); iLp2.set (4200.0, fs); hiHp.set (450.0, fs); hiHp2.set (700.0, fs);
        reset();
    }

    void reset() noexcept
    {
        t1.reset(); t2.reset(); env.reset(); dc.reset(); toneLp.reset(); octLp.reset(); preEmph.reset(); postEmph.reset(); tight.reset();
        a1.reset(); h1.reset(); c1.reset(); r1.reset();
        slewState = 0;
        inHp1.reset(); inHp2.reset(); t3.reset(); t1b.reset(); t2b.reset(); sagEnv.reset(); cHp1.reset(); cHp2.reset(); iLp1.reset(); iLp2.reset(); hiHp.reset(); hiHp2.reset(); a2.reset(); c2.reset();
    }

    void set (const DistSettings& s) noexcept
    {
        st = s;
        if (s.inputLowCutHz > 1.0f) { inHp1.set (s.inputLowCutHz, fs); inHp2.set (s.inputLowCutHz, fs); }
        model = (DistModel) std::clamp (s.model, 0, kNumDistModels - 1);
        const float d = std::clamp (s.drive, 0.0f, 1.0f);
        preGain = dbToGain (d * 42.0f);
        toneLp.set (900.0 * std::pow (18.0, (double) s.tone), fs);
        slewStep = (float) ((4000.0 + 60000.0 * s.character) * 2.0 / fs) * 4.0f;
        preEmph.set (FilterType::Bell, 1400.0 + 1600.0 * s.character, 0.8, 6.0, fs);
        postEmph.set (FilterType::Bell, 1400.0 + 1600.0 * s.character, 0.8, -3.0, fs);
        tight.set (60.0 + 160.0 * s.character, fs);
    }

    float process (float x) noexcept
    {
        if (st.inputLowCutHz > 1.0f) { x -= inHp1.lp (x); x -= inHp2.lp (x); }
        float y = shape (x);
        y = dc.hp (y);
        return toneLp.lp (y);
    }

private:
    float shape (float x) noexcept
    {
        const float g = preGain, bias = st.bias, ch = st.character;
        switch (model)
        {
            case DistModel::Tube:
            {
                // The grid drive is limited to the triode's working range before each stage; beyond it the
                // stage used to collapse into blocking and the fundamental disappeared.
                auto limit = [] (float v, float range) { return range * std::tanh (v / range); };
                const float g1 = 0.8f + g * 0.25f, g2 = 1.0f + 5.0f * ch;
                const float y = t1.process (limit (x * g1, kGridRange) / g1, g1, bias * 1.2f);
                const float second = t2.process (limit (y * g2, kGridRange) / g2, g2, bias * 0.6f);
                return (y * (1.0f - ch) + second * ch) * 0.9f;
            }
            case DistModel::SolidState:
            {
                // Two op-amp stages: a softer first stage with finite slew rate, then a harder second
                // stage with a soft knee, filtered in between. The gain is shared out so a cranked drive
                // saturates progressively instead of squaring the signal off at once.
                const float dr = st.drive;
                const float t0 = std::clamp (x * (1.0f + 6.0f * dr) + bias * 0.3f, -1.6f, 1.6f);
                slewState += std::clamp (t0 - slewState, -slewStep, slewStep);
                const float s1 = a1.process (slewState * 1.4f);
                const float b = iLp1.lp (s1 - cHp1.lp (s1));
                const float s2 = c2.process (b * (1.2f + 3.0f * dr));
                return (s2 * 0.75f + s1 * 0.3f) * 0.85f;
            }
            case DistModel::ValveStack:
            {
                // Mid voicing: three cascaded triode stages with coupling filters between them and a
                // power-stage clip whose gain sags with level. Each stage works moderately hard, so
                // the total gain is spread and the harmonics build up gradually.
                const float dr = st.drive;
                const float s1 = t1b.process (x * 0.6f, 1.0f + 7.0f * dr, bias * 1.2f);
                const float c1v = s1 - cHp1.lp (s1);                           // coupling cap: keeps the lows tight
                const float s2 = t2b.process (-c1v, 1.0f + 5.0f * dr + 1.5f * ch, bias * 0.6f);
                const float c2v = iLp1.lp (s2 - cHp2.lp (s2));                  // interstage: no low mud, no fizz
                const float s3 = t3.process (c2v, 0.9f + 3.5f * dr, bias * 0.4f);
                const float sag = 1.0f / (1.0f + (0.5f + 1.5f * ch) * sagEnv.process (s3));
                const float power = a1.process (s3 * (1.6f + 4.0f * dr) * sag + bias * 0.3f);
                return (power * 0.8f + s2 * 0.25f) * 0.85f;
            }
            case DistModel::HiGainStack:
            {
                // High voicing: edge-forward asymmetric clip, a soft-knee hard clip, then a gentler
                // saturating stage, with high-pass and low-pass filtering between the stages so the
                // upper harmonics stay articulate instead of fizzy.
                const float dr = st.drive;
                const float e = sagEnv.process (x);
                const float pre = hiHp.lp (x);
                const float in = x - pre * 0.75f;                                    // thins the lows going in
                const float s1 = a1.process (in * (2.0f + 14.0f * dr) / (1.0f + 0.8f * e) + 0.2f + bias * 0.5f) - 0.1974f;
                const float b = iLp1.lp (s1 - hiHp2.lp (s1));
                const float s2 = c2.process (b * (1.5f + 7.0f * dr));
                const float c = iLp2.lp (s2);
                const float s3 = a2.process (c * (1.3f + 3.0f * dr * (0.5f + ch)));
                return (s3 * 0.7f + s1 * 0.4f) * 0.8f;
            }
            case DistModel::WarmSaturation:
            {
                // Two gentle saturating stages with an asymmetric bias (even harmonics without a DC term),
                // smoothed between the stages.
                const float dr = st.drive;
                const float off = 0.18f + 0.4f * bias;
                const float s1 = a1.process (x * (1.0f + 10.0f * dr) * (0.7f + 0.6f * ch) + off) - std::tanh (off);
                const float s2 = c1.process (iLp1.lp (s1 - cHp1.lp (s1)) * (1.0f + 3.5f * dr));
                return (s2 * 0.8f + s1 * 0.2f) * 0.85f;
            }
            case DistModel::OctaveGrit:
            {
                // Full-wave rectified branch (octave up, band-limited) blended into a clipped dry branch.
                const float clipped = a1.process (x * g * 1.4f + bias * 0.4f);
                const float rect = octLp.lp (r1.process (x * g * 1.1f));
                return clipped * (1.0f - 0.55f * ch) + (rect - 0.3f) * 0.9f * ch;
            }
            case DistModel::ModernMetal:
            default:
            {
                // Level-dependent low cut keeps palm mutes tight (bounded, so a loud note keeps its
                // fundamental), then pre-emphasis, asymmetric first clip and a softer-knee second clip.
                // The drive is shared between the two stages instead of multiplying (it was up to 50 dB).
                const float dr = st.drive;
                const float e = env.process (x);
                const float low = tight.lp (x);
                const float in = x - low * std::clamp (e * 2.0f, 0.0f, 0.5f);
                const float pre = preEmph.process (in);
                const float s1 = a1.process (pre * (1.5f + 8.0f * dr) + 0.25f + bias * 0.6f) - 0.2449f;
                const float s2 = c2.process (s1 * (1.3f + 3.5f * dr) + 0.1f);
                // some of the softer first stage stays audible for note definition and even harmonics
                return postEmph.process (s2 * 0.72f + s1 * 0.4f) * 0.75f;
            }
        }
    }

    static constexpr float kGridRange = 3.0f;
    DistSettings st;
    DistModel model = DistModel::Tube;
    double fs = 192000.0;
    float preGain = 1.0f, slewState = 0, slewStep = 1.0f;
    TriodeStage t1, t2;
    Envelope env;
    OnePole octLp, dc, toneLp, tight, inHp1, inHp2;
    Biquad preEmph, postEmph;
    Adaa<TanhShape> a1, a2;
    Adaa<CubicShape> c2;
    TriodeStage t1b, t2b, t3;
    Envelope sagEnv;
    OnePole cHp1, cHp2, iLp1, iLp2, hiHp, hiHp2;
    Adaa<HardShape> h1;
    Adaa<CubicShape> c1;
    Adaa<RectShape> r1;
};

/** Level compensation so that changing model or drive does not mostly change loudness.
    Measured once (off the audio thread) with a -18 dBFS two-tone signal. */
class DistCalibration
{
public:
    static const DistCalibration& get() { static const DistCalibration c; return c; }

    float gain (int model, float drive) const noexcept
    {
        const float p = std::clamp (drive, 0.0f, 1.0f) * (kPoints - 1);
        const int i = std::min ((int) p, kPoints - 2);
        const auto& row = g[(size_t) std::clamp (model, 0, kNumDistModels - 1)];
        return row[(size_t) i] + (p - (float) i) * (row[(size_t) i + 1] - row[(size_t) i]);
    }
private:
    static constexpr int kPoints = 9;
    std::array<std::array<float, kPoints>, kNumDistModels> g {};

    DistCalibration()
    {
        constexpr double fs = 96000.0;
        constexpr int len = 9600, skip = 4800;
        for (int m = 0; m < kNumDistModels; ++m)
            for (int p = 0; p < kPoints; ++p)
            {
                Distortion d;
                d.prepare (fs);
                d.set ({ m, (float) p / (kPoints - 1), 0.5f, 0.0f, 0.8f });
                double in2 = 0, out2 = 0;
                for (int n = 0; n < len; ++n)
                {
                    const float x = (float) (0.13 * std::sin (2 * kPi * 110.0 * n / fs) + 0.06 * std::sin (2 * kPi * 660.0 * n / fs));
                    const float y = d.process (x);
                    if (n >= skip) { in2 += x * x; out2 += y * y; }
                }
                g[(size_t) m][(size_t) p] = (float) std::clamp (std::sqrt (in2 / std::max (out2, 1.0e-12)), 0.05, 8.0);
            }
    }
};
} // namespace sidb
