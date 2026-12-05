#pragma once
#include "../Common/Math.h"
#include <complex>

namespace sidb
{
/** Small radix-2 complex FFT with precomputed twiddles. */
class Fft
{
public:
    explicit Fft (int size) : n (size)
    {
        tw.resize ((size_t) n / 2);
        for (int i = 0; i < n / 2; ++i) tw[(size_t) i] = std::polar (1.0f, (float) (-2.0 * kPi * i / n));
        rev.resize ((size_t) n);
        int bits = 0; while ((1 << bits) < n) ++bits;
        for (int i = 0; i < n; ++i)
        {
            int r = 0;
            for (int b = 0; b < bits; ++b) r |= ((i >> b) & 1) << (bits - 1 - b);
            rev[(size_t) i] = r;
        }
    }
    int size() const noexcept { return n; }
    void transform (std::complex<float>* x, bool inverse) const noexcept
    {
        for (int i = 0; i < n; ++i) if (rev[(size_t) i] > i) std::swap (x[i], x[rev[(size_t) i]]);
        for (int len = 2; len <= n; len <<= 1)
        {
            const int half = len / 2, stride = n / len;
            for (int s = 0; s < n; s += len)
                for (int k = 0; k < half; ++k)
                {
                    auto w = tw[(size_t) (k * stride)];
                    if (inverse) w = std::conj (w);
                    const auto u = x[s + k], v = x[s + k + half];
                    const std::complex<float> t (v.real() * w.real() - v.imag() * w.imag(),
                                                 v.real() * w.imag() + v.imag() * w.real());
                    x[s + k] = u + t;
                    x[s + k + half] = u - t;
                }
        }
        if (inverse) { const float g = 1.0f / (float) n; for (int i = 0; i < n; ++i) x[i] *= g; }
    }
private:
    int n;
    std::vector<std::complex<float>> tw;
    std::vector<int> rev;
};
} // namespace sidb
