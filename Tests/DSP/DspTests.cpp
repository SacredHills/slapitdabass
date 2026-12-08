#include "Presets/FactoryPresets.h"
#include "TestSupport.h"
#include <chrono>
#include <cstring>
#include <new>

using namespace test;

// Counts heap allocations so the tests can prove process() never allocates.
static std::atomic<long> gAllocs { 0 };
void* operator new (std::size_t n) { ++gAllocs; if (auto* p = std::malloc (n ? n : 1)) return p; throw std::bad_alloc(); }
void operator delete (void* p) noexcept { std::free (p); }
void operator delete (void* p, std::size_t) noexcept { std::free (p); }

TEST_CASE (free_bands_are_independent_filters)
{
    const double fs = 48000;
    auto gainAt = [&] (double f, double low, double centre, double high, int band)
    {
        Crossover x;
        x.set (BandMode::Free, low, high, 1, fs, centre);
        double s = 0; const int n = 48000;
        for (int i = 0; i < n; ++i)
        {
            float l, m, h;
            x.process ((float) std::sin (2 * 3.14159265358979 * f * i / fs), l, m, h);
            if (i > n / 2) s += std::pow (band == 0 ? l : band == 1 ? m : h, 2.0);
        }
        return 10 * std::log10 (2 * s / (n / 2));
    };
    // low-pass corner: two one-pole sections, 6 dB down at the corner
    CHECK (std::abs (gainAt (200, 200, 500, 2000, 0) + 6.02) < 0.3, "low band corner");
    CHECK (std::abs (gainAt (2000, 200, 500, 2000, 2) + 6.02) < 0.3, "high band corner");
    // steeper slopes fall faster
    { Crossover a, b; a.set (BandMode::Free, 200, 2000, 1, fs, 500); b.set (BandMode::Free, 200, 2000, 3, fs, 500);
      auto g = [] (Crossover& c, double f) { double s = 0; for (int i = 0; i < 48000; ++i) { float l, m, h; c.process ((float) std::sin (2 * 3.14159265358979 * f * i / 48000.0), l, m, h); if (i > 24000) s += l * l; } return 10 * std::log10 (2 * s / 24000); };
      CHECK (g (b, 1000) < g (a, 1000) - 15.0, "48 dB/oct low band falls much faster than 12 dB/oct"); }
    // moving the mid centre moves only the mid band
    CHECK (std::abs (gainAt (200, 200, 500, 2000, 0) - gainAt (200, 200, 1500, 2000, 0)) < 1.0e-3, "low unaffected by mid centre");
    CHECK (std::abs (gainAt (2000, 200, 500, 2000, 2) - gainAt (2000, 200, 1500, 2000, 2)) < 1.0e-3, "high unaffected by mid centre");
    CHECK (gainAt (1500, 200, 1500, 2000, 1) > gainAt (1500, 200, 300, 2000, 1) + 3.0, "mid band follows its centre");
    // overlapping bands leave a dip where they cross
    Crossover x;
    x.set (BandMode::Free, 120, 1800, 1, fs, 500);
    std::vector<std::complex<float>> h (1 << 15);
    for (size_t i = 0; i < h.size(); ++i) { float l, m, hi; x.process (i == 0 ? 1.0f : 0.0f, l, m, hi); h[i] = l + m + hi; }
    Fft (1 << 15).transform (h.data(), false);
    double low = 0, mid = -99;
    for (int k = 1; k < (1 << 14); ++k)
    {
        const double f = k * fs / (1 << 15), g = db (std::abs (h[(size_t) k]));
        if (f > 40 && f < 80) low = std::max (low, g);
        if (f > 200 && f < 5000) mid = std::max (mid, g);
    }
    CHECK (low > -3.0 && mid > -3.0, "bands pass the spectrum overall");
}

TEST_CASE (cranked_drive_keeps_the_fundamental)
{
    // A cranked stage must stay a distorted note, not break up: the fundamental has to remain the
    // strongest part of the output at every drive and level.
    const double fs = 192000; const int n = 1 << 16;
    for (int m = 0; m < kNumDistModels; ++m)
    {
        for (double f0 : { 62.5, 187.5 })          // a low B and a mid-range note
          for (float drive : { 0.5f, 0.8f, 1.0f })
            for (float db : { -35.0f, -25.0f, -15.0f })
            {
                Distortion d; d.prepare (fs); d.set ({ m, drive, 0.5f, 0.0f, 0.6f });
                const double a = std::pow (10.0, db / 20);
                std::vector<double> y ((size_t) n);
                for (int i = 0; i < 2 * n; ++i)
                {
                    const float v = d.process ((float) (a * std::sin (2 * 3.14159265358979 * f0 * i / fs)));
                    if (i >= n) y[(size_t) (i - n)] = v;
                }
                std::complex<double> c;
                double tot = 0;
                for (int i = 0; i < n; ++i) { c += y[(size_t) i] * std::polar (1.0, -2 * 3.14159265358979 * f0 * i / fs); tot += y[(size_t) i] * y[(size_t) i]; }
                const double share = 2.0 * std::norm (c) / ((double) n * n) / (tot / n);
                CHECK (share > 0.45, "model %d, %.1f Hz, drive %.1f at %.0f dBFS: fundamental carries only %.0f%% of the power", m, f0, drive, db, share * 100);
            }
    }
}

