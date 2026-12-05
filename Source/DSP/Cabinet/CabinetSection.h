#pragma once
#include "../Convolution/Convolver.h"
#include "ImpulseResponse.h"
#include <atomic>
#include <memory>

namespace sidb
{
struct CabSlotSettings
{
    int factoryIr = 0;
    float levelDb = 0;
    float micTone = 0.5f;      // 0 = off-axis / dark, 1 = on-axis / bright
    float micDistance = 0.2f;  // 0 = close (proximity boost), 1 = far
};

struct CabSettings
{
    bool on = true;
    std::array<CabSlotSettings, 2> slot { CabSlotSettings { 0 }, CabSlotSettings { 1 } };
    float blend = 0;           // 0 = A only, 1 = B only
    float lowCutHz = 30, highCutHz = 12000, outputDb = 0;
};

/** Two independent stereo convolution slots. New IRs are built off the audio thread and
    handed over with an atomic pointer; the audio thread crossfades and never frees memory. */
class CabinetSection
{
public:
    struct Kernel
    {
        Convolver l, r;
        Kernel (const std::vector<float>& a, const std::vector<float>& b) : l (a), r (b) {}
    };

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        fadeLen = (int) (0.02 * fs);
        for (auto& s : slot)
        {
            s.live.reset(); s.old.reset(); delete s.pending.exchange (nullptr); delete s.retired.exchange (nullptr);
            for (auto& f : s.mic) f.reset();
            for (auto& f : s.prox) f.reset();
            s.fade = 0;
        }
        for (auto& f : lowCut) f.reset();
        for (auto& f : highCut) f.reset();
        blend.reset (fs, 20); levelA.reset (fs, 20); levelB.reset (fs, 20); wet.reset (fs, 20);
    }

    ~CabinetSection()
    {
        for (auto& s : slot) { delete s.pending.exchange (nullptr); delete s.retired.exchange (nullptr); }
    }

    /** Message / loader thread. The IR must already be at the processing sample rate. */
    void load (int slotIndex, const ImpulseResponse& ir)
    {
        auto k = std::make_unique<Kernel> (ir.left, ir.right.empty() ? ir.left : ir.right);
        collectGarbage();
        delete slot[(size_t) slotIndex].pending.exchange (k.release());
    }

    /** Message thread: frees kernels the audio thread has finished with. */
    void collectGarbage()
    {
        for (auto& s : slot) delete s.retired.exchange (nullptr);
    }

    void set (const CabSettings& n) noexcept
    {
        st = n;
        for (int i = 0; i < 2; ++i)
        {
            const auto& c = st.slot[(size_t) i];
            for (auto& f : slot[(size_t) i].mic)  f.set (FilterType::HighShelf, 2500.0, 0.6, (c.micTone - 0.5) * 12.0, fs);
            for (auto& f : slot[(size_t) i].prox) f.set (FilterType::LowShelf, 160.0, 0.7, (0.2 - c.micDistance) * 7.5, fs);
        }
        for (auto& f : lowCut)  f.set (FilterType::HighPass, st.lowCutHz, 0.707, 0, fs);
        for (auto& f : highCut) f.set (FilterType::LowPass, st.highCutHz, 0.707, 0, fs);
        blend.set (st.blend);
        levelA.set (dbToGain (st.slot[0].levelDb));
        levelB.set (dbToGain (st.slot[1].levelDb));
        wet.set (st.on ? 1.0f : 0.0f);
    }

    void process (float* const* ch, int numCh, int n) noexcept
    {
        for (auto& s : slot)
        {
            // Only swap once the previous kernel has been collected.
            if (s.fade == 0 && s.retired.load() == nullptr)
            {
                if (s.old != nullptr) s.retired.store (s.old.release());
                else if (auto* k = s.pending.exchange (nullptr))
                {
                    s.old = std::move (s.live);
                    s.live.reset (k);
                    s.fade = s.old != nullptr ? fadeLen : 0;
                }
            }
        }
        for (int i = 0; i < n; ++i)
        {
            const float b = blend.next(), ga = levelA.next(), gb = levelB.next(), w = wet.next();
            const float out = dbToGain (st.outputDb);
            for (int c = 0; c < numCh; ++c)
            {
                const float x = ch[c][i];
                float y = (1.0f - b) * ga * run (slot[0], c, x) + b * gb * run (slot[1], c, x);
                y = highCut[(size_t) c].process (lowCut[(size_t) c].process (y)) * out;
                ch[c][i] = x + w * (y - x);
            }
            for (auto& s : slot) if (s.fade > 0) --s.fade;
        }
    }

private:
    struct Slot
    {
        std::unique_ptr<Kernel> live, old;
        std::atomic<Kernel*> pending { nullptr }, retired { nullptr };
        std::array<Biquad, kMaxChannels> mic, prox;
        int fade = 0;
    };

    float run (Slot& s, int c, float x) noexcept
    {
        if (s.live == nullptr) return x;
        float y = (c == 0 ? s.live->l : s.live->r).process (x);
        if (s.fade > 0 && s.old != nullptr)
        {
            const float prev = (c == 0 ? s.old->l : s.old->r).process (x);
            y += ((float) s.fade / (float) fadeLen) * (prev - y);
        }
        return s.prox[(size_t) c].process (s.mic[(size_t) c].process (y));
    }

    CabSettings st;
    double fs = 48000;
    int fadeLen = 960;
    std::array<Slot, 2> slot;
    std::array<Biquad, kMaxChannels> lowCut, highCut;
    Smoothed blend, levelA, levelB, wet;
};
} // namespace sidb
