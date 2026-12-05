#pragma once
#include "../Common/Filters.h"

namespace sidb
{
struct TransientSettings
{
    float attack = 0;       // -1..1
    float sustain = 0;      // -1..1
    float sensitivity = 0.5f;
    float outputDb = 0;
};

/** Level-independent transient shaper built from the difference of envelope followers. */
class TransientShaper
{
public:
    void prepare (double sampleRate) noexcept { fs = sampleRate; set (s); reset(); }
    void reset() noexcept { fast.reset(); slow.reset(); shortRel.reset(); longRel.reset(); smooth.s = 1.0; }
    void set (const TransientSettings& n) noexcept
    {
        s = n;
        fast.set (0.3f, 60.0f, fs);
        slow.set (12.0f + 30.0f * (1.0f - s.sensitivity), 60.0f, fs);
        shortRel.set (4.0f, 60.0f, fs);
        longRel.set (4.0f, 250.0f + 600.0f * s.sensitivity, fs);
        smooth.set (500.0, fs);
        out = dbToGain (s.outputDb);
    }
    void process (float* const* ch, int numCh, int n) noexcept
    {
        if (s.attack == 0 && s.sustain == 0 && s.outputDb == 0) return;
        for (int i = 0; i < n; ++i)
        {
            float p = 0;
            for (int c = 0; c < numCh; ++c) p = std::max (p, std::abs (ch[c][i]));
            const float f = fast.process (p), sl = slow.process (p), a = shortRel.process (p), b = longRel.process (p);
            const float onset = std::clamp ((gainToDb (f) - gainToDb (sl)) / 12.0f, 0.0f, 1.0f);
            const float tail  = std::clamp ((gainToDb (b) - gainToDb (a)) / 12.0f, 0.0f, 1.0f);
            const float quiet = std::clamp ((gainToDb (b) + 60.0f) / 12.0f, 0.0f, 1.0f);   // never lift the noise floor
            const float db = (s.attack * onset * 10.0f + s.sustain * tail * 10.0f) * quiet;
            const float g = smooth.lp (dbToGain (db));
            for (int c = 0; c < numCh; ++c) ch[c][i] *= g * out;
        }
    }
private:
    TransientSettings s;
    double fs = 48000;
    Envelope fast, slow, shortRel, longRel;
    OnePole smooth;
    float out = 1;
};
} // namespace sidb
