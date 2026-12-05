#pragma once
#include "Math.h"
#include <complex>

namespace sidb
{
/** First-order TPT low-pass / high-pass. */
struct OnePole
{
    double G = 0, s = 0;
    void set (double fc, double fs) noexcept
    {
        const double g = std::tan (kPi * std::clamp (fc, 1.0, fs * 0.45) / fs);
        G = g / (1.0 + g);
    }
    float lp (float x) noexcept
    {
        const double v = (x - s) * G, y = v + s;
        s = flushTiny (y + v);
        return (float) y;
    }
    float hp (float x) noexcept { return x - lp (x); }
    void reset() noexcept { s = 0; }
};

/** TPT state-variable filter; stable under modulation. Gives LP and HP together. */
struct Svf
{
    double a1 = 0, a2 = 0, a3 = 0, k = 1.4142135623730951, ic1 = 0, ic2 = 0;
    void set (double fc, double q, double fs) noexcept
    {
        const double g = std::tan (kPi * std::clamp (fc, 5.0, fs * 0.45) / fs);
        k = 1.0 / q;
        a1 = 1.0 / (1.0 + g * (g + k)); a2 = g * a1; a3 = g * a2;
    }
    void process (float x, float& lp, float& bp, float& hp) noexcept
    {
        const double v3 = x - ic2;
        const double v1 = a1 * ic1 + a2 * v3;
        const double v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = flushTiny (2.0 * v1 - ic1);
        ic2 = flushTiny (2.0 * v2 - ic2);
        lp = (float) v2; bp = (float) v1; hp = (float) (x - k * v1 - v2);
    }
    float lowpass (float x) noexcept  { float l, b, h; process (x, l, b, h); return l; }
    float highpass (float x) noexcept { float l, b, h; process (x, l, b, h); return h; }
    float bandpass (float x) noexcept { float l, b, h; process (x, l, b, h); return (float) (b * k); }
    void reset() noexcept { ic1 = ic2 = 0; }
};

enum class FilterType { Bell = 0, LowShelf, HighShelf, HighPass, LowPass, Notch };

/** Biquad coefficients (RBJ cookbook), a0 normalised. */
struct BiquadCoeffs
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;

    static BiquadCoeffs make (FilterType t, double fc, double q, double gainDb, double fs) noexcept
    {
        fc = std::clamp (fc, 5.0, fs * 0.47);
        q = std::max (q, 0.05);
        const double w = 2.0 * kPi * fc / fs, cs = std::cos (w), sn = std::sin (w);
        const double al = sn / (2.0 * q), A = std::pow (10.0, gainDb / 40.0), sq = 2.0 * std::sqrt (A) * al;
        double b0 = 1, b1 = 0, b2 = 0, a0 = 1, a1 = 0, a2 = 0;
        switch (t)
        {
            case FilterType::Bell:
                b0 = 1 + al * A; b1 = -2 * cs; b2 = 1 - al * A; a0 = 1 + al / A; a1 = -2 * cs; a2 = 1 - al / A; break;
            case FilterType::LowShelf:
                b0 = A * ((A + 1) - (A - 1) * cs + sq); b1 = 2 * A * ((A - 1) - (A + 1) * cs); b2 = A * ((A + 1) - (A - 1) * cs - sq);
                a0 = (A + 1) + (A - 1) * cs + sq; a1 = -2 * ((A - 1) + (A + 1) * cs); a2 = (A + 1) + (A - 1) * cs - sq; break;
            case FilterType::HighShelf:
                b0 = A * ((A + 1) + (A - 1) * cs + sq); b1 = -2 * A * ((A - 1) + (A + 1) * cs); b2 = A * ((A + 1) + (A - 1) * cs - sq);
                a0 = (A + 1) - (A - 1) * cs + sq; a1 = 2 * ((A - 1) - (A + 1) * cs); a2 = (A + 1) - (A - 1) * cs - sq; break;
            case FilterType::HighPass:
                b0 = (1 + cs) / 2; b1 = -(1 + cs); b2 = b0; a0 = 1 + al; a1 = -2 * cs; a2 = 1 - al; break;
            case FilterType::LowPass:
                b0 = (1 - cs) / 2; b1 = 1 - cs; b2 = b0; a0 = 1 + al; a1 = -2 * cs; a2 = 1 - al; break;
            case FilterType::Notch:
                b0 = 1; b1 = -2 * cs; b2 = 1; a0 = 1 + al; a1 = -2 * cs; a2 = 1 - al; break;
        }
        return { b0 / a0, b1 / a0, b2 / a0, a1 / a0, a2 / a0 };
    }

    double magnitude (double f, double fs) const noexcept
    {
        const std::complex<double> z = std::polar (1.0, -2.0 * kPi * f / fs);
        return std::abs ((b0 + z * (b1 + z * b2)) / (1.0 + z * (a1 + z * a2)));
    }
};

/** Transposed direct form II, double state for accuracy at low frequencies. */
struct Biquad
{
    BiquadCoeffs c;
    double s1 = 0, s2 = 0;
    void set (FilterType t, double fc, double q, double gainDb, double fs) noexcept { c = BiquadCoeffs::make (t, fc, q, gainDb, fs); }
    float process (float x) noexcept
    {
        const double y = c.b0 * x + s1;
        s1 = flushTiny (c.b1 * x - c.a1 * y + s2);
        s2 = flushTiny (c.b2 * x - c.a2 * y);
        return (float) y;
    }
    void reset() noexcept { s1 = s2 = 0; }
};

/** Peak envelope follower with independent attack / release. */
struct Envelope
{
    float att = 0, rel = 0, v = 0;
    void set (float attackMs, float releaseMs, double fs) noexcept { att = timeCoeff (attackMs, fs); rel = timeCoeff (releaseMs, fs); }
    float process (float x) noexcept
    {
        const float a = std::abs (x);
        v = a + (a > v ? att : rel) * (v - a);
        if (v < 1.0e-12f) v = 0;
        return v;
    }
    void reset() noexcept { v = 0; }
};
} // namespace sidb
