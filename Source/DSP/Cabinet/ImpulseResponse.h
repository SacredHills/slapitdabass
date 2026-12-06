#pragma once
#include "../Common/Filters.h"
#include <string>

namespace sidb
{
struct ImpulseResponse
{
    std::vector<float> left, right;   // right may be empty (mono IR)
    double sampleRate = 48000;
    bool userSupplied = false;         // virtual mics are not applied to the user's own IRs
};

inline constexpr int kNumFactoryIrs = 11;
inline constexpr double kMaxIrSeconds = 0.5;

inline const char* factoryIrName (int i)
{
    static const char* names[kNumFactoryIrs] = { "Foundry 4x10", "Anvil 8x10", "Deep Well 1x15", "Razor 2x10", "Bunker 6x10", "Studio Direct",
                                                         "Basalt 8x10", "Monolith 8x10", "Slate 8x10", "Cavern 8x10", "Flint 8x10" };
    return names[std::clamp (i, 0, kNumFactoryIrs - 1)];
}

/** Removes the silence before the first arrival and the inaudible tail of a recorded IR. Without this
    the cab would sit tens of milliseconds behind the low band, which bypasses it. Channels are cut
    together so stereo timing is kept. */
inline void trimIr (ImpulseResponse& ir)
{
    float peak = 0;
    for (const auto* c : { &ir.left, &ir.right }) for (float v : *c) peak = std::max (peak, std::abs (v));
    if (peak <= 0) return;
    const float startLevel = peak * 0.05f, tailLevel = peak * 3.0e-4f;       // -26 dB arrival, -70 dB tail
    size_t first = ir.left.size(), last = 0;
    for (const auto* c : { &ir.left, &ir.right })
        for (size_t i = 0; i < c->size(); ++i)
        {
            const float a = std::abs ((*c)[i]);
            if (a >= startLevel) first = std::min (first, i);
            if (a >= tailLevel) last = std::max (last, i);
        }
    if (first >= ir.left.size()) return;
    first = first > 16 ? first - 16 : 0;                                      // keep the pre-ringing
    const size_t end = std::min (ir.left.size(), last + 1 + 64);
    if (end <= first) return;
    for (auto* c : { &ir.left, &ir.right })
        if (! c->empty()) { c->erase (c->begin() + (long) std::min (end, c->size()), c->end()); c->erase (c->begin(), c->begin() + (long) first); }
    const size_t fade = std::min<size_t> (64, ir.left.size() / 4);
    for (auto* c : { &ir.left, &ir.right })
        for (size_t i = 0; i < fade && i < c->size(); ++i) (*c)[c->size() - 1 - i] *= (float) i / (float) fade;
}

/** Scales an IR so that its average magnitude response between 80 Hz and 1 kHz is unity. */
inline void normaliseIr (ImpulseResponse& ir)
{
    double sum = 0; int count = 0;
    for (double f = 80.0; f <= 1000.0; f *= 1.2, ++count)
    {
        double re = 0, im = 0;
        for (size_t n = 0; n < ir.left.size(); ++n)
        {
            const double w = 2.0 * kPi * f * (double) n / ir.sampleRate;
            re += ir.left[n] * std::cos (w); im -= ir.left[n] * std::sin (w);
        }
        sum += re * re + im * im;
    }
    if (count == 0 || sum <= 1.0e-12) return;
    const float g = (float) (1.0 / std::sqrt (sum / count));
    for (auto& v : ir.left)  v *= g;
    for (auto& v : ir.right) v *= g;
}

/** Original synthetic cabinet responses: a designed filter chain (box tuning, cone modes,
    roll-off) plus a few short internal reflections. Not measurements of any real product. */
inline ImpulseResponse makeFactoryIr (int index, double fs)
{
    struct Spec { double hp, hpQ, bump, bumpDb, scoop, scoopDb, cone1, cone1Db, cone2, cone2Db, lp, reflMs, reflGain; };
    static constexpr Spec specs[kNumFactoryIrs] = {
        { 48, 1.0, 100, 3.5, 420, -4.0, 1600, 3.0, 3200, 4.0, 5200, 0.71, 0.18 },   // 4x10
        { 52, 1.2,  90, 4.5, 500, -2.5, 1100, 3.0, 2400, 3.0, 4200, 1.13, 0.22 },   // 8x10
        { 34, 1.1,  65, 4.0, 350, -3.0,  900, 2.0, 1900, 1.5, 3200, 1.37, 0.20 },   // 1x15
        { 65, 0.9, 130, 3.0, 400, -5.0, 2200, 4.0, 4200, 4.5, 6500, 0.47, 0.15 },   // 2x10
        { 45, 1.1,  80, 4.0, 620, -4.5, 1400, 4.0, 2800, 3.5, 4800, 0.89, 0.20 },   // 6x10
        { 28, 0.7,  80, 0.8, 380, -1.0, 2000, 1.0, 5000, 1.0, 12000, 0.0, 0.0 },    // DI
        // Fitted to the tonal curves of reference 8x10 / SVT captures; the filters are our own.
        { 62, 1.98, 113, 7.9, 893, -12.0,  700, -6.3, 3121, 8.0, 5907, 0.9, 0.2 },   // Basalt: big low bump, deep scoop, 3k bite
        { 90, 1.07,  78, 5.1, 431, -12.0, 1120, -8.0, 3415, 7.6, 6442, 0.9, 0.2 },   // Monolith: low weight, clear presence
        { 90, 0.50, 111, 6.5, 764, -11.6, 1854, -4.4, 5797, 8.0, 3546, 0.9, 0.2 },   // Slate: even, darker top
        { 55, 1.38,  78, 9.3, 638, -12.0,  892, -8.0, 4059, 6.8, 4439, 0.9, 0.2 },   // Cavern: heaviest lows
        { 90, 0.64, 184,-2.0, 887,  -9.2, 1794, -8.0, 5766, 8.0, 3279, 0.9, 0.2 },   // Flint: flat, dry
    };
    const Spec& s = specs[std::clamp (index, 0, kNumFactoryIrs - 1)];

    ImpulseResponse ir;
    ir.sampleRate = fs;
    const int len = (int) (0.085 * fs);
    ir.left.assign ((size_t) len, 0.0f);
    ir.left[0] = 1.0f;
    if (s.reflGain > 0)
        for (int r = 1; r <= 4; ++r)
        {
            const int at = (int) (s.reflMs * r * r * 0.6 * 0.001 * fs) + r;
            if (at < len) ir.left[(size_t) at] += (float) (s.reflGain * std::pow (-0.7, r - 1));
        }

    std::array<Biquad, 7> f;
    f[0].set (FilterType::HighPass, s.hp, s.hpQ, 0, fs);
    f[1].set (FilterType::Bell, s.bump, 1.1, s.bumpDb, fs);
    f[2].set (FilterType::Bell, s.scoop, 0.9, s.scoopDb, fs);
    f[3].set (FilterType::Bell, s.cone1, 2.2, s.cone1Db, fs);
    f[4].set (FilterType::Bell, s.cone2, 2.8, s.cone2Db, fs);
    f[5].set (FilterType::LowPass, s.lp, 0.8, 0, fs);
    f[6].set (FilterType::LowPass, s.lp * 1.25, 0.6, 0, fs);
    for (auto& v : ir.left)
        for (auto& b : f) v = b.process (v);
    const int fade = len / 4;
    for (int i = 0; i < fade; ++i) ir.left[(size_t) (len - fade + i)] *= (float) (0.5 + 0.5 * std::cos (kPi * i / fade));
    normaliseIr (ir);
    return ir;
}

/** Windowed-sinc resampling for user IRs (off the audio thread). Level preserving as a filter. */
inline std::vector<float> resampleIr (const std::vector<float>& in, double from, double to)
{
    if (in.empty() || std::abs (from - to) < 0.5) return in;
    const double ratio = from / to, cutoff = std::min (1.0, to / from) * 0.97;
    const int half = (int) std::ceil (32 / cutoff);
    std::vector<float> out ((size_t) std::ceil ((double) in.size() / ratio));
    for (size_t n = 0; n < out.size(); ++n)
    {
        const double t = (double) n * ratio;
        const int c = (int) std::floor (t);
        double acc = 0;
        for (int i = c - half + 1; i <= c + half; ++i)
        {
            if (i < 0 || i >= (int) in.size()) continue;
            const double d = t - i, x = kPi * cutoff * d;
            const double sinc = std::abs (x) < 1.0e-9 ? 1.0 : std::sin (x) / x;
            const double w = 0.42 + 0.5 * std::cos (kPi * d / half) + 0.08 * std::cos (2 * kPi * d / half);
            acc += in[(size_t) i] * cutoff * sinc * w;
        }
        out[n] = (float) (acc * ratio);
    }
    return out;
}
} // namespace sidb
