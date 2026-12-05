#pragma once
#include "../Common/Filters.h"

namespace sidb
{
inline constexpr int kNumMics = 6;

inline const char* micName (int i)
{
    static const char* names[kNumMics] = { "Dynamic Punch", "Dynamic Warm", "Dynamic Tight", "Condenser", "Ribbon Smooth", "Ribbon Dark" };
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
        reflection.prepare ((int) (0.004 * fs) + 1);
        reflection.setDelay ((int) (0.0017 * fs));
        reset();
    }
    void reset() noexcept
    {
        for (auto& f : filt) f.reset();
        reflection.reset();
    }
    void set (int mic, float position, float distance) noexcept
    {
        struct Voice { double hp, bumpHz, bumpDb, presHz, presQ, presDb, lp; };
        static constexpr Voice voices[kNumMics] = {
            { 55, 110,  1.0, 3800, 1.1,  4.5, 14000 },   // dynamic punch
            { 40,  90,  2.5, 2200, 0.8,  2.0, 10000 },   // dynamic warm
            { 75, 140,  0.0, 4800, 1.3,  5.0, 12500 },   // dynamic tight
            { 25,  70,  0.5, 8000, 0.7,  2.5, 19000 },   // condenser
            { 35, 120,  2.0, 1500, 0.7,  0.5,  8000 },   // ribbon smooth
            { 30, 100,  3.0, 2800, 0.8, -3.0,  5500 } }; // ribbon dark
        const auto& v = voices[std::clamp (mic, 0, kNumMics - 1)];
        const double p = std::clamp (position, 0.0f, 1.0f), d = std::clamp (distance, 0.0f, 1.0f);
        filt[0].set (FilterType::HighPass, v.hp, 0.707, 0, fs);
        filt[1].set (FilterType::Bell, v.bumpHz, 0.9, v.bumpDb, fs);
        filt[2].set (FilterType::Bell, v.presHz, v.presQ, v.presDb - 3.0 * p, fs);
        filt[3].set (FilterType::HighShelf, 2200.0, 0.6, 4.0 - 12.0 * p, fs);
        filt[4].set (FilterType::LowShelf, 170.0, 0.7, 6.0 * (1.0 - d) * (1.0 - d) - 2.0 * d, fs);
        filt[5].set (FilterType::LowPass, v.lp * (1.0 - 0.5 * p) * (1.0 - 0.25 * d), 0.707, 0, fs);
        reflectGain = (float) (0.22 * d);
    }
    float process (float x) noexcept
    {
        for (auto& f : filt) x = f.process (x);
        return x + reflectGain * reflection.process (x);
    }
private:
    double fs = 48000;
    std::array<Biquad, 6> filt;
    Delay reflection;
    float reflectGain = 0;
};
} // namespace sidb
