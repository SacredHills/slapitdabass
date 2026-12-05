#pragma once
#include "../Common/Filters.h"

namespace sidb
{
inline constexpr int kEqBands = 8;

struct EqBandSettings
{
    bool on = false;
    int type = 0;                    // FilterType
    float freq = 1000, gainDb = 0, q = 0.9f;
    bool dynamic = false;
    int slope = 0;                   // high/low pass only: 0..3 = 12, 24, 36, 48 dB/oct
    float thresholdDb = -24, rangeDb = -6;   // range: gain change applied above threshold
};

inline constexpr int kMaxEqSections = 4;

/** Biquads that make up one EQ band; returns how many are used. Pass filters steeper than
    12 dB/oct are Butterworth cascades, with Q (relative to 0.9) adding resonance at the corner. */
inline int eqSections (FilterType t, double freq, double q, double gainDb, int slope, double fs,
                       std::array<BiquadCoeffs, kMaxEqSections>& out) noexcept
{
    const bool pass = t == FilterType::HighPass || t == FilterType::LowPass;
    const int n = pass ? std::clamp (slope, 0, kMaxEqSections - 1) + 1 : 1;
    if (n == 1) { out[0] = BiquadCoeffs::make (t, freq, q, gainDb, fs); return 1; }
    for (int k = 0; k < n; ++k)
    {
        double sq = 1.0 / (2.0 * std::cos (kPi * (2 * k + 1) / (4.0 * n)));
        if (k == n - 1) sq *= q / 0.9;
        out[(size_t) k] = BiquadCoeffs::make (t, freq, sq, 0.0, fs);
    }
    return n;
}

/** Eight-band parametric EQ; each bell/shelf band can become a dynamic band whose gain
    follows the level of the incoming signal around its frequency. */
class Equalizer
{
public:
    void prepare (double sampleRate) noexcept { fs = sampleRate; reset(); }
    void reset() noexcept
    {
        for (auto& b : band)
        {
            for (auto& ch : b.filt) for (auto& f : ch) f.reset();
            for (auto& d : b.det) d.reset();
            b.env.reset(); b.dynDb = 0;
        }
    }
    void set (bool bypass, const std::array<EqBandSettings, kEqBands>& s) noexcept
    {
        bypassed = bypass;
        for (int i = 0; i < kEqBands; ++i)
        {
            auto& b = band[(size_t) i];
            if (b.s.on != s[(size_t) i].on || b.s.type != s[(size_t) i].type || b.s.slope != s[(size_t) i].slope)
                for (auto& ch : b.filt) for (auto& f : ch) f.reset();
            b.s = s[(size_t) i];
            for (auto& d : b.det)
            {
                const auto t = (FilterType) b.s.type;
                d.set (b.s.freq, t == FilterType::Bell ? std::max (0.5f, b.s.q) : 0.5f, fs);
            }
            b.env.set (5.0f, 120.0f, fs);
        }
    }
    void process (float* const* ch, int numCh, int n) noexcept
    {
        if (bypassed) return;
        for (auto& b : band)
        {
            if (! b.s.on) continue;
            const auto type = (FilterType) b.s.type;
            const bool dyn = b.s.dynamic && (type == FilterType::Bell || type == FilterType::LowShelf || type == FilterType::HighShelf);
            if (dyn)
            {
                for (int i = 0; i < n; ++i)
                {
                    float p = 0;
                    for (int c = 0; c < numCh; ++c)
                    {
                        float lp, bp, hp;
                        b.det[(size_t) c].process (ch[c][i], lp, bp, hp);
                        const float d = type == FilterType::LowShelf ? lp : type == FilterType::HighShelf ? hp : (float) (bp * b.det[(size_t) c].k);
                        p = std::max (p, std::abs (d));
                    }
                    b.env.process (p);
                }
                // Full range is reached 12 dB above the threshold.
                const float amount = std::clamp ((gainToDb (b.env.v) - b.s.thresholdDb) / 12.0f, 0.0f, 1.0f);
                b.dynDb = amount * b.s.rangeDb;
            }
            else b.dynDb = 0;

            std::array<BiquadCoeffs, kMaxEqSections> coeffs;
            const int sections = eqSections (type, b.s.freq, b.s.q, b.s.gainDb + b.dynDb, b.s.slope, fs, coeffs);
            for (int cidx = 0; cidx < numCh; ++cidx)
                for (int k = 0; k < sections; ++k)
                {
                    auto& f = b.filt[(size_t) cidx][(size_t) k];
                    f.c = coeffs[(size_t) k];
                    for (int i = 0; i < n; ++i) ch[cidx][i] = f.process (ch[cidx][i]);
                }
        }
    }
    float dynamicGainDb (int i) const noexcept { return band[(size_t) i].dynDb; }
private:
    struct Band
    {
        EqBandSettings s;
        std::array<std::array<Biquad, kMaxEqSections>, kMaxChannels> filt;
        std::array<Svf, kMaxChannels> det;
        Envelope env;
        float dynDb = 0;
    };
    std::array<Band, kEqBands> band;
    double fs = 48000;
    bool bypassed = false;
};
} // namespace sidb
