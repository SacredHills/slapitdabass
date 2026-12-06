#pragma once
#include "../Common/Filters.h"

namespace sidb
{
/** One Linkwitz-Riley split. order: 0 = LR2 (12 dB/oct), 1 = LR4 (24), 2 = LR8 (48), 3 = LR16 (96).
    low + high is always an all-pass (flat magnitude). */
class LinkwitzRiley
{
public:
    void set (double fc, int order, double fs) noexcept
    {
        ord = std::clamp (order, 0, 3);
        static constexpr double q[4][8] = { { 0.5, 0, 0, 0, 0, 0, 0, 0 },
                                            { 0.70710678, 0.70710678, 0, 0, 0, 0, 0, 0 },
                                            { 0.54119610, 1.30656296, 0.54119610, 1.30656296, 0, 0, 0, 0 },
                                            { 0.50979558, 0.60134489, 0.89997622, 2.56291545,
                                              0.50979558, 0.60134489, 0.89997622, 2.56291545 } };
        sections = ord == 0 ? 1 : ord == 1 ? 2 : ord == 2 ? 4 : 8;
        for (int i = 0; i < sections; ++i)
        {
            lp[(size_t) i].set (fc, q[ord][i], fs);
            hp[(size_t) i].set (fc, q[ord][i], fs);
        }
    }
    void process (float x, float& low, float& high) noexcept
    {
        float l = x, h = x;
        for (int i = 0; i < sections; ++i)
        {
            l = lp[(size_t) i].lowpass (l);
            h = hp[(size_t) i].highpass (h);
        }
        low = l;
        high = ord == 0 ? -h : h;     // LR2 needs the high branch inverted
    }
    void reset() noexcept
    {
        for (auto& f : lp) f.reset();
        for (auto& f : hp) f.reset();
    }
private:
    std::array<Svf, 8> lp, hp;
    int ord = 1, sections = 2;
};

enum class BandMode { Three = 0, Two = 1, Full = 2 };

/** Phase-compensated 1/2/3-band splitter for one channel.
    In three-band mode the low band also passes through the upper split's all-pass,
    so the three outputs sum to an all-pass response. */
class Crossover
{
public:
    void set (BandMode m, double f1, double f2, int order, double fs) noexcept
    {
        mode = m;
        f2 = std::max (f2, f1 * 1.5);
        lower.set (f1, order, fs);
        upper.set (f2, order, fs);
        comp.set (f2, order, fs);
    }
    void process (float x, float& low, float& mid, float& high) noexcept
    {
        if (mode == BandMode::Full) { low = 0; mid = x; high = 0; return; }
        float lo, rest;
        lower.process (x, lo, rest);
        if (mode == BandMode::Two) { low = lo; mid = rest; high = 0; return; }
        upper.process (rest, mid, high);
        float a, b;
        comp.process (lo, a, b);
        low = a + b;
    }
    void reset() noexcept { lower.reset(); upper.reset(); comp.reset(); }
private:
    LinkwitzRiley lower, upper, comp;
    BandMode mode = BandMode::Three;
};
} // namespace sidb