TEST_CASE (crossover_recombines_flat)
{
    for (double fs : { 44100.0, 96000.0, 192000.0 })
        for (int order = 0; order < 3; ++order)
            for (int mode = 0; mode < 3; ++mode)
            {
                Crossover x;
                x.set ((BandMode) mode, 220, 1400, order, fs);
                const int n = 1 << 16;
                std::vector<std::complex<float>> h (n);
                for (int i = 0; i < n; ++i)
                {
                    float l, m, hi;
                    x.process (i == 0 ? 1.0f : 0.0f, l, m, hi);
                    h[(size_t) i] = l + m + hi;
                }
                Fft (n).transform (h.data(), false);
                double worst = 0;
                for (int k = 1; k < n / 2; ++k)
                {
                    const double f = k * fs / n;
                    if (f > 20 && f < 20000) worst = std::max (worst, std::abs (db (std::abs (h[(size_t) k]))));
                }
                CHECK (worst < 0.05, "fs=%.0f order=%d mode=%d ripple=%.4f dB", fs, order, mode, worst);
            }
}

TEST_CASE (crossover_slopes)
{
    const double expected[4] = { 12, 24, 48, 96 };
    for (int order = 0; order < 4; ++order)
    {
        LinkwitzRiley s;
        s.set (200, order, 48000);
        auto level = [&] (double f)
        {
            s.reset();
            auto in = sine (f, 48000, 48000, 1.0);
            std::vector<float> lo;
            for (float x : in) { float l, h; s.process (x, l, h); lo.push_back (l); }
            return db (toneAmplitude (lo, f, 48000, 24000));
        };
        const double slope = level (800) - level (1600);
        if (order == 3)
        {
            // 96 dB/oct falls below float precision within an octave, so compare with the ideal curve nearby
            const double want = -20.0 * std::log10 (1.0 + std::pow (300.0 / 200.0, 16.0));
            CHECK (std::abs (level (300) - want) < 1.5, "order 3 at 300 Hz: %.2f dB, expected %.2f", level (300), want);
            CHECK (std::abs (level (200) + 6.02) < 0.2, "order 3 crossover point %.2f dB", level (200));
            continue;
        }
        CHECK (std::abs (slope - expected[order]) < 2.0, "order %d slope %.2f dB/oct", order, slope);
        CHECK (std::abs (level (200) + 6.02) < 0.2, "order %d crossover point %.2f dB", order, level (200));
    }
}

TEST_CASE (oversampler_is_flat_with_exact_latency)
{
    for (int stages = 0; stages <= 4; ++stages)
    {
        auto os = std::make_unique<Oversampler>();
        os->prepare(); os->setStages (stages);
        for (double f : { 50.0, 1000.0, 10000.0, 18000.0 })
        {
            os->reset();
            const auto in = sine (f, 48000, 4096, 0.5);
            std::vector<float> out = in;
            for (size_t pos = 0; pos < out.size(); pos += kChunk)
            {
                os->upsample (out.data() + pos, kChunk);
                os->downsample (out.data() + pos, kChunk);
            }
            const int lat = os->latency();
            double err = 0;
            for (size_t i = 1000; i < out.size(); ++i) err = std::max (err, (double) std::abs (out[i] - in[i - (size_t) lat]));
            CHECK (err < 0.005, "stages=%d f=%.0f latency=%d err=%.5f", stages, f, lat, err);
        }
    }
}

TEST_CASE (engine_neutral_is_flat_and_latency_is_exact)
{
    for (int os = 0; os <= 4; ++os)
    {
        auto p = neutralParams();
        p.oversampling = (float) os;
        Rig rig (48000, p);
        std::vector<float> in (8192, 0.0f);
        in[0] = 0.5f;
        auto out = rig.run (in);
        const int expected = rig.engine->latencyFor (p);
        int at = 0;
        for (int i = 0; i < 8192; ++i) if (std::abs (out[0][(size_t) i]) > std::abs (out[0][(size_t) at])) at = i;
        // all-pass crossover and the 15 Hz sub filter smear the peak by a few samples at most
        CHECK (std::abs (at - expected) <= 8, "os=%d peak at %d, reported %d", os, at, expected);

        for (double f : { 80.0, 220.0, 700.0, 1400.0, 5000.0, 12000.0 })
        {
            Rig r (48000, p);
            auto o = r.run (sine (f, 48000, 48000, 0.2));
            const double g = db (toneAmplitude (o[0], f, 48000, 24000) / 0.2);
            CHECK (std::abs (g) < 0.25, "os=%d f=%.0f gain=%.3f dB", os, f, g);
        }
    }
}

