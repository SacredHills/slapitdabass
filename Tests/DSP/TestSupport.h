#pragma once
#include "DSP/Analysis/Tuner.h"
#include "DSP/Convolution/Fft.h"
#include "Parameters/ParameterSpec.h"
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <functional>
#include <random>

namespace test
{
using namespace sidb;

struct Case { const char* name; std::function<void()> fn; };
inline std::vector<Case>& cases() { static std::vector<Case> c; return c; }
inline int failures = 0;
struct Register { Register (const char* n, std::function<void()> f) { cases().push_back ({ n, std::move (f) }); } };

#define TEST_CASE(id) static void id(); static test::Register reg_##id (#id, id); static void id()
#define CHECK(cond, ...) do { if (! (cond)) { ++test::failures; std::printf ("  FAIL %s:%d  %s  ", __FILE__, __LINE__, #cond); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)

using Stereo = std::array<std::vector<float>, 2>;

inline std::vector<float> sine (double f, double fs, int n, double amp = 0.25)
{
    std::vector<float> v ((size_t) n);
    for (int i = 0; i < n; ++i) v[(size_t) i] = (float) (amp * std::sin (2 * kPi * f * i / fs));
    return v;
}
inline std::vector<float> whiteNoise (int n, double amp = 0.2, unsigned seed = 1)
{
    std::mt19937 rng (seed);
    std::uniform_real_distribution<float> d (-(float) amp, (float) amp);
    std::vector<float> v ((size_t) n);
    for (auto& x : v) x = d (rng);
    return v;
}
inline std::vector<float> pinkNoise (int n, double amp = 0.2)
{
    auto w = whiteNoise (n, 1.0, 7);
    double b0 = 0, b1 = 0, b2 = 0;
    for (auto& x : w)
    {
        b0 = 0.99765 * b0 + x * 0.0990460; b1 = 0.96300 * b1 + x * 0.2965164; b2 = 0.57000 * b2 + x * 1.0526913;
        x = (float) ((b0 + b1 + b2 + x * 0.1848) * amp * 0.2);
    }
    return w;
}
/** Synthesised DI bass (Karplus-Strong), used as a repeatable stand-in for recordings. */
inline std::vector<float> synthBass (double fs, double seconds, double freq, double noteLen, bool palmMute, double brightness = 0.5)
{
    std::vector<float> out ((size_t) (fs * seconds), 0.0f);
    std::mt19937 rng (3);
    std::uniform_real_distribution<float> d (-1.0f, 1.0f);
    const int period = (int) std::lround (fs / freq), step = (int) (noteLen * fs);
    std::vector<float> line ((size_t) period);
    for (int start = 0; start < (int) out.size(); start += step)
    {
        float prev = 0;
        for (auto& x : line) { const float r = d (rng); prev += (float) brightness * (r - prev); x = prev; }
        const float decay = palmMute ? 0.965f : 0.997f;
        int idx = 0;
        for (int i = start; i < std::min (start + step, (int) out.size()); ++i)
        {
            const int nx = (idx + 1) % period;
            const float y = line[(size_t) idx];
            line[(size_t) idx] = decay * 0.5f * (y + line[(size_t) nx]);
            idx = nx;
            out[(size_t) i] = y;
        }
    }
    float peak = 0; for (float x : out) peak = std::max (peak, std::abs (x));
    for (auto& x : out) x *= 0.35f / peak;
    return out;
}
/** A DI bass with the spectral balance of a real recording: most energy in the low band, little above
    1 kHz (measured on a recorded DI; the plain synthBass has far too much treble for tuning drives). */
inline std::vector<float> realisticBass (double fs, double seconds, double freq, double noteLen, bool palmMute, double cutoffHz = 330.0)
{
    auto v = synthBass (fs, seconds, freq, noteLen, palmMute, 0.04);
    const double a = std::exp (-2.0 * 3.14159265358979 * cutoffHz / fs);
    double s1 = 0, s2 = 0, s3 = 0;
    float peak = 0;
    for (auto& x : v) { s1 = x + a * (s1 - x); s2 = s1 + a * (s2 - s1); s3 = s2 + a * (s3 - s2); x = (float) s3; peak = std::max (peak, std::abs (x)); }
    for (auto& x : v) x *= 0.42f / peak;     // peaks near -7.5 dBFS, like the recording
    return v;
}
inline double rms (const std::vector<float>& v, size_t from = 0)
{
    double s = 0; for (size_t i = from; i < v.size(); ++i) s += (double) v[i] * v[i];
    return std::sqrt (s / (double) std::max<size_t> (1, v.size() - from));
}
inline double peakOf (const std::vector<float>& v) { double p = 0; for (float x : v) p = std::max (p, (double) std::abs (x)); return p; }
inline double db (double g) { return 20.0 * std::log10 (std::max (g, 1.0e-12)); }

/** Amplitude of one frequency (Goertzel-style correlation with a Hann window). */
inline double toneAmplitude (const std::vector<float>& v, double f, double fs, size_t from)
{
    double re = 0, im = 0, ws = 0;
    const size_t n = v.size() - from;
    for (size_t i = 0; i < n; ++i)
    {
        const double w = 0.5 - 0.5 * std::cos (2 * kPi * i / (double) n), a = 2 * kPi * f * i / fs;
        re += w * v[from + i] * std::cos (a); im += w * v[from + i] * std::sin (a); ws += w;
    }
    return 2.0 * std::sqrt (re * re + im * im) / ws;
}

/** An engine with the factory cabinets loaded. */
struct Rig
{
    std::unique_ptr<Engine> engine = std::make_unique<Engine>();
    double fs;
    EngineParams params;
    explicit Rig (double sampleRate = 48000, const EngineParams& p = {}) : fs (sampleRate), params (p)
    {
        engine->prepare (fs, 2);
        engine->cabinet().load (0, makeFactoryIr ((int) p.cabA.ir, fs));
        engine->cabinet().load (1, makeFactoryIr ((int) p.cabB.ir, fs));
    }
    Stereo run (const std::vector<float>& in, int block = 256, int channels = 2)
    {
        Stereo out { in, in };
        for (size_t pos = 0; pos < in.size(); pos += (size_t) block)
        {
            const int n = (int) std::min ((size_t) block, in.size() - pos);
            float* ch[2] = { out[0].data() + pos, out[1].data() + pos };
            engine->setParams (params);
            engine->process (ch, channels, n);
        }
        return out;
    }
};

/** All nonlinear and tonal stages off: the chain should be transparent. */
inline EngineParams neutralParams()
{
    EngineParams p;
    p.low.distOn = p.mid.distOn = p.high.distOn = 0;
    p.low.comp.on = 0; p.high.level = 0;
    p.bandMode = 0; p.fizzAmount = 0; p.ampOn = 0; p.cabOn = 0; p.limiterOn = 0; p.subCut = 15; p.width = 1; p.oversampling = 0;
    return p;
}
} // namespace test
