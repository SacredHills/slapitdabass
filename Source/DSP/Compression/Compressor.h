#pragma once
#include "../Common/Filters.h"

namespace sidb
{
struct CompSettings
{
    bool on = false;
    float thresholdDb = -18, ratio = 4, attackMs = 10, releaseMs = 120, kneeDb = 6, makeupDb = 0, mix = 1;
    float rmsBlend = 0;        // 0 = peak detector, 1 = RMS detector
    float rmsWindowMs = 10;
    float sidechainHpHz = 20;
    float link = 1;            // stereo linking amount
};

class Compressor
{
public:
    void prepare (double sampleRate) noexcept { fs = sampleRate; reset(); }
    void reset() noexcept
    {
        for (int c = 0; c < kMaxChannels; ++c) { gr[(size_t) c] = 0; ms[(size_t) c] = 0; sc[(size_t) c].reset(); }
        meter = 0;
    }
    void set (const CompSettings& n) noexcept
    {
        s = n;
        att = timeCoeff (s.attackMs, fs);
        rel = timeCoeff (s.releaseMs, fs);
        rmsC = timeCoeff (s.rmsWindowMs, fs);
        for (auto& f : sc) f.set (s.sidechainHpHz, fs);
        makeup = dbToGain (s.makeupDb);
    }

    /** Static curve: gain reduction in dB (>= 0) for a detector level in dB. */
    static float reductionDb (float levelDb, const CompSettings& s) noexcept
    {
        const float slope = 1.0f - 1.0f / std::max (1.0f, s.ratio);
        const float over = levelDb - s.thresholdDb, knee = std::max (0.0f, s.kneeDb);
        if (2.0f * over <= -knee) return 0.0f;
        if (2.0f * over >= knee)  return slope * over;
        const float t = over + knee * 0.5f;
        return slope * t * t / (2.0f * knee);
    }

    void process (float* const* ch, int numCh, int n) noexcept
    {
        if (! s.on) { meter = 0; return; }
        float worst = 0;
        for (int i = 0; i < n; ++i)
        {
            std::array<float, kMaxChannels> target {};
            for (int c = 0; c < numCh; ++c)
            {
                const float d = sc[(size_t) c].hp (ch[c][i]);
                ms[(size_t) c] = d * d + rmsC * (ms[(size_t) c] - d * d);
                if (ms[(size_t) c] < 1.0e-18f) ms[(size_t) c] = 0;
                const float level = (1.0f - s.rmsBlend) * std::abs (d) + s.rmsBlend * std::sqrt (2.0f * ms[(size_t) c]);
                target[(size_t) c] = reductionDb (gainToDb (level), s);
            }
            if (numCh == 2)
            {
                const float m = std::max (target[0], target[1]);
                target[0] += s.link * (m - target[0]);
                target[1] += s.link * (m - target[1]);
            }
            for (int c = 0; c < numCh; ++c)
            {
                auto& g = gr[(size_t) c];
                const float t = target[(size_t) c];
                g = t + (t > g ? att : rel) * (g - t);
                if (g < 1.0e-6f) g = 0;
                worst = std::max (worst, g);
                const float wet = ch[c][i] * dbToGain (-g) * makeup;
                ch[c][i] += s.mix * (wet - ch[c][i]);
            }
        }
        meter = worst;
    }
    float gainReductionDb() const noexcept { return meter; }

private:
    CompSettings s;
    double fs = 48000;
    float att = 0, rel = 0, rmsC = 0, makeup = 1, meter = 0;
    std::array<float, kMaxChannels> gr {}, ms {};
    std::array<OnePole, kMaxChannels> sc;
};
} // namespace sidb