TEST_CASE (distortion_models_are_distinct_and_level_dependent)
{
    const double fs = 192000, f = 200;
    std::vector<std::vector<double>> signatures;
    for (int m = 0; m < kNumDistModels; ++m)
    {
        auto harmonics = [&] (double amp)
        {
            Distortion d; d.prepare (fs); d.set ({ m, 0.5f, 0.5f, 0.0f, 1.0f });
            std::vector<float> y;
            for (float x : sine (f, fs, 96000, amp)) y.push_back (d.process (x));
            std::vector<double> h;
            const double f1 = std::max (1.0e-9, toneAmplitude (y, f, fs, 48000));
            for (int k = 2; k <= 9; ++k) h.push_back (toneAmplitude (y, f * k, fs, 48000) / f1);
            for (float v : y) CHECK (std::isfinite (v) && std::abs (v) < 8.0f, "model %d unstable", m);
            return h;
        };
        const auto loud = harmonics (0.3), quiet = harmonics (0.01);
        double tl = 0, tq = 0;
        for (size_t i = 0; i < loud.size(); ++i) { tl += loud[i] * loud[i]; tq += quiet[i] * quiet[i]; }
        tl = std::sqrt (tl); tq = std::sqrt (tq);
        std::printf ("    %-13s THD loud %6.1f%%  quiet %6.1f%%  H2 %.3f H3 %.3f\n", distModelNames()[(size_t) m].c_str(), tl * 100, tq * 100, loud[0], loud[1]);
        CHECK (tl > 0.02, "model %d barely distorts", m);
        CHECK (std::abs (tl - tq) > 0.005, "model %d ignores level", m);
        signatures.push_back (loud);
    }
    for (size_t a = 0; a < signatures.size(); ++a)
        for (size_t b = a + 1; b < signatures.size(); ++b)
        {
            double d = 0;
            for (size_t i = 0; i < signatures[a].size(); ++i) d += std::abs (signatures[a][i] - signatures[b][i]);
            CHECK (d > 0.02, "models %zu and %zu have near-identical harmonics (%.4f)", a, b, d);
        }
}

/** Energy of non-harmonic components relative to the fundamental, for a 5 kHz tone. */
static double aliasDb (int model, int stages)
{
    const double fs = 48000, f = 4987.0;
    auto os = std::make_unique<Oversampler>(); os->prepare(); os->setStages (stages);
    Distortion d; d.prepare (fs * (1 << stages)); d.set ({ model, 0.8f, 0.5f, 0.0f, 1.0f });
    auto y = sine (f, fs, 1 << 15, 0.3);
    for (size_t pos = 0; pos < y.size(); pos += kChunk)
    {
        float* up = os->upsample (y.data() + pos, kChunk);
        for (int i = 0; i < kChunk << stages; ++i) up[i] = d.process (up[i]);
        os->downsample (y.data() + pos, kChunk);
    }
    const int n = 16384;
    std::vector<std::complex<float>> spec (n);
    for (int i = 0; i < n; ++i)
    {
        const double t = 2 * kPi * i / n;
        const double w = 0.35875 - 0.48829 * std::cos (t) + 0.14128 * std::cos (2 * t) - 0.01168 * std::cos (3 * t);
        spec[(size_t) i] = (float) (w * y[y.size() - n + (size_t) i]);
    }
    Fft (n).transform (spec.data(), false);
    double fund = 0, alias = 0;
    for (int k = 8; k < n / 2; ++k)
    {
        const double hz = k * fs / n;
        const double e = std::norm (spec[(size_t) k]);
        const double nearest = std::round (hz / f) * f;
        if (std::abs (hz - f) < 20) fund += e;
        else if ((nearest < 1 || std::abs (hz - nearest) > 20) && hz < 20000) alias += e;
    }
    return 10 * std::log10 ((alias + 1e-30) / fund);
}

TEST_CASE (free_bands_do_not_cancel_into_a_deep_notch)
{
    // the three free filters are not phase aligned; the polarity choice keeps their sum from collapsing
    const double fs = 48000; const int n = 1 << 14;
    for (int slope = 0; slope < 4; ++slope)
    {
        Crossover c; c.set (BandMode::Free, 177.0, 1135.0, slope, fs, 715.0, std::max (0, slope - 1), slope);
        std::vector<std::complex<float>> spec ((size_t) n);
        for (int i = 0; i < 3000 + n; ++i)
        {
            float lo, mi, hi; c.process (i == 3000 ? 1.0f : 0.0f, lo, mi, hi);
            if (i >= 3000) spec[(size_t) (i - 3000)] = lo + mi + hi;
        }
        Fft (n).transform (spec.data(), false);
        double worst = 1e9;
        for (int k = 1; k < n / 2; ++k)
        {
            const double hz = k * fs / n;
            if (hz > 30 && hz < 12000) worst = std::min (worst, (double) std::abs (spec[(size_t) k]));
        }
        std::printf ("    slope %d: deepest dip %.1f dB\n", slope, 20 * std::log10 (worst));
        CHECK (worst > (slope == 3 ? 0.2 : 0.35), "slope %d: free bands cancel to %.1f dB", slope, 20 * std::log10 (worst));
    }
}

TEST_CASE (each_free_band_has_its_own_slope)
{
    // changing one band's slope must not change the other two
    const double fs = 48000; const int n = 1 << 14;
    auto bandsAt = [&] (int sl, int sm, int sh)
    {
        Crossover c; c.set (BandMode::Free, 200.0, 2000.0, sl, fs, 700.0, sm, sh);
        std::vector<float> lo, mi, hi;
        for (int i = 0; i < 3000 + n; ++i) { float a, b, d; c.process (i == 3000 ? 1.0f : 0.0f, a, b, d); if (i >= 3000) { lo.push_back (a); mi.push_back (b); hi.push_back (d); } }
        return std::array<std::vector<float>, 3> { lo, mi, hi };
    };
    const auto a = bandsAt (1, 1, 1), b = bandsAt (3, 1, 1), c2 = bandsAt (1, 3, 1), d = bandsAt (1, 1, 3);
    // the polarity choice may flip a band's sign, which is not a change in its filter
    auto same = [] (const std::vector<float>& x, const std::vector<float>& y)
    { for (size_t i = 0; i < x.size(); ++i) if (std::abs (std::abs (x[i]) - std::abs (y[i])) > 1.0e-6f) return false; return true; };
    CHECK (! same (a[0], b[0]) && same (a[1], b[1]) && same (a[2], b[2]), "low slope changes only the low band");
    CHECK (same (a[0], c2[0]) && ! same (a[1], c2[1]) && same (a[2], c2[2]), "mid slope changes only the mid band");
    CHECK (same (a[0], d[0]) && same (a[1], d[1]) && ! same (a[2], d[2]), "high slope changes only the high band");
}

