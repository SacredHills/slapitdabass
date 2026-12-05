#pragma once
#include "../Common/Math.h"

namespace sidb
{
/** Time-domain (SOLA style) shifter tuned for bass: a read head moves at the pitch ratio and,
    when it drifts too far, jumps to the best-correlating position with a crossfade. */
class PitchShifter
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        int size = 1; while (size < (int) (0.25 * fs)) size <<= 1;
        for (auto& b : buf) b.assign ((size_t) size, 0.0f);
        mask = size - 1;
        minD = 0.008 * fs; nominal = 0.035 * fs; maxD = 0.062 * fs;
        fadeLen = (int) (0.008 * fs); corrLen = (int) (0.012 * fs);
        reset();
    }
    void reset() noexcept
    {
        for (auto& b : buf) std::fill (b.begin(), b.end(), 0.0f);
        write = 0; delay = nominal; oldDelay = nominal; fade = 0;
    }
    int latency() const noexcept { return (int) std::lround (nominal); }
    void setSemitones (float st) noexcept { ratio = std::pow (2.0, st / 12.0); }

    void process (float* const* ch, int numCh, int n) noexcept
    {
        for (int i = 0; i < n; ++i)
        {
            for (int c = 0; c < numCh; ++c) buf[(size_t) c][(size_t) write] = ch[c][i];
            for (int c = 0; c < numCh; ++c)
            {
                float y = read (c, delay);
                if (fade > 0)
                {
                    const float t = (float) fade / (float) fadeLen;
                    y = y * (1.0f - t) + read (c, oldDelay) * t;
                }
                ch[c][i] = y;
            }
            write = (write + 1) & mask;
            delay += 1.0 - ratio;
            oldDelay += 1.0 - ratio;
            if (fade > 0) --fade;
            else if (delay < minD || delay > maxD) splice();
        }
    }

private:
    float read (int c, double d) const noexcept
    {
        const double pos = (double) write - std::max (1.0, d);
        const int i = (int) std::floor (pos);
        const float f = (float) (pos - i);
        const auto& b = buf[(size_t) c];
        const float ym = b[(size_t) ((i - 1) & mask)], y0 = b[(size_t) (i & mask)], y1 = b[(size_t) ((i + 1) & mask)], y2 = b[(size_t) ((i + 2) & mask)];
        const float c1 = 0.5f * (y1 - ym), c2 = ym - 2.5f * y0 + 2.0f * y1 - 0.5f * y2, c3 = 0.5f * (y2 - ym) + 1.5f * (y0 - y1);
        return ((c3 * f + c2) * f + c1) * f + y0;
    }

    void splice() noexcept
    {
        // Search for a jump target whose following audio best matches the current position.
        const int cur = (int) delay;
        const int lo = (int) (nominal - 0.018 * fs), hi = (int) (nominal + 0.018 * fs);
        const int step = std::max (1, (int) (fs / 24000.0));
        const auto& b = buf[0];
        double best = -2.0; int bestD = (int) nominal;
        for (int d = lo; d <= hi; d += step)
        {
            double xy = 0, yy = 1.0e-12, xx = 1.0e-12;
            for (int k = 0; k < corrLen; k += 2 * step)
            {
                const float x = b[(size_t) ((write - cur - k) & mask)], y = b[(size_t) ((write - d - k) & mask)];
                xy += x * y; yy += y * y; xx += x * x;
            }
            const double r = xy / std::sqrt (xx * yy);
            if (r > best) { best = r; bestD = d; }
        }
        oldDelay = delay;
        delay = bestD + (delay - cur);
        fade = fadeLen;
    }

    std::array<std::vector<float>, kMaxChannels> buf;
    double fs = 48000, ratio = 1.0, delay = 0, oldDelay = 0, minD = 0, nominal = 0, maxD = 0;
    int write = 0, mask = 0, fade = 0, fadeLen = 1, corrLen = 1;
};
} // namespace sidb
