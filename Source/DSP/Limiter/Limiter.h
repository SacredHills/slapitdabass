#pragma once
#include "../Common/Math.h"

namespace sidb
{
/** Look-ahead peak limiter. Sliding-minimum gain followed by a moving average guarantees
    that no output sample exceeds the ceiling. Stereo linked. */
class Limiter
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        L = std::max (8, (int) std::lround (0.0015 * fs));
        for (auto& d : delay) { d.prepare (L); d.setDelay (L); }
        q.assign ((size_t) L + 2, {});
        avg.assign ((size_t) L, 1.0f);
        reset();
    }
    void reset() noexcept
    {
        for (auto& d : delay) d.reset();
        std::fill (avg.begin(), avg.end(), 1.0f);
        sum = (double) L; avgPos = 0; head = tail = 0; t = 0; held = 1; meter = 0;
    }
    int latency() const noexcept { return L; }
    void set (bool enabled, float ceilingDb, float releaseMs) noexcept
    {
        on = enabled;
        ceiling = dbToGain (ceilingDb);
        rel = timeCoeff (releaseMs, fs);
    }
    void process (float* const* ch, int numCh, int n) noexcept
    {
        float worst = 1.0f;
        const int cap = (int) q.size();
        for (int i = 0; i < n; ++i)
        {
            float peak = 0;
            for (int c = 0; c < numCh; ++c) peak = std::max (peak, std::abs (ch[c][i]));
            const float need = (on && peak > ceiling) ? ceiling / peak : 1.0f;

            while (head != tail && q[(size_t) ((tail + cap - 1) % cap)].g >= need) tail = (tail + cap - 1) % cap;
            q[(size_t) tail] = { need, t }; tail = (tail + 1) % cap;
            if (q[(size_t) head].t < t - L) head = (head + 1) % cap;
            const float m = q[(size_t) head].g;
            ++t;

            held = std::min (m, 1.0f + rel * (held - 1.0f));
            sum += (double) held - (double) avg[(size_t) avgPos];
            avg[(size_t) avgPos] = held;
            if (++avgPos == L)
            {
                avgPos = 0;
                sum = 0; for (float v : avg) sum += v;      // cancel float drift
            }
            const float g = (float) (sum / L);
            worst = std::min (worst, g);
            for (int c = 0; c < numCh; ++c)
            {
                float y = delay[(size_t) c].process (ch[c][i]) * g;
                if (on) y = std::clamp (y, -ceiling, ceiling);   // guards rounding only
                ch[c][i] = y;
            }
        }
        meter = -gainToDb (worst);
    }
    float gainReductionDb() const noexcept { return meter; }
private:
    struct Entry { float g = 1; long long t = 0; };
    double fs = 48000, sum = 0;
    int L = 72, avgPos = 0, head = 0, tail = 0;
    long long t = 0;
    std::array<Delay, kMaxChannels> delay;
    std::vector<Entry> q;
    std::vector<float> avg;
    float ceiling = 1, rel = 0, held = 1, meter = 0;
    bool on = true;
};
} // namespace sidb