TEST_CASE (advanced_tone_controls_are_audible)
{
    // each advanced control must change the output by a clearly measurable amount over its range
    const auto in = realisticBass (48000, 3, 41.2, 0.25, false, 550.0);
    struct Case { const char* name; void (*set) (EngineParams&, float); float lo, hi; };
    const Case cases[] = {
        { "mid_harmonics", [] (EngineParams& p, float v) { p.midHarmonics = v; }, 0, 1 },
        { "fizz_amount", [] (EngineParams& p, float v) { p.fizzAmount = v; }, 0, 1 },
        { "pick_attack", [] (EngineParams& p, float v) { p.pickAttack = v; }, 0, 1 },
        { "trans_attack", [] (EngineParams& p, float v) { p.transAttack = v; }, -1, 1 },
        { "low_transient", [] (EngineParams& p, float v) { p.lowTransient = v; }, -1, 1 } };
    for (const auto& c : cases)
    {
        EngineParams a = neutralParams(), b = a;
        for (auto* q : { &a, &b }) { q->mid.drive = 0.6f; q->high.drive = 0.5f; q->mid.model = 2; q->high.model = 1; q->bandMode = 0; q->cabOn = 0; q->fizzFreq = 3000; }
        c.set (a, c.lo); c.set (b, c.hi);
        Rig ra (48000, a), rb (48000, b);
        const auto ya = ra.run (in), yb = rb.run (in);
        double num = 0, den = 0;
        for (size_t i = 0; i < ya[0].size(); ++i) { const double d = ya[0][i] - yb[0][i]; num += d * d; den += (double) ya[0][i] * ya[0][i]; }
        const double rel = 10 * std::log10 (num / (den + 1e-30) + 1e-30);
        std::printf ("    %-14s changes the output by %.1f dB (relative)\n", c.name, rel);
        CHECK (rel > -26.0, "%s only changes the output by %.1f dB", c.name, rel);
    }
}

TEST_CASE (oversampling_reduces_aliasing)
{
    std::printf ("    aliasing, dB below fundamental (5 kHz sine, drive 0.8)\n    %-13s    off     2x     4x     8x    16x\n", "model");
    for (int m = 0; m < kNumDistModels; ++m)
    {
        std::array<double, 5> a {};
        for (int s = 0; s <= 4; ++s) a[(size_t) s] = aliasDb (m, s);
        std::printf ("    %-13s %6.1f %6.1f %6.1f %6.1f %6.1f\n", distModelNames()[(size_t) m].c_str(), a[0], a[1], a[2], a[3], a[4]);
        CHECK (a[3] < a[0] - 10 || a[3] < -70, "model %d: 8x barely helps (%.1f -> %.1f)", m, a[0], a[3]);
        CHECK (a[3] < -45, "model %d aliasing at 8x too high: %.1f", m, a[3]);
    }
}

TEST_CASE (compressor_static_curve_and_timing)
{
    Compressor c; c.prepare (48000);
    CompSettings s; s.on = true; s.thresholdDb = -20; s.ratio = 4; s.kneeDb = 0; s.attackMs = 1; s.releaseMs = 50; s.rmsBlend = 1; s.rmsWindowMs = 20;
    c.set (s);
    auto x = sine (1000, 48000, 48000, dbToGain (-8.0f));
    float* ch[1] = { x.data() };
    c.process (ch, 1, 48000);
    const double out = db (toneAmplitude (x, 1000, 48000, 24000));
    CHECK (std::abs (out - (-17.0)) < 1.0, "expected about -17 dB, got %.2f", out);
    CHECK (Compressor::reductionDb (-40, s) == 0.0f, "below threshold must not reduce");
}

TEST_CASE (gate_opens_and_closes_smoothly)
{
    NoiseGate g; g.prepare (48000);
    GateSettings s; s.on = true; s.thresholdDb = -40; s.rangeDb = 80;
    g.set (s);
    auto x = sine (100, 48000, 96000, 0.2);
    for (size_t i = 48000; i < x.size(); ++i) x[i] *= 0.005f;     // -66 dBFS tail
    float* ch[1] = { x.data() };
    g.process (ch, 1, (int) x.size());
    CHECK (std::abs (toneAmplitude (std::vector<float> (x.begin(), x.begin() + 40000), 100, 48000, 20000) - 0.2) < 0.005, "open gate must pass");
    CHECK (rms (x, 90000) < 1.0e-5, "closed gate residual %.8f", rms (x, 90000));
    double jump = 0; for (size_t i = 1; i < x.size(); ++i) jump = std::max (jump, (double) std::abs (x[i] - x[i - 1]));
    CHECK (jump < 0.2 * 2 * kPi * 100 / 48000 * 1.6 + 0.01, "click detected: %.4f", jump);
}

