#pragma once
#include "../Common/Filters.h"

namespace sidb
{
/** Silicon diode pair parameters (1N4148-like). */
struct DiodePair
{
    static constexpr double Is = 2.52e-9;
    static constexpr double nVt = 1.752 * 25.85e-3;
};

/** Solves C dv/dt = iin - v / R - 2 Is sinh(v / nVt) with the trapezoidal rule and a
    damped Newton iteration. This is the nonlinear state-space core of both diode models. */
class DiodeNode
{
public:
    void prepare (double capacitance, double fs) noexcept { C = capacitance; T = 1.0 / fs; reset(); }
    void reset() noexcept { v = 0; fPrev = 0; }

    double process (double iin, double R) noexcept
    {
        const double g = 1.0 / R, h = 0.5 * T / C;
        const double rhs = v + h * fPrev;
        double x = v, fx = 0;
        for (int i = 0; i < 24; ++i)
        {
            const double e = std::exp (x / DiodePair::nVt), ei = 1.0 / e;
            const double sh = 0.5 * (e - ei), ch = 0.5 * (e + ei);
            fx = iin - g * x - 2.0 * DiodePair::Is * sh;
            const double F  = x - rhs - h * fx;
            const double dF = 1.0 + h * (g + 2.0 * DiodePair::Is * ch / DiodePair::nVt);
            const double step = std::clamp (F / dF, -0.08, 0.08);
            x -= step;
            if (std::abs (step) < 1.0e-7) break;
        }
        x = std::clamp (x, -1.5, 1.5);
        const double e = std::exp (x / DiodePair::nVt);
        fPrev = iin - g * x - DiodePair::Is * (e - 1.0 / e);
        v = flushTiny (x);
        return v;
    }
private:
    double C = 10.0e-9, T = 1.0 / 192000.0, v = 0, fPrev = 0;
};

/** 12AX7 common-cathode stage: Koren triode equation solved against its plate load line,
    tabulated once. Output is normalised, non-inverted, roughly +-1. */
class TriodeTable
{
public:
    static const TriodeTable& get() { static const TriodeTable t; return t; }

    /** vg: grid signal in volts around the bias point. */
    float lookup (float vg) const noexcept
    {
        const float p = std::clamp ((vg - kMin) / (kMax - kMin), 0.0f, 1.0f) * (float) (kSize - 1);
        const int i = std::min ((int) p, kSize - 2);
        const float fr = p - (float) i;
        return table[(size_t) i] + fr * (table[(size_t) i + 1] - table[(size_t) i]);
    }

private:
    static constexpr int kSize = 4096;
    static constexpr float kMin = -12.0f, kMax = 12.0f;
    std::array<float, kSize> table {};

    static double plateVoltage (double vgk) noexcept
    {
        constexpr double mu = 100, ex = 1.4, kg1 = 1060, kp = 600, kvb = 300, supply = 300, rl = 100.0e3;
        double lo = 0, hi = supply;
        for (int i = 0; i < 60; ++i)
        {
            const double vp = 0.5 * (lo + hi);
            const double z = kp * (1.0 / mu + vgk / std::sqrt (kvb + vp * vp));
            const double e1 = vp / kp * (z > 40 ? z : std::log1p (std::exp (z)));
            const double ip = e1 > 0 ? 2.0 * std::pow (e1, ex) / kg1 : 0.0;
            (vp + rl * ip > supply ? hi : lo) = vp;
        }
        return 0.5 * (lo + hi);
    }

    TriodeTable()
    {
        constexpr double bias = -1.5;
        const double vq = plateVoltage (bias);
        for (int i = 0; i < kSize; ++i)
        {
            const double s = kMin + (kMax - kMin) * i / (double) (kSize - 1);
            double vg = bias + s;
            if (vg > 0) vg = vg / (1.0 + 2.5 * vg);          // grid conduction through source impedance
            table[(size_t) i] = (float) ((vq - plateVoltage (vg)) / 120.0);
        }
    }
};

/** Triode stage with the two behaviours that make tubes feel alive: grid blocking
    (coupling capacitor charges when the grid conducts) and cathode bias drift. */
class TriodeStage
{
public:
    void prepare (double fs) noexcept
    {
        chargeA = timeCoeff (4.0f, fs); leakA = timeCoeff (90.0f, fs);
        cathode.set (6.0, fs); miller.set (14000.0, fs); couple.set (12.0, fs);
        reset();
    }
    void reset() noexcept { shift = 0; cathode.reset(); miller.reset(); couple.reset(); }
    /** Scales grid-leak bias shift ("blocking"): 1 = full, lower values keep a cranked stage from sputtering. */
    void setBlocking (float amount) noexcept { blocking = amount; }

    float process (float x, float gain, float biasVolts) noexcept
    {
        const float grid = x * gain - shift * blocking + biasVolts;
        const float over = std::max (0.0f, grid - 1.5f);
        shift = over > shift ? over + chargeA * (shift - over) : shift * leakA;
        const float y = TriodeTable::get().lookup (grid - cathode.lp (std::abs (grid)) * 0.12f);
        return couple.hp (miller.lp (y));
    }
private:
    float shift = 0, chargeA = 0, leakA = 0, blocking = 1.0f;
    OnePole cathode, miller, couple;
};
} // namespace sidb
