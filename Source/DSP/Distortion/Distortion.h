#pragma once
#include "CircuitModels.h"
#include "Waveshapers.h"

namespace sidb
{
enum class DistModel { Tube = 0, SolidState, Asymmetric, Diode, Fuzz, Overdrive, HardClip, SoftClip, Multistage, ModernMetal, DualOpAmp, WarmSaturation, OctaveGrit, Count };
inline constexpr int kNumDistModels = (int) DistModel::Count;

struct DistSettings
{
    int model = 0;
    float drive = 0.3f;      // 0..1
    float character = 0.5f;  // 0..1, model specific
    float bias = 0.0f;       // -1..1
    float tone = 0.6f;       // 0..1
};

/** One channel of the nonlinear engine. Runs at the (over)sampled rate. */
class Distortion
{
public:
    void prepare (double sampleRate) noexcept
    {
        fs = sampleRate;
        t1.prepare (fs); t2.prepare (fs);
        clipNode.prepare (10.0e-9, fs);
        odNode.prepare (100.0e-12, fs);
        env.set (2.0f, 60.0f, fs);
        gateEnv.set (0.5f, 30.0f, fs);
        dc.set (8.0, fs);
        odHp.set (720.0, fs);
        interHp1.set (90.0, fs); interHp2.set (140.0, fs);
        splitLp.set (150.0, fs);
        octLp.set (2500.0, fs);
        interLp1.set (9000.0, fs); interLp2.set (7000.0, fs);
        reset();
    }

    void reset() noexcept
    {
        t1.reset(); t2.reset(); clipNode.reset(); odNode.reset(); env.reset(); gateEnv.reset();
        dc.reset(); toneLp.reset(); odHp.reset(); interHp1.reset(); interHp2.reset(); interLp1.reset(); interLp2.reset(); splitLp.reset(); octLp.reset(); r1.reset();
        preEmph.reset(); postEmph.reset(); tight.reset();
        a1.reset(); a2.reset(); h1.reset(); c1.reset();
        slewState = 0;
    }

    void set (const DistSettings& s) noexcept
    {
        st = s;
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
                float y = t1.process (x, 0.8f + g * 0.25f, bias * 1.2f);
                const float second = t2.process (-y, 1.0f + 5.0f * ch, bias * 0.6f);
                return (y * (1.0f - ch) + second * ch) * 0.9f;
            }
            case DistModel::SolidState:
            {
                // Op-amp stage: finite slew rate, then near-hard rails.
                const float target = std::clamp (x * g * 1.5f + bias * 0.4f, -1.6f, 1.6f);
                slewState += std::clamp (target - slewState, -slewStep, slewStep);
                return h1.process (slewState * 1.15) * 0.8f;
            }
            case DistModel::Asymmetric:
            {
                // Bias moves with playing level, so even harmonics follow dynamics.
                const float e = env.process (x * g);
                const float b = bias * 0.8f + (0.15f + 0.6f * ch) * std::min (e, 1.5f);
                const float u = x * g + b;
                const float pos = a1.process (u);
                const float neg = a2.process (u * (0.35 + 0.4 * (1.0 - ch)));
                return (u >= 0 ? pos : neg * 1.4f) * 0.75f;
            }
            case DistModel::Diode:
            {
                // RC diode clipper: source resistor into capacitor and anti-parallel diodes.
                constexpr double R = 2200.0;
                const double vin = x * g * 2.0 + bias * 0.4;
                clipR = R * (0.5 + 2.0 * ch);
                return (float) (clipNode.process (vin / clipR, clipR) * 1.25);
            }
            case DistModel::Fuzz:
            {
                // Two direct-coupled transistor stages with starved bias; quiet tails sputter.
                const float e = gateEnv.process (x);
                const float starve = (0.05f + 0.5f * ch) * std::max (0.0f, 1.0f - e * 12.0f);
                const float s1 = a1.process (x * g * 4.0f + 0.35f + bias);
                const float s2 = h1.process (s1 * (4.0f + 8.0f * ch) - 0.9f - starve * 4.0f);
                return s2 * 0.6f;
            }
            case DistModel::Overdrive:
            {
                // Diodes in an op-amp feedback loop: clean signal plus clipped, mid-boosted current.
                const double i = odHp.hp (x) / 4700.0 * (0.15 + g * 0.1);
                const double v = odNode.process (i * 8.0, 51.0e3 + 450.0e3 * st.drive);
                return (float) (x * (1.0 - 0.6 * ch) + v * 1.3);
            }
            case DistModel::HardClip:
                return h1.process (x * g * (1.0f + ch) + bias * 0.6f) * 0.8f;
            case DistModel::SoftClip:
                return c1.process (x * g * (0.4f + 0.8f * ch) + bias * 0.5f) * 0.85f;
            case DistModel::Multistage:
            {
                const float k = std::pow (g, 0.45f);
                float y = a1.process (x * k * 1.6f + 0.2f + bias * 0.5f);
                y = interLp1.lp (interHp1.hp (y));
                y = c1.process (-y * k * (1.0f + ch));
                y = interLp2.lp (interHp2.hp (y));
                return a2.process (y * k * 1.5f - 0.15f) * 0.8f;
            }
            case DistModel::DualOpAmp:
            {
                // Two op-amp stages as in bass preamp pedals: the lows below the split are
                // driven far less, so the fundamental stays solid while the upper harmonics
                // clip; a soft first stage feeds a harder second one.
                const float k = std::pow (g, 0.5f);
                const float low = splitLp.lp (x), high = x - low;
                const float s1 = a1.process (high * k * 2.2f + low * k * 0.6f + bias * 0.4f);
                const float s2 = h1.process (s1 * (1.2f + 3.0f * ch));
                return (s2 * 0.55f + s1 * 0.5f) * 0.9f;
            }
            case DistModel::WarmSaturation:
            {
                // Gentle symmetric saturation with an added even-order term that follows level.
                const float u = x * g * (0.45f + 0.5f * ch) + bias * 0.4f;
                const float y = c1.process (u);
                return (y + (0.25f * ch + 0.1f) * (y * y - 0.25f)) * 0.85f;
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
                // Level-dependent low cut keeps palm mutes tight, then pre-emphasis,
                // asymmetric first clip and a hard second clip.
                const float e = env.process (x);
                const float low = tight.lp (x);
                const float in = x - low * std::clamp (e * 3.0f, 0.0f, 0.85f);
                const float pre = preEmph.process (in);
                const float s1 = a1.process (pre * std::sqrt (g) * 2.0f + 0.25f + bias * 0.6f) - 0.2449f;
                const float s2 = h1.process (s1 * std::sqrt (g) * 1.8f + 0.3f);
                // some of the softer first stage stays audible for note definition and even harmonics
                return postEmph.process (s2 * 0.72f + s1 * 0.4f) * 0.75f;
            }
        }
    }

    DistSettings st;
    DistModel model = DistModel::Tube;
    double fs = 192000.0, clipR = 2200.0;
    float preGain = 1.0f, slewState = 0, slewStep = 1.0f;
    TriodeStage t1, t2;
    DiodeNode clipNode, odNode;
    Envelope env, gateEnv;
    OnePole splitLp, octLp, dc, toneLp, odHp, interHp1, interHp2, interLp1, interLp2, tight;
    Biquad preEmph, postEmph;
    Adaa<TanhShape> a1, a2;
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
