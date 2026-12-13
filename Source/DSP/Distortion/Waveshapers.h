#pragma once
#include "../Common/Math.h"

namespace sidb
{
/** Memoryless curves with their antiderivatives, for first-order antiderivative antialiasing. */
struct TanhShape
{
    static double f (double x) noexcept { return std::tanh (x); }
    /** ln(cosh x), the antiderivative of tanh. The exact form needs exp and log1p on every sample, which dominated
        the CPU cost, so below |x| = 10 it is read from a table with cubic Hermite interpolation (exact node values
        and slopes, error about 1e-12; ADAA divides differences of these, so the accuracy matters). */
    static double F (double x) noexcept
    {
        const double a = std::abs (x);
        if (a >= kTableMax) return a - 0.69314718055994531;      // exp (-2a) < 1e-8 here, and the exact value is a - ln 2 + that
        const auto& t = table();
        const double s = a * kInvStep;
        const int i = (int) s;
        const double u = s - i, u2 = u * u, u3 = u2 * u;
        const double f0 = t[(size_t) i].f, f1 = t[(size_t) i + 1].f, d0 = t[(size_t) i].d * kStep, d1 = t[(size_t) i + 1].d * kStep;
        return (2 * u3 - 3 * u2 + 1) * f0 + (u3 - 2 * u2 + u) * d0 + (-2 * u3 + 3 * u2) * f1 + (u3 - u2) * d1;
    }

private:
    static constexpr double kTableMax = 10.0, kStep = 1.0 / 256.0, kInvStep = 256.0;
    struct Node { double f, d; };
    static const std::array<Node, 2562>& table()
    {
        static const std::array<Node, 2562> t = []
        {
            std::array<Node, 2562> n {};
            for (size_t i = 0; i < n.size(); ++i)
            {
                const double a = (double) i * kStep;
                n[i] = { a + std::log1p (std::exp (-2.0 * a)) - 0.69314718055994531, std::tanh (a) };
            }
            return n;
        }();
        return t;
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
