#pragma once
#include "../Common/Filters.h"

namespace sidb
{
inline constexpr int kNumMics = 7;     // 0 = Original: adds nothing at the default position and distance

inline const char* micName (int i)
{
    static const char* names[kNumMics] = { "Original", "Dynamic Punch", "Dynamic Warm", "Dynamic Tight", "Condenser", "Ribbon Smooth", "Ribbon Dark" };
    return names[std::clamp (i, 0, kNumMics - 1)];
}

/** Filter-based virtual microphone: a voicing per mic, plus position (cone centre = bright,
    edge = darker), distance (proximity bass boost, a floor reflection) and level.
    These are designed responses, not measurements of any real microphone. One channel. */
class VirtualMic
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        for (size_t i = 0; i < reflection.size(); ++i)
        {
            reflection[i].prepare ((int) (0.008 * fs) + 1);
            reflection[i].setDelay ((int) (kTapSeconds[i] * fs));
        }
        reset();
    }
    void reset() noexcept
    {
        for (auto& f : filt) f.reset();
        for (auto& r : reflection) r.reset();
    }
    void set (int mic, float position, float distance) noexcept
    {
        struct Voice { double hp, bodyHz, bodyDb, midHz, midQ, midDb, presHz, presQ, presDb, lp; };
        static constexpr Voice voices[kNumMics - 1] = {
            { 55, 120,  2.0,  500, 1.0, -3.0, 3500, 1.1,  7.0, 12000 },   // dynamic punch
            { 40, 220,  5.0,  700, 0.9,  2.0, 2000, 0.8, -1.0,  6500 },   // dynamic warm
            {130, 200, -3.0,  900, 1.0, -4.0, 5000, 1.2,  8.0, 12500 },   // dynamic tight
            { 25,  80,  1.0,  600, 0.7,  0.0, 7500, 0.6,  7.0, 19000 },   // condenser
            { 35, 300,  3.0, 1200, 0.7,  4.0, 3500, 0.8, -3.0,  6000 },   // ribbon smooth
            { 30, 200,  5.0,  500, 0.9,  3.0, 2800, 0.7, -8.0,  3500 } }; // ribbon dark
        const int index = std::clamp (mic, 0, kNumMics - 1);
        const bool original = index == 0;
        const double p = std::clamp (position, 0.0f, 1.0f), d = std::clamp (distance, 0.0f, 1.0f);
        auto proximity = [] (double x) { return 5.0 * (1.0 - x) * (1.0 - x) - 5.0 * x; };
        // Original only reacts to movement away from the default spot (0.3, 0.2); the others have a fixed voice
        const double p0 = original ? 0.3 : 0.0, d0 = original ? 0.2 : 0.0;
        if (original)
        {
            for (int i = 0; i < 4; ++i) filt[(size_t) i].set (FilterType::Bell, 1000.0, 0.7, 0.0, fs);
            filt[4].set (FilterType::HighShelf, 2200.0, 0.6, -12.0 * (p - p0), fs);
            filt[5].set (FilterType::Bell, 1000.0, 0.7, 0.0, fs);
        }
        else
        {
            const auto& v = voices[index - 1];
            filt[0].set (FilterType::HighPass, v.hp, 0.707, 0, fs);
            filt[1].set (FilterType::Bell, v.bodyHz, 0.9, v.bodyDb, fs);
            filt[2].set (FilterType::Bell, v.midHz, v.midQ, v.midDb, fs);
            filt[3].set (FilterType::Bell, v.presHz, v.presQ, v.presDb - 3.0 * p, fs);
            filt[4].set (FilterType::HighShelf, 2200.0, 0.6, 4.0 - 12.0 * p, fs);
            filt[5].set (FilterType::LowPass, v.lp * (1.0 - 0.5 * p) * (1.0 - 0.3 * d), 0.707, 0, fs);
        }
        // distance: proximity bass fades (high enough to act above the crossover), air loss, room, level
        filt[6].set (FilterType::LowShelf, 450.0, 0.7, proximity (d) - (original ? proximity (d0) : 0.0), fs);
        filt[7].set (FilterType::HighShelf, 3000.0, 0.6, -9.0 * (d - d0), fs);
        room = (float) std::max (0.0, d - d0);
        level = (float) std::pow (10.0, -4.0 * (d - d0) / 20.0);
    }
    float process (float x) noexcept
    {
        for (auto& f : filt) x = f.process (x);
        static constexpr float tapGain[3] = { 0.45f, -0.35f, 0.25f };
        float y = x;
        for (size_t i = 0; i < reflection.size(); ++i) y += room * tapGain[i] * reflection[i].process (x);
        return level * y;
    }
private:
    static constexpr double kTapSeconds[3] = { 0.0017, 0.0039, 0.0073 };
    double fs = 48000;
    std::array<Biquad, 8> filt;
    std::array<Delay, 3> reflection;
    float room = 0, level = 1;
};
} // namespace sidb
