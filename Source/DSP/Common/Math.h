#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <vector>

namespace sidb
{
inline constexpr double kPi = 3.14159265358979323846;
inline constexpr int kMaxChannels = 2;
inline constexpr int kChunk = 64;          // engine internal block size

inline float dbToGain (float db) noexcept   { return std::pow (10.0f, db * 0.05f); }
inline float gainToDb (float g) noexcept    { return 20.0f * std::log10 (std::max (g, 1.0e-9f)); }
inline double flushTiny (double v) noexcept { return std::abs (v) < 1.0e-20 ? 0.0 : v; }
inline float timeCoeff (float ms, double fs) noexcept
{
    return std::exp (-1.0f / (std::max (0.01f, ms) * 0.001f * (float) fs));
}

/** Linear ramp for click-free gain changes. */
class Smoothed
{
public:
    void reset (double fs, double ms) noexcept { len = std::max (1, (int) (fs * ms * 0.001)); left = 0; }
    void snap (float v) noexcept { cur = target = v; left = 0; }
    void set (float v) noexcept
    {
        if (v == target) return;
        target = v; left = len; step = (target - cur) / (float) len;
    }
    float next() noexcept
    {
        if (left > 0) { cur += step; if (--left == 0) cur = target; }
        return cur;
    }
    float value() const noexcept { return cur; }
private:
    float cur = 0, target = 0, step = 0;
    int len = 1, left = 0;
};

/** Fixed-capacity integer delay. Capacity is set once, outside the audio thread. */
class Delay
{
public:
    void prepare (int maxDelay) { buf.assign ((size_t) maxDelay + 1, 0.0f); pos = 0; d = 0; }
    void setDelay (int samples) noexcept { d = std::clamp (samples, 0, (int) buf.size() - 1); }
    void reset() noexcept { std::fill (buf.begin(), buf.end(), 0.0f); }
    float process (float x) noexcept
    {
        buf[(size_t) pos] = x;
        int r = pos - d; if (r < 0) r += (int) buf.size();
        const float y = buf[(size_t) r];
        if (++pos == (int) buf.size()) pos = 0;
        return y;
    }
private:
    std::vector<float> buf { 0.0f };
    int pos = 0, d = 0;
};
/** tanh by a rational approximation (error under 2.5%, exactly +-1 beyond |x| = 3): for soft limiting where the
    last digits do not matter and std::tanh costs more than the rest of the sample. */
inline float fastTanh (float x) noexcept
{
    if (x >= 3.0f) return 1.0f;
    if (x <= -3.0f) return -1.0f;
    const float x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}
} // namespace sidb
