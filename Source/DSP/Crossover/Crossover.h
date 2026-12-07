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

/** Three = linked LR split into three, Two = linked LR split into two, Full = one band,
    Free = three independent parallel filters (low-pass, band-pass, high-pass) as on a graphic EQ:
    each has its own frequency, they overlap and may leave dips where they cross. */
enum class BandMode { Three = 0, Two = 1, Full = 2, Free = 3 };

/** Phase-compensated 1/2/3-band splitter for one channel.
    In three-band mode the low band also passes through the upper split's all-pass,
    so the three outputs sum to an all-pass response. */
class Crossover
{
public:
    void set (BandMode m, double f1, double f2, int order, double fs, double midCentre = 500.0) noexcept
    {
        mode = m;
        if (m == BandMode::Free)
        {
            // each edge is a cascade of one-pole sections: 1, 2, 4 or 8 of them (6/12/24/48 dB/oct) for the
            // low and high bands; the mid band's edges use half as many (at least one)
            nEdge = 1 << std::clamp (order, 0, 3);
            nMid = std::max (1, nEdge / 2);
            for (int i = 0; i < 8; ++i) { fl[(size_t) i].set (f1, fs); fh[(size_t) i].set (f2, fs); fm1[(size_t) i].set (midCentre / 4.0, fs); fm2[(size_t) i].set (midCentre * 4.0, fs); }
            return;
        }
        f2 = std::max (f2, f1 * 1.5);
        lower.set (f1, order, fs);
        upper.set (f2, order, fs);
        comp.set (f2, order, fs);
    }
    void process (float x, float& low, float& mid, float& high) noexcept
    {
        if (mode == BandMode::Full) { low = 0; mid = x; high = 0; return; }
        if (mode == BandMode::Free)
        {
            low = x;  for (int i = 0; i < nEdge; ++i) low = fl[(size_t) i].lp (low);
            high = x; for (int i = 0; i < nEdge; ++i) high = fh[(size_t) i].hp (high);
            mid = x;
            for (int i = 0; i < nMid; ++i) mid = fm1[(size_t) i].hp (mid);
            for (int i = 0; i < nMid; ++i) mid = fm2[(size_t) i].lp (mid);
            return;
        }
        float lo, rest;
        lower.process (x, lo, rest);
        if (mode == BandMode::Two) { low = lo; mid = rest; high = 0; return; }
        upper.process (rest, mid, high);
        float a, b;
        comp.process (lo, a, b);
        low = a + b;
    }
    void reset() noexcept { lower.reset(); upper.reset(); comp.reset(); for (auto& arr : { &fl, &fh, &fm1, &fm2 }) for (auto& f : *arr) f.reset(); }
private:
    LinkwitzRiley lower, upper, comp;
    std::array<OnePole, 8> fl, fh, fm1, fm2;
    int nEdge = 2, nMid = 1;
    BandMode mode = BandMode::Three;
};
} // namespace sidb