TEST_CASE (limiter_never_exceeds_ceiling)
{
    Limiter l; l.prepare (48000); l.set (true, -1.0f, 40.0f);
    auto x = whiteNoise (96000, 1.0);
    for (size_t i = 5000; i < x.size(); i += 997) x[i] = 6.0f;
    auto y = x;
    float* ch[1] = { x.data() };
    // measure gain applied before the safety clamp by checking the limiter reduces, not clips
    l.process (ch, 1, (int) x.size());
    CHECK (peakOf (x) <= dbToGain (-1.0f) + 1.0e-6, "peak %.6f", peakOf (x));
    int clipped = 0;
    for (size_t i = (size_t) l.latency(); i < x.size(); ++i)
        if (std::abs (y[i - (size_t) l.latency()]) < 0.3f && std::abs (x[i]) >= dbToGain (-1.0f) - 1.0e-6f) ++clipped;
    CHECK (clipped == 0, "%d quiet samples were clipped", clipped);
}

TEST_CASE (transient_shaper_changes_attack)
{
    auto bass = synthBass (48000, 2, 55, 0.5, false);
    auto onsetEnergy = [&] (float amount)
    {
        TransientShaper t; t.prepare (48000); t.set ({ amount, 0, 0.5f, 0 });
        auto x = bass; float* ch[1] = { x.data() };
        t.process (ch, 1, (int) x.size());
        return rms (std::vector<float> (x.begin() + 24000, x.begin() + 24480));
    };
    CHECK (onsetEnergy (1) > onsetEnergy (0) * 1.1, "attack boost %.4f vs %.4f", onsetEnergy (1), onsetEnergy (0));
    CHECK (onsetEnergy (-1) < onsetEnergy (0) * 0.9, "attack cut");
}

TEST_CASE (dynamic_eq_reacts_to_level)
{
    auto gainAt = [] (double amp)
    {
        Equalizer eq; eq.prepare (48000);
        std::array<EqBandSettings, kEqBands> s;
        s[3] = { true, 0, 500, 0, 1, true, 0, -30, -9 };
        eq.set (false, s);
        auto x = sine (500, 48000, 48000, amp);
        for (size_t pos = 0; pos < x.size(); pos += 64) { float* ch[1] = { x.data() + pos }; eq.process (ch, 1, 64); }
        return db (toneAmplitude (x, 500, 48000, 24000) / amp);
    };
    CHECK (std::abs (gainAt (0.01)) < 0.2, "quiet %.2f", gainAt (0.01));
    CHECK (gainAt (0.5) < -8.0, "loud %.2f", gainAt (0.5));
}

TEST_CASE (eq_pass_filter_slopes)
{
    for (int slope = 0; slope < 4; ++slope)
        for (auto type : { FilterType::HighPass, FilterType::LowPass })
        {
            auto level = [&] (double f)
            {
                Equalizer eq; eq.prepare (48000);
                std::array<EqBandSettings, kEqBands> s;
                s[0] = { true, (int) type, 500, 0, 0.9f, false, slope, -24, 0 };
                eq.set (false, s);
                auto x = sine (f, 48000, 48000, 0.5);
                for (size_t pos = 0; pos < x.size(); pos += 64) { float* ch[1] = { x.data() + pos }; eq.process (ch, 1, 64); }
                return db (toneAmplitude (x, f, 48000, 24000) / 0.5);
            };
            const bool hp = type == FilterType::HighPass;
            const double per = hp ? level (125) - level (62.5) : level (2000) - level (4000);
            const double want = 12.0 * (slope + 1);
            CHECK (std::abs (per - want) < (hp ? 2.0 : 4.5), "slope %d %s measured %.1f dB/oct", slope, hp ? "HP" : "LP", per);
            CHECK (std::abs (level (hp ? 5000 : 50)) < 0.3, "passband must stay flat");
        }
}

TEST_CASE (virtual_mics_behave_like_mics)
{
    auto gain = [] (int mic, float pos, float dist, double f)
    {
        VirtualMic m; m.prepare (48000); m.set (mic, pos, dist);
        std::vector<float> y;
        for (float x : sine (f, 48000, 48000, 0.25)) y.push_back (m.process (x));
        return db (toneAmplitude (y, f, 48000, 24000) / 0.25);
    };
    for (int m = 0; m < kNumMics; ++m)
    {
        CHECK (gain (m, 0, 0.2f, 5000) - gain (m, 1, 0.2f, 5000) > 6.0, "%s: edge must be darker than centre", micName (m));
        CHECK (gain (m, 0.3f, 0, 100) - gain (m, 0.3f, 1, 100) > 4.0, "%s: close must have more bass", micName (m));
        CHECK (gain (m, 0.3f, 0, 300) + gain (m, 0.3f, 0, 5000) - gain (m, 0.3f, 1, 300) - gain (m, 0.3f, 1, 5000) > 12.0, "%s: distance must act above the crossover", micName (m));
        for (int o = m + 1; o < kNumMics; ++o)
        {
            double d = 0;
            for (double f : { 60.0, 150.0, 1500.0, 4000.0, 9000.0 }) d += std::abs (gain (m, 0.3f, 0.2f, f) - gain (o, 0.3f, 0.2f, f));
            CHECK (d > 3.0, "mics %d and %d sound the same", m, o);
        }
    }
}

TEST_CASE (original_mic_adds_nothing_at_the_default_spot)
{
    VirtualMic m; m.prepare (48000); m.set (0, 0.3f, 0.2f);
    double err = 0;
    for (float x : whiteNoise (4800, 0.5, 9)) err = std::max (err, (double) std::abs (m.process (x) - x));
    CHECK (err < 1.0e-4, "default mic colours the sound (%.6f)", err);
}

