#pragma once
#include "../Common/Math.h"

namespace sidb
{
/** Memoryless curves with their antiderivatives, for first-order antiderivative antialiasing. */
struct TanhShape
{
    static double f (double x) noexcept { return std::tanh (x); }
    static double F (double x) noexcept
    {
        const double a = std::abs (x);
        return a + std::log1p (std::exp (-2.0 * a)) - 0.69314718055994531;
    }
};
struct HardShape
{
    static double f (double x) noexcept { return std::clamp (x, -1.0, 1.0); }
    static double F (double x) noexcept { const double a = std::abs (x); return a <= 1.0 ? 0.5 * x * x : a - 0.5; }
};
struct CubicShape            // soft clip: 1.5x - 0.5x^3, flat above |x| = 1
{
    static double f (double x) noexcept { return std::abs (x) >= 1.0 ? std::copysign (1.0, x) : 1.5 * x - 0.5 * x * x * x; }
    static double F (double x) noexcept
    {
        const double a = std::abs (x);
        return a <= 1.0 ? 0.75 * x * x - 0.125 * x * x * x * x : a - 0.375;
    }
};
struct RectShape
{
    static double f (double x) noexcept { return std::abs (x); }
    static double F (double x) noexcept { return 0.5 * x * std::abs (x); }
};

template <typename Shape>
class Adaa
{
public:
    float process (double x) noexcept
    {
        const double F = Shape::F (x), d = x - x1;
        const double y = std::abs (d) > 1.0e-4 ? (F - F1) / d : Shape::f (0.5 * (x + x1));
        x1 = x; F1 = F;
        return (float) y;
    }
    void reset() noexcept { x1 = 0; F1 = Shape::F (0.0); }
private:
    double x1 = 0, F1 = Shape::F (0.0);
};
} // namespace sidb
