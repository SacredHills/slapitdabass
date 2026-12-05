#pragma once
#include "../Common/Math.h"
#include <atomic>

namespace sidb
{
/** Lock-free single-writer history buffer for the analyser and tuner. The reader may see a
    few samples being overwritten, which is harmless for display purposes. */
class SampleFifo
{
public:
    static constexpr int kSize = 1 << 15;
    void push (const float* x, int n) noexcept
    {
        int w = pos.load (std::memory_order_relaxed);
        for (int i = 0; i < n; ++i) { data[(size_t) w].store (x[i], std::memory_order_relaxed); w = (w + 1) & (kSize - 1); }
        pos.store (w, std::memory_order_release);
    }
    void latest (std::vector<float>& out) const
    {
        const int n = std::min ((int) out.size(), kSize);
        int r = (pos.load (std::memory_order_acquire) - n) & (kSize - 1);
        for (int i = 0; i < n; ++i) { out[(size_t) i] = data[(size_t) r].load (std::memory_order_relaxed); r = (r + 1) & (kSize - 1); }
    }
private:
    std::array<std::atomic<float>, kSize> data {};
    std::atomic<int> pos { 0 };
};
} // namespace sidb