TEST_CASE (trim_removes_pre_delay_and_tail)
{
    ImpulseResponse ir; ir.sampleRate = 48000;
    ir.left.assign (30000, 0.0f);
    ir.left[1000] = 1.0f; ir.left[1010] = -0.5f; ir.left[3000] = 1.0e-5f;     // arrival, ring, inaudible tail
    ir.right = ir.left;
    trimIr (ir);
    CHECK (ir.left.size() < 200, "trimmed length %zu", ir.left.size());
    size_t peakAt = 0;
    for (size_t i = 0; i < ir.left.size(); ++i) if (std::abs (ir.left[i]) > std::abs (ir.left[peakAt])) peakAt = i;
    CHECK (peakAt <= 16, "arrival at %zu", peakAt);
    CHECK (ir.left.size() == ir.right.size(), "channels stay aligned");
}

TEST_CASE (cab_pan_and_polarity)
{
    auto render = [] (float pan, float phaseB)
    {
        EngineParams p;
        p.cabB = p.cabA; p.cabBlend = 0.5f; p.cabB.phase = phaseB; p.cabA.pan = p.cabB.pan = pan; p.low.mute = 1;
        Rig r (48000, p);
        return r.run (synthBass (48000, 0.5, 82.4, 0.25, false, 0.9));
    };
    const auto left = render (-1, 0), same = render (0, 0), cancelled = render (0, 1);
    // content below Mono Below stays centred by design, so the far side is quiet rather than silent
    CHECK (rms (left[1], 4800) < 0.15 * rms (left[0], 4800) && rms (left[0], 4800) > 0.01, "hard left: L %.4f R %.4f", rms (left[0], 4800), rms (left[1], 4800));
    CHECK (rms (cancelled[0], 4800) < rms (same[0], 4800) * 0.02, "identical mics with one inverted must cancel");
}

TEST_CASE (convolver_matches_direct_convolution)
{
    auto ir = whiteNoise (1000, 0.1, 5);
    auto x = whiteNoise (3000, 0.5, 6);
    auto c = std::make_unique<Convolver> (ir);
    double err = 0;
    for (size_t n = 0; n < x.size(); ++n)
    {
        double ref = 0;
        for (size_t k = 0; k < ir.size() && k <= n; ++k) ref += (double) ir[k] * x[n - k];
        err = std::max (err, std::abs (ref - c->process (x[n])));
    }
    CHECK (err < 1.0e-3, "max error %.6f", err);
}

TEST_CASE (factory_irs_and_resampling)
{
    for (int i = 0; i < kNumFactoryIrs; ++i)
        for (double fs : { 44100.0, 192000.0 })
        {
            const auto ir = makeFactoryIr (i, fs);
            for (float v : ir.left) CHECK (std::isfinite (v), "ir %d", i);
            CHECK (ir.left.size() <= (size_t) (kMaxIrSeconds * fs), "ir %d too long", i);
        }
    const auto up = resampleIr (sine (1000, 44100, 4410, 1.0), 44100, 96000);
    // resampling an impulse response scales samples by the rate ratio to keep filter gain
    CHECK (std::abs (toneAmplitude (up, 1000, 96000, 1000) - 44100.0 / 96000.0) < 0.01, "%.4f", toneAmplitude (up, 1000, 96000, 1000));
}

TEST_CASE (pitch_shifter_transposes_bass)
{
    for (float st : { -12.0f, -5.0f, 7.0f })
    {
        auto p = std::make_unique<PitchShifter>(); p->prepare (48000); p->setSemitones (st);
        auto x = sine (82.41, 48000, 96000, 0.3);
        float* ch[1] = { x.data() };
        p->process (ch, 1, (int) x.size());
        const auto r = detectPitch (std::vector<float> (x.end() - 24000, x.end()), 48000);
        const double want = 82.41 * std::pow (2.0, st / 12.0);
        CHECK (r.valid && std::abs (1200 * std::log2 (r.frequency / want)) < 25, "st=%.0f got %.2f want %.2f", st, r.frequency, want);
    }
}

TEST_CASE (tuner_reads_low_notes)
{
    for (double f : { 24.50, 30.87, 41.20, 55.0, 98.0, 196.0 })
    {
        const auto r = detectPitch (sine (f, 48000, 24000, 0.3), 48000);
        CHECK (r.valid && std::abs (1200 * std::log2 (r.frequency / f)) < 3, "f=%.2f got %.3f", f, r.frequency);
    }
}

TEST_CASE (parameter_ids_unique_and_defaults_in_range)
{
    std::vector<std::string> ids;
    EngineParams d;
    for (const auto& s : parameterSpecs())
    {
        CHECK (s.def >= s.min && s.def <= s.max, "%s default %.2f", s.id.c_str(), s.def);
        CHECK (std::find (ids.begin(), ids.end(), s.id) == ids.end(), "duplicate %s", s.id.c_str());
        ids.push_back (s.id);
    }
    std::printf ("    %zu parameters\n", ids.size());
}

