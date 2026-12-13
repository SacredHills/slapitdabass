#pragma once
#include "../Convolution/Convolver.h"
#include "ImpulseResponse.h"
#include "Microphone.h"
#include <atomic>
#include <memory>

namespace sidb
{
struct CabSlotSettings
{
    int factoryIr = 0;
    float levelDb = 0;
    int mic = 0;
    float position = 0.3f;     // 0 = centre of the cone, 1 = edge
    float distance = 0.2f;     // 0 = close, 1 = far
    float pan = 0;             // -1..1, stereo only
    bool invert = false;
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
        bool user;
        Kernel (const std::vector<float>& a, const std::vector<float>& b, bool isUser) : l (a), r (b), user (isUser) {}
    };

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        fadeLen = (int) (0.02 * fs);
        for (auto& s : slot)
        {
            s.live.reset(); s.old.reset(); delete s.pending.exchange (nullptr); delete s.retired.exchange (nullptr);
            for (auto& m : s.mics) m.prepare (fs);
            for (auto* g : { &s.gainL, &s.gainR }) { g->reset (fs, 20); g->snap (1.0f); }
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
        auto k = std::make_unique<Kernel> (ir.left, ir.right.empty() ? ir.left : ir.right, ir.userSupplied);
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
            auto& s = slot[(size_t) i];
            for (auto& m : s.mics) m.set (c.mic, c.position, c.distance);
            const float sign = c.invert ? -1.0f : 1.0f;
            s.gainL.set (sign * std::min (1.0f, 1.0f - c.pan));
            s.gainR.set (sign * std::min (1.0f, 1.0f + c.pan));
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
            std::array<std::array<float, kMaxChannels>, 2> side;
            for (int k = 0; k < 2; ++k)
            {
                auto& s = slot[(size_t) k];
                const float gl = s.gainL.next(), gr = s.gainR.next();
                // pan only means something in stereo; polarity always applies
                side[(size_t) k] = { numCh == 2 ? gl : (gl < 0 || gr < 0 ? -1.0f : 1.0f), gr };
            }
            for (int c = 0; c < numCh; ++c)
            {
                const float x = ch[c][i];
                // a slot with zero weight is silent: skip its convolution (its state is cleared so it starts clean)
                float y = 0;
                if (b < 1.0f) y += (1.0f - b) * ga * side[0][(size_t) c] * run (slot[0], c, x); else idle (slot[0], c);
                if (b > 0.0f) y += b * gb * side[1][(size_t) c] * run (slot[1], c, x); else idle (slot[1], c);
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
        std::array<VirtualMic, kMaxChannels> mics;
        Smoothed gainL, gainR;
        int fade = 0;
        std::array<bool, kMaxChannels> idleFlag {};
    };

    /** Called for a slot that contributes nothing this sample; clears its history once, then costs nothing. */
    void idle (Slot& s, int c) noexcept
    {
        if (s.live == nullptr || s.idleFlag[(size_t) c]) return;
        (c == 0 ? s.live->l : s.live->r).reset();
        if (s.old != nullptr) (c == 0 ? s.old->l : s.old->r).reset();
        s.mics[(size_t) c].reset();
        s.idleFlag[(size_t) c] = true;
    }

    float run (Slot& s, int c, float x) noexcept
    {
        if (s.live == nullptr) return x;
        s.idleFlag[(size_t) c] = false;
        float y = (c == 0 ? s.live->l : s.live->r).process (x);
        if (s.fade > 0 && s.old != nullptr)
        {
            const float prev = (c == 0 ? s.old->l : s.old->r).process (x);
            y += ((float) s.fade / (float) fadeLen) * (prev - y);
        }
        return s.live->user ? y : s.mics[(size_t) c].process (y);
    }

    CabSettings st;
    double fs = 48000;
    int fadeLen = 960;
    std::array<Slot, 2> slot;
    std::array<Biquad, kMaxChannels> lowCut, highCut;
    Smoothed blend, levelA, levelB, wet;
};
} // namespace sidb
