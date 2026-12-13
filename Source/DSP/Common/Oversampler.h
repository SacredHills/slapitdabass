#pragma once
#include "Math.h"

namespace sidb
{
/** Cascaded linear-phase half-band polyphase oversampler (1x/2x/4x/8x/16x), one channel.
    Latency is padded at the top rate so that it is an exact integer at the base rate. */
class Oversampler
{
public:
    static constexpr int kMaxStages = 4;
    static constexpr int kMaxBlock = kChunk;

    void prepare()
    {
        static constexpr int taps[kMaxStages] = { 95, 31, 23, 19 };
        static constexpr double beta[kMaxStages] = { 9.0, 8.0, 8.0, 8.0 };
        for (int s = 0; s < kMaxStages; ++s) stage[(size_t) s].design (taps[s], beta[s]);
        for (auto& b : up)   b.assign ((size_t) kMaxBlock << kMaxStages, 0.0f);
        pad.prepare (1 << kMaxStages);
        setStages (0);
    }

    /** numStages: 0 = off, 1 = 2x ... 4 = 16x. */
    void setStages (int numStages) noexcept
    {
        n = std::clamp (numStages, 0, kMaxStages);
        pad.setDelay (padSamples (n));
        reset();
    }

    void reset() noexcept
    {
        for (auto& s : stage) s.reset();
        pad.reset();
    }

    int factor() const noexcept  { return 1 << n; }
    int latency() const noexcept { return latencyFor (n); }

    static int latencyFor (int stages) noexcept { return (topDelay (stages) + padSamples (stages)) >> stages; }

    /** Upsamples numSamples (<= kMaxBlock) and returns the buffer of numSamples * factor(). */
    float* upsample (const float* in, int numSamples) noexcept
    {
        std::copy (in, in + numSamples, up[0].begin());
        int len = numSamples, cur = 0;
        for (int s = 0; s < n; ++s)
        {
            stage[(size_t) s].up (up[(size_t) cur].data(), up[(size_t) (1 - cur)].data(), len);
            len *= 2; cur = 1 - cur;
        }
        active = cur;
        return up[(size_t) cur].data();
    }

    void downsample (float* out, int numSamples) noexcept
    {
        int len = numSamples << n, cur = active;
        if (n > 0)
        {
            float* b = up[(size_t) cur].data();
            for (int i = 0; i < len; ++i) b[i] = pad.process (b[i]);
        }
        for (int s = n - 1; s >= 0; --s)
        {
            len /= 2;
            stage[(size_t) s].down (up[(size_t) cur].data(), up[(size_t) (1 - cur)].data(), len);
            cur = 1 - cur;
        }
        std::copy (up[(size_t) cur].begin(), up[(size_t) cur].begin() + numSamples, out);
    }

private:
    static int tapCount (int s) noexcept { static constexpr int t[kMaxStages] = { 95, 31, 23, 19 }; return t[s]; }
    static int topDelay (int stages) noexcept
    {
        int total = 0;
        for (int s = 0; s < stages; ++s) total += (tapCount (s) - 1) << (stages - 1 - s);
        return total;
    }
    static int padSamples (int stages) noexcept
    {
        const int f = 1 << stages;
        return (f - topDelay (stages) % f) % f;
    }

    struct HalfBand
    {
        static constexpr int kRing = 64;               // power of two, > (95 + 1) / 2
        std::array<float, 48> h {};                    // even-indexed taps
        int numH = 0, k = 0;
        std::array<float, 2 * kRing> uh {}, de {};     // written twice (at i and i + kRing) so a window is always contiguous
        std::array<float, kRing> dd {};
        std::array<float, 48> hr {};                   // taps in time order (oldest sample first) for the dot product
        int upPos = 0, dnPos = 0;

        static double bessel0 (double x) noexcept
        {
            double sum = 1, term = 1;
            for (int i = 1; i < 32; ++i) { term *= (x / (2.0 * i)) * (x / (2.0 * i)); sum += term; }
            return sum;
        }
        void design (int taps, double beta)
        {
            const int c = (taps - 1) / 2;
            k = (c - 1) / 2;
            numH = c + 1;
            double sum = 0;
            for (int j = 0; j < numH; ++j)
            {
                const int m = 2 * j - c;
                const double x = kPi * m * 0.5, r = (double) m / (c + 1);
                const double w = bessel0 (beta * std::sqrt (std::max (0.0, 1.0 - r * r))) / bessel0 (beta);
                h[(size_t) j] = (float) (0.5 * std::sin (x) / x * w);
                sum += h[(size_t) j];
            }
            for (int j = 0; j < numH; ++j) h[(size_t) j] = (float) (h[(size_t) j] * 0.5 / sum);
            for (int j = 0; j < numH; ++j) hr[(size_t) j] = h[(size_t) (numH - 1 - j)];
        }
        /** Dot product of the taps with the numH samples ending at position pos; contiguous so it can use SIMD. */
        float dot (const std::array<float, 2 * kRing>& buf, int pos) const noexcept
        {
            const float* w = buf.data() + pos + kRing - (numH - 1);
            float s0 = 0, s1 = 0, s2 = 0, s3 = 0;
            int j = 0;
            for (; j + 3 < numH; j += 4)
            {
                s0 += hr[(size_t) j] * w[j];         s1 += hr[(size_t) j + 1] * w[j + 1];
                s2 += hr[(size_t) j + 2] * w[j + 2]; s3 += hr[(size_t) j + 3] * w[j + 3];
            }
            for (; j < numH; ++j) s0 += hr[(size_t) j] * w[j];
            return (s0 + s1) + (s2 + s3);
        }
        void reset() noexcept { uh.fill (0); de.fill (0); dd.fill (0); upPos = dnPos = 0; }

        void up (const float* in, float* out, int len) noexcept
        {
            for (int m = 0; m < len; ++m)
            {
                uh[(size_t) upPos] = uh[(size_t) upPos + kRing] = in[m];
                const float acc = dot (uh, upPos);
                out[2 * m] = 2.0f * acc;
                out[2 * m + 1] = uh[(size_t) ((upPos - k) & (kRing - 1))];
                upPos = (upPos + 1) & (kRing - 1);
            }
        }
        void down (const float* in, float* out, int len) noexcept
        {
            for (int m = 0; m < len; ++m)
            {
                de[(size_t) dnPos] = de[(size_t) dnPos + kRing] = in[2 * m];
                float acc = dot (de, dnPos);
                acc += 0.5f * dd[(size_t) ((dnPos - k - 1) & (kRing - 1))];
                dd[(size_t) dnPos] = in[2 * m + 1];
                out[m] = acc;
                dnPos = (dnPos + 1) & (kRing - 1);
            }
        }
    };

    std::array<HalfBand, kMaxStages> stage;
    std::array<std::vector<float>, 2> up;
    Delay pad;
    int n = 0, active = 0;
};
} // namespace sidb