TEST_CASE (every_parameter_changes_the_output)
{
    // Guards against controls that do nothing. Each parameter is tested in a context that exercises it.
    auto base = [] (const std::string& id)
    {
        EngineParams p;
        p.low.comp.on = p.mid.comp.on = p.high.comp.on = 1;
        p.low.comp.threshold = p.mid.comp.threshold = p.high.comp.threshold = -40;
        p.comp.on = 1; p.comp.threshold = -40; p.gateOn = 1; p.gateThreshold = -22;
        for (auto& e : p.eq) { e.on = 1; e.gain = 6; e.threshold = -50; }
        p.cabBlend = 0.5f; p.limiterCeiling = -9; p.satAmount = 0.3f; p.pickAttack = 0.3f; p.fizzAmount = 0.6f; p.midHarmonics = 0.3f;
        p.subEnhance = 0.4f; p.width = 1.4f; p.transAttack = 0.4f; p.inputGain = 3;
        if (id.rfind ("eq", 0) == 0 && (id.find ("_thresh") != std::string::npos || id.find ("_range") != std::string::npos))
            for (auto& e : p.eq) { e.dynamic = 1; e.type = 0; }
        if (id.rfind ("eq", 0) == 0 && (id.find ("_gain") != std::string::npos || id.find ("_dyn") != std::string::npos))
            for (auto& e : p.eq) e.type = 0;       // high/low pass have no gain by definition
        if (id.find ("_slope") != std::string::npos && id.rfind ("eq", 0) == 0)
            for (auto& e : p.eq) e.type = (float) FilterType::HighPass;
        return p;
    };
    auto input = synthBass (48000, 1.6, 55, 0.3, false, 0.9);
    for (size_t i = 40000; i < input.size(); i += 9000)
        for (size_t k = i; k < std::min (input.size(), i + 3000); ++k) input[k] *= 0.05f;
    for (size_t k = 48000; k < 70000; ++k) input[k] *= 0.04f;     // long gap so the gate closes

    auto render = [&] (const EngineParams& p)
    {
        Rig r (48000, p);
        Stereo o { input, input };
        for (size_t i = 0; i < o[1].size(); ++i) o[1][i] *= 0.7f;      // stereo content for width / link
        for (size_t pos = 0; pos < input.size(); pos += 256)
        {
            float* ch[2] = { o[0].data() + pos, o[1].data() + pos };
            r.engine->setParams (p);
            r.engine->process (ch, 2, (int) std::min<size_t> (256, input.size() - pos));
        }
        return o;
    };
    for (const auto& s : parameterSpecs())
    {
        auto a = base (s.id), b = a;
        if (s.id == "cab_a_ir" || s.id == "cab_b_ir") continue;     // IR choice is loaded by the host layer
        if (s.id == "comp_rms") { a.compDetector = b.compDetector = 1; }
        if (s.id == "xover_high" || s.id == "xover_low") { a.high.level = b.high.level = 6; }
        if (s.id == "mid_center" || s.id == "xover_low" || s.id == "xover_high") a.bandMode = b.bandMode = 0;     // only the free bands use these
        float& va = s.ref (a);
        float& vb = s.ref (b);
        if (s.kind == ParamKind::Bool) vb = va > 0.5f ? 0.0f : 1.0f;
        else if (s.kind == ParamKind::Choice) vb = va >= s.max ? va - 1 : va + 1;
        else { va = s.min + 0.3f * (s.max - s.min); vb = s.min + 0.75f * (s.max - s.min); }
        const auto x = render (a), y = render (b);
        double diff = 0;
        for (int c = 0; c < 2; ++c) for (size_t i = 0; i < input.size(); ++i) diff = std::max (diff, (double) std::abs (x[(size_t) c][i] - y[(size_t) c][i]));
        CHECK (diff > 1.0e-5, "parameter '%s' has no audible effect (%.2g)", s.id.c_str(), diff);
    }
}

TEST_CASE (robust_across_rates_blocks_and_extreme_settings)
{
    std::mt19937 rng (11);
    for (double fs : { 44100.0, 48000.0, 88200.0, 96000.0, 176400.0, 192000.0 })
    {
        Rig r (fs);
        auto in = synthBass (fs, 0.6, 30.87, 0.2, true);
        for (int round = 0; round < 12; ++round)
        {
            EngineParams p;
            std::uniform_real_distribution<float> u (0, 1);
            for (const auto& s : parameterSpecs())
            {
                const float t = u (rng);
                s.ref (p) = s.kind == ParamKind::Float ? s.min + t * (s.max - s.min) : std::round (s.min + t * (s.max - s.min));
            }
            p.bypass = 0; p.limiterOn = 1;
            r.params = p;
            const int block = 1 + (int) (rng() % 1500);
            const auto o = r.run (std::vector<float> (in.begin(), in.begin() + 4000), block, round % 3 == 0 ? 1 : 2);
            for (float v : o[0]) CHECK (std::isfinite (v) && std::abs (v) <= 1.01f, "fs=%.0f block=%d value=%f", fs, block, v);
        }
    }
}

TEST_CASE (block_size_does_not_change_the_result)
{
    auto in = synthBass (48000, 0.5, 41.2, 0.25, false);
    Rig a, b;
    const auto x = a.run (in, 64), y = b.run (in, 4096);
    double diff = 0; for (size_t i = 0; i < in.size(); ++i) diff = std::max (diff, (double) std::abs (x[0][i] - y[0][i]));
    CHECK (diff < 1.0e-6, "difference %.2g", diff);
}

TEST_CASE (parameter_jumps_do_not_click)
{
    EngineParams p = neutralParams();
    Rig r (48000, p);
    auto in = sine (100, 48000, 24000, 0.2);
    auto o1 = r.run (in);
    r.params.inputGain = 12; r.params.outputGain = -12; r.params.mid.level = 6;
    auto o2 = r.run (in);
    std::vector<float> all = o1[0]; all.insert (all.end(), o2[0].begin(), o2[0].end());
    double jump = 0; for (size_t i = 20000; i < 30000; ++i) jump = std::max (jump, (double) std::abs (all[i] - all[i - 1]));
    CHECK (jump < 0.02, "largest sample step %.4f", jump);
}

