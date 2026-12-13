#pragma once
#include "Fft.h"

namespace sidb
{
/** Zero-latency convolution: the first kPart samples run as a direct FIR, the rest as
    uniformly partitioned FFT convolution. Construct off the audio thread. */
class Convolver
{
public:
    static constexpr int kPart = 128;
    static constexpr int kFft = 2 * kPart;

    explicit Convolver (const std::vector<float>& ir) : fft (kFft)
    {
        head.fill (0);
        for (int i = 0; i < std::min ((int) ir.size(), kPart); ++i) head[(size_t) i] = ir[(size_t) i];
        const int tailLen = std::max (0, (int) ir.size() - kPart);
        parts = (tailLen + kPart - 1) / kPart;
        H.assign ((size_t) parts * kFft, {});
        X.assign ((size_t) parts * kFft, {});
        for (int p = 0; p < parts; ++p)
        {
            auto* h = H.data() + (size_t) p * kFft;
            for (int i = 0; i < kPart; ++i)
            {
                const int src = kPart + p * kPart + i;
                if (src < (int) ir.size()) h[i] = ir[(size_t) src];
            }
            fft.transform (h, false);
        }
        reset();
    }

    void reset() noexcept
    {
        hist.fill (0); inBuf.fill (0); prevIn.fill (0); tailOut.fill (0);
        std::fill (X.begin(), X.end(), std::complex<float> {});
        histPos = 0; fill = 0; xPos = 0;
    }

    float process (float x) noexcept
    {
        hist[(size_t) histPos] = x;
        hist[(size_t) histPos + kPart] = x;
        // newest sample at histPos, older samples follow
        // four independent sums so the compiler can vectorise the 128-tap direct part
        float s0 = 0, s1 = 0, s2 = 0, s3 = 0;
        const float* h = hist.data() + histPos;
        for (int i = 0; i < kPart; i += 4)
        {
            s0 += head[(size_t) i] * h[i];         s1 += head[(size_t) i + 1] * h[i + 1];
            s2 += head[(size_t) i + 2] * h[i + 2]; s3 += head[(size_t) i + 3] * h[i + 3];
        }
        float y = (s0 + s1) + (s2 + s3);
        histPos = histPos == 0 ? kPart - 1 : histPos - 1;

        y += tailOut[(size_t) fill];
        inBuf[(size_t) fill] = x;
        if (++fill == kPart) { fill = 0; computeTail(); }
        return y;
    }

private:
    void computeTail() noexcept
    {
        if (parts == 0) return;
        auto* x = X.data() + (size_t) xPos * kFft;
        for (int i = 0; i < kPart; ++i) { x[i] = prevIn[(size_t) i]; x[i + kPart] = inBuf[(size_t) i]; prevIn[(size_t) i] = inBuf[(size_t) i]; }
        fft.transform (x, false);
        acc.fill ({});
        for (int p = 0; p < parts; ++p)
        {
            int idx = xPos - p; if (idx < 0) idx += parts;
            const auto* xa = X.data() + (size_t) idx * kFft;
            const auto* hb = H.data() + (size_t) p * kFft;
            for (int k = 0; k <= kPart; ++k)          // real signals: use symmetry
            {
                const float ar = xa[k].real(), ai = xa[k].imag(), br = hb[k].real(), bi = hb[k].imag();
                acc[(size_t) k] += std::complex<float> (ar * br - ai * bi, ar * bi + ai * br);
            }
        }
        for (int k = 1; k < kPart; ++k) acc[(size_t) (kFft - k)] = std::conj (acc[(size_t) k]);
        fft.transform (acc.data(), true);
        for (int i = 0; i < kPart; ++i) tailOut[(size_t) i] = acc[(size_t) (i + kPart)].real();
        if (++xPos == parts) xPos = 0;
    }

    Fft fft;
    int parts = 0, histPos = 0, fill = 0, xPos = 0;
    std::array<float, kPart> head {}, inBuf {}, prevIn {}, tailOut {};
    std::array<float, 2 * kPart> hist {};
    std::array<std::complex<float>, kFft> acc {};
    std::vector<std::complex<float>> H, X;
};
} // namespace sidb
