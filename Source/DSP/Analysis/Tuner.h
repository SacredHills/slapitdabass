#pragma once
#include "../Common/Math.h"

namespace sidb
{
struct TunerResult
{
    bool valid = false;
    double frequency = 0, cents = 0;
    int note = 0, octave = 0;     // note: 0 = C
};

inline const char* noteName (int n)
{
    static const char* names[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    return names[((n % 12) + 12) % 12];
}

/** YIN pitch detector for 20..500 Hz. Runs on the UI thread, never in the audio callback. */
inline TunerResult detectPitch (const std::vector<float>& input, double fs)
{
    TunerResult r;
    const int dec = std::max (1, (int) (fs / 11000.0));
    const double rate = fs / dec;
    std::vector<double> x;
    x.reserve (input.size() / (size_t) dec);
    for (size_t i = 0; i + (size_t) dec <= input.size(); i += (size_t) dec)
    {
        double s = 0; for (int k = 0; k < dec; ++k) s += input[i + (size_t) k];
        x.push_back (s / dec);
    }
    const int maxLag = (int) (rate / 20.0), minLag = (int) (rate / 500.0);
    const int window = (int) x.size() - maxLag;
    if (window < maxLag) return r;
    double energy = 0; for (double v : x) energy += v * v;
    if (energy / (double) x.size() < 1.0e-6) return r;

    std::vector<double> d ((size_t) maxLag + 1, 0.0), cmnd ((size_t) maxLag + 1, 1.0);
    double running = 0;
    for (int lag = 1; lag <= maxLag; ++lag)
    {
        double s = 0;
        for (int i = 0; i < window; ++i) { const double e = x[(size_t) i] - x[(size_t) (i + lag)]; s += e * e; }
        d[(size_t) lag] = s; running += s;
        cmnd[(size_t) lag] = running > 0 ? s * lag / running : 1.0;
    }
    int best = -1;
    for (int lag = std::max (2, minLag); lag < maxLag; ++lag)
        if (cmnd[(size_t) lag] < 0.15)
        {
            while (lag + 1 < maxLag && cmnd[(size_t) lag + 1] < cmnd[(size_t) lag]) ++lag;
            best = lag; break;
        }
    if (best < 0) return r;
    const double a = d[(size_t) best - 1], b = d[(size_t) best], c = d[(size_t) best + 1], den = a - 2 * b + c;
    const double lag = best + (std::abs (den) > 1.0e-12 ? 0.5 * (a - c) / den : 0.0);
    r.frequency = rate / lag;
    const double midi = 69.0 + 12.0 * std::log2 (r.frequency / 440.0);
    const int nearest = (int) std::lround (midi);
    r.cents = (midi - nearest) * 100.0;
    r.note = nearest % 12;
    r.octave = nearest / 12 - 1;
    r.valid = true;
    return r;
}
} // namespace sidb