TEST_CASE (no_allocation_in_process)
{
    Rig r;
    auto buf = synthBass (48000, 0.2, 55, 0.1, true);
    auto buf2 = buf;
    float* ch[2] = { buf.data(), buf2.data() };
    EngineParams p;
    const long before = gAllocs.load();
    for (int i = 0; i < 20; ++i)
    {
        p.oversampling = (float) (i / 4); p.mid.model = (float) (i % kNumDistModels); p.transpose = (float) (i % 3);
        r.engine->setParams (p);
        r.engine->process (ch, 2, 4096);
    }
    CHECK (gAllocs.load() == before, "%ld allocations", gAllocs.load() - before);
}

TEST_CASE (silence_stays_silent_and_denormals_do_not_slow_it)
{
    Rig r;
    auto loud = synthBass (48000, 1, 55, 0.25, false);
    std::vector<float> quiet (48000 * 4, 0.0f);
    auto time = [&] (const std::vector<float>& x)
    {
        const auto t0 = std::chrono::steady_clock::now();
        auto o = r.run (x);
        const double sec = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / (x.size() / 48000.0);
        return std::pair { sec, o };
    };
    const auto a = time (loud);
    time (quiet);
    const auto b = time (quiet);
    CHECK (rms (b.second[0], 100000) < 1.0e-4, "noise floor %.1f dB", db (rms (b.second[0], 100000)));
    CHECK (b.first < a.first * 2.0 + 0.02, "silence cost %.3f vs signal %.3f", b.first, a.first);
    std::printf ("    noise floor after silence: %.1f dBFS\n", db (rms (b.second[0], 100000)));
}

TEST_CASE (report_cpu_and_latency)
{
    std::printf ("    oversampling  CPU (one core, stereo)  latency @48k\n");
    const char* names[5] = { "Off", "2x", "4x", "8x", "16x" };
    auto in = synthBass (48000, 3, 55, 0.2, true);
    for (int os = 0; os <= 4; ++os)
    {
        EngineParams p; p.oversampling = (float) os;
        Rig r (48000, p);
        const auto t0 = std::chrono::steady_clock::now();
        r.run (in);
        const double load = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / 3.0;
        const int lat = r.engine->latencyFor (p);
        std::printf ("    %-12s  %5.1f %%                 %d samples (%.2f ms)\n", names[os], load * 100, lat, lat / 48.0);
    }
}

TEST_CASE (factory_presets_are_valid_and_level_matched)
{
    // a DI with a recording's spectral balance (low-heavy); presets are levelled on it
    auto phrase = realisticBass (48000, 3, 41.2, 0.25, false, 550.0);
    for (const auto& preset : factoryPresets())
    {
        for (const auto& [id, v] : preset.values)
        {
            const ParamSpec* spec = nullptr;
            for (const auto& s : parameterSpecs()) if (s.id == id) spec = &s;
            CHECK (spec != nullptr, "%s: unknown parameter %s", preset.name, id);
            if (spec != nullptr) CHECK (v >= spec->min && v <= spec->max, "%s: %s=%.2f out of range", preset.name, id, v);
        }
        EngineParams p;
        applyPreset (preset, p);
        Rig r (48000, p);
        const auto o = r.run (phrase);
        const double level = db (rms (o[0], 12000)), peak = db (peakOf (o[0]));
        std::printf ("    %-24s rms %6.1f dBFS  peak %6.1f dBFS\n", preset.name, level, peak);
        CHECK (peak <= -0.25, "%s clips", preset.name);
        CHECK (std::abs (level + 18.0) < 2.5, "%s level %.1f is not matched to -18", preset.name, level);
    }
}

int main (int argc, char** argv)
{
    int ran = 0;
    for (auto& c : cases())
    {
        if (argc > 1 && std::strstr (c.name, argv[1]) == nullptr) continue;
        const int before = failures;
        std::printf ("[ RUN  ] %s\n", c.name);
        c.fn();
        std::printf ("[ %s ] %s\n", failures == before ? " OK " : "FAIL", c.name);
        std::fflush (stdout);
        ++ran;
    }
    std::printf ("\n%d test cases, %d failed checks\n", ran, failures);
    return failures == 0 ? 0 : 1;
}

TEST_CASE (mic_distance_is_clearly_audible_through_the_engine)
{
    auto render = [] (float dist)
    {
        EngineParams p;           // default routing: the low band bypasses the cabinet
        p.cabA.distance = dist;
        Rig r (48000, p);
        return r.run (synthBass (48000, 1.0, 55.0, 0.25, false, 0.9));
    };
    const auto close = render (0), far = render (1);
    // difference in tone, ignoring overall volume: what is left after the best-fit gain match
    double xy = 0, xx = 0;
    for (size_t i = 9600; i < close[0].size(); ++i) { xy += close[0][i] * far[0][i]; xx += close[0][i] * close[0][i]; }
    const double k = xy / xx;
    double rr = 0, yy = 0;
    for (size_t i = 9600; i < close[0].size(); ++i) { const double e = far[0][i] - k * close[0][i]; rr += e * e; yy += far[0][i] * far[0][i]; }
    const double change = std::sqrt (rr / yy);
    std::printf ("    tone change close->far: %.2f, level change: %.1f dB\n", change, db (rms (far[0], 9600) / rms (close[0], 9600)));
    CHECK (change > 0.45, "distance barely changes the sound (%.2f)", change);
}
