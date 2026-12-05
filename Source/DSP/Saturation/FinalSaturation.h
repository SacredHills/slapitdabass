#pragma once
#include "../Distortion/Waveshapers.h"
#include "../Common/Filters.h"

namespace sidb
{
/** Gentle output-stage saturation with a little even-harmonic content. Oversampled rate. */
class FinalSaturation
{
public:
    void prepare (double fs) noexcept { dc.set (6.0, fs); reset(); }
    void reset() noexcept { dc.reset(); a.reset(); }
    void set (float amount) noexcept
    {
        drive = dbToGain (amount * 18.0f);
        mix = std::min (1.0f, amount * 3.0f);
        makeup = 1.0f / std::pow (drive, 0.7f);
    }
    float process (float x) noexcept
    {
        const float y = dc.hp ((a.process (x * drive + 0.12) - 0.1194f) * makeup);
        return x + mix * (y - x);
    }
private:
    Adaa<TanhShape> a;
    OnePole dc;
    float drive = 1, mix = 0, makeup = 1;
};
} // namespace sidb
