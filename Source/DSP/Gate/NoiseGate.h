#pragma once
#include "../Common/Filters.h"

namespace sidb
{
struct GateSettings
{
    bool on = false;
    float thresholdDb = -55, attackMs = 0.5f, holdMs = 40, releaseMs = 120, rangeDb = 60, hysteresisDb = 6;
};

/** Stereo-linked gate with hysteresis and hold. Gain moves smoothly in dB, so no clicks. */
class NoiseGate
{
public:
    void prepare (double sampleRate) noexcept { fs = sampleRate; reset(); }
    void reset() noexcept
    {
        env.reset(); for (auto& f : hp) f.reset();
        att = s.rangeDb; open = false; hold = 0;
    }
    void set (const GateSettings& n) noexcept
    {
        s = n;
        env.set (0.05f, 15.0f, fs);
        attC = timeCoeff (s.attackMs, fs);
        relC = timeCoeff (s.releaseMs, fs);
        holdSamples = (int) (s.holdMs * 0.001 * fs);
        for (auto& f : hp) f.set (25.0, fs);
    }
    void process (float* const* ch, int numCh, int n) noexcept
    {
        if (! s.on) { open = true; att = 0; return; }
        const float openT = dbToGain (s.thresholdDb), closeT = dbToGain (s.thresholdDb - s.hysteresisDb);
        for (int i = 0; i < n; ++i)
        {
            float peak = 0;
            for (int c = 0; c < numCh; ++c) peak = std::max (peak, std::abs (hp[(size_t) c].hp (ch[c][i])));
            const float e = env.process (peak);
            if (e >= openT)                 { open = true; hold = holdSamples; }
            else if (open && e < closeT)    { if (hold > 0) --hold; else open = false; }
            const float target = open ? 0.0f : s.rangeDb;
            att = target + (target < att ? attC : relC) * (att - target);
            const float g = dbToGain (-att);
            for (int c = 0; c < numCh; ++c) ch[c][i] *= g;
        }
    }
    bool isOpen() const noexcept         { return open; }
    float attenuationDb() const noexcept { return att; }
private:
    GateSettings s;
    double fs = 48000;
    Envelope env;
    std::array<OnePole, kMaxChannels> hp;
    float att = 60, attC = 0, relC = 0;
    int holdSamples = 0, hold = 0;
    bool open = false;
};
} // namespace sidb
