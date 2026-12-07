#include "Engine.h"

namespace sidb
{
namespace
{
constexpr int kMaxLatency = 1 << 15;

CompSettings toComp (const CompParams& c) noexcept
{
    CompSettings s;
    s.on = c.on > 0.5f; s.thresholdDb = c.threshold; s.ratio = c.ratio; s.attackMs = c.attack;
    s.releaseMs = c.release; s.kneeDb = c.knee; s.makeupDb = c.makeup; s.mix = c.mix;
    return s;
}
int choice (float v) noexcept { return (int) std::lround (v); }
bool flag (float v) noexcept { return v > 0.5f; }
}

void Engine::prepare (double sampleRate, int)
{
    fs = sampleRate;
    fadeLen = std::max (1, (int) (0.004 * fs));
    DistCalibration::get();                // build shared tables before the audio thread needs them
    TriodeTable::get();
    AmpCalibration::get();

    gate.prepare (fs);
    for (auto& p : pitch) p.prepare (fs);
    transient.prepare (fs); lowTransientShaper.prepare (fs);
    for (auto& b : bands)
    {
        b.comp.prepare (fs);
        for (auto& o : b.os) o.prepare();
        for (auto* s : { &b.level, &b.blend, &b.distOut, &b.calib, &b.wetOn }) s->reset (fs, 20);
    }
    for (auto& o : ampOs) o.prepare();
    for (auto& o : satOs) o.prepare();
    cab.prepare (fs);
    eq.prepare (fs);
    masterComp.prepare (fs);
    limiter.prepare (fs);
    for (auto* arr : { &lowDelay, &diDelay, &bypassDelay, &pickDelay, &ampBypassDelay })
        for (auto& d : *arr) d.prepare (kMaxLatency);
    for (auto* s : { &inGain, &outGain, &bandFizz, &di, &bypassMix, &ampWet, &includeLow, &satWet, &width, &pickAmt })
        s->reset (fs, 20);
    for (int c = 0; c < kMaxChannels; ++c)
    {
        const auto i = (size_t) c;
        subOctaveLp[i].set (120.0, fs); sideHp[i].set (180.0, fs); sideAp[i].set (700.0, fs);
        subEnv[i].set (3.0f, 80.0f, fs);
        pickFast[i].set (0.2f, 25.0f, fs); pickSlow[i].set (8.0f, 60.0f, fs);
        fizzEnv[i].set (2.0f, 60.0f, fs); fizzBroad[i].set (2.0f, 60.0f, fs);
    }
    first = true;
    reset();
}

void Engine::reset() noexcept
{
    gate.reset();
    for (auto& p : pitch) p.reset();
    transient.reset(); lowTransientShaper.reset();
    for (auto& x : xover) x.reset();
    for (auto& b : bands)
    {
        b.comp.reset();
        for (auto& d : b.dist) d.reset();
        for (auto& o : b.os) o.reset();
        for (auto* a : { &b.eqLow, &b.eqMid, &b.eqHigh }) for (auto& f : *a) f.reset();
    }
    for (auto& a : amp) a.reset();
    for (auto& s : sat) s.reset();
    for (auto& o : ampOs) o.reset();
    for (auto& o : satOs) o.reset();
    eq.reset(); masterComp.reset(); limiter.reset();
    for (auto* a : { &subCut, &subShelf, &subLp, &midExciterHp, &pickHp1, &pickHp2, &mrHp, &mrMud, &mrBite, &mrAir, &fizzShelf })
        for (auto& f : *a) f.reset();
    for (auto* a : { &lowDelay, &diDelay, &bypassDelay, &pickDelay, &ampBypassDelay }) for (auto& d : *a) d.reset();
    fadeOut = fadeIn = 0;
}

int Engine::latencyFor (const EngineParams& p) const noexcept
{
    const int os = Oversampler::latencyFor (std::clamp (choice (p.oversampling), 0, 4));
    const int pitchLat = choice (p.transpose) != 0 ? (int) std::lround (0.035 * fs) : 0;
    return pitchLat + 3 * os + limiter.latency();
}

bool Engine::topologyDiffers (const EngineParams& a, const EngineParams& b) const noexcept
{
    return choice (a.oversampling) != choice (b.oversampling) || choice (a.bandMode) != choice (b.bandMode)
        || choice (a.xoverSlope) != choice (b.xoverSlope) || choice (a.ampModel) != choice (b.ampModel)
        || choice (a.low.model) != choice (b.low.model) || choice (a.mid.model) != choice (b.mid.model)
        || choice (a.high.model) != choice (b.high.model)
        || (choice (a.transpose) != 0) != (choice (b.transpose) != 0);
}

// Called while the output is faded to silence (or before the first block).
void Engine::applyTopology (const EngineParams& p) noexcept
{
    stages = std::clamp (choice (p.oversampling), 0, 4);
    const double osRate = fs * (1 << stages);
    for (auto& b : bands)
        for (int c = 0; c < kMaxChannels; ++c)
        {
            b.os[(size_t) c].setStages (stages);
            b.dist[(size_t) c].prepare (osRate);
        }
    for (int c = 0; c < kMaxChannels; ++c)
    {
        ampOs[(size_t) c].setStages (stages);
        satOs[(size_t) c].setStages (stages);
        amp[(size_t) c].prepare (osRate);
        sat[(size_t) c].prepare (osRate);
    }
    for (auto& x : xover) x.reset();
    const int os = Oversampler::latencyFor (stages);
    const int pitchLat = choice (p.transpose) != 0 ? pitch[0].latency() : 0;
    for (int c = 0; c < kMaxChannels; ++c)
    {
        const auto i = (size_t) c;
        lowDelay[i].setDelay (os);                      // matches the amplifier path
        ampBypassDelay[i].setDelay (os);
        pickDelay[i].setDelay (2 * os);                 // band + amp oversampling
        diDelay[i].setDelay (pitchLat + 3 * os);
        bypassDelay[i].setDelay (pitchLat + 3 * os + limiter.latency());
    }
}

// Per-chunk parameter update. Cheap coefficient recalculation only.
void Engine::update (const EngineParams& p, int) noexcept
{
    GateSettings g;
    g.on = flag (p.gateOn); g.thresholdDb = p.gateThreshold; g.attackMs = p.gateAttack; g.holdMs = p.gateHold;
    g.releaseMs = p.gateRelease; g.rangeDb = p.gateRange; g.hysteresisDb = p.gateHysteresis;
    gate.set (g);
    for (auto& s : pitch) s.setSemitones ((float) choice (p.transpose));
    transient.set ({ p.transAttack, p.transSustain, p.transSensitivity, p.transOutput });
    lowTransientShaper.set ({ p.lowTransient, 0.0f, 0.5f, 0.0f });

    for (auto& x : xover) x.set (choice (p.bandMode) == 0 ? BandMode::Free : BandMode::Full, p.xoverLow, p.xoverHigh, choice (p.xoverSlope), fs, p.midCentre);

    const bool anySolo = flag (p.low.solo) || flag (p.mid.solo) || flag (p.high.solo);
    const BandParams* bp[3] = { &p.low, &p.mid, &p.high };
    for (int i = 0; i < 3; ++i)
    {
        auto& b = bands[(size_t) i];
        const auto& q = *bp[i];
        const bool audible = ! flag (q.mute) && (! anySolo || flag (q.solo));
        b.level.set (audible ? dbToGain (q.level) : 0.0f);
        b.blend.set (q.blend);
        b.distOut.set (dbToGain (q.distOutput));
        b.calib.set (DistCalibration::get().gain (choice (q.model), q.drive));
        const bool preserve = i == 0 && flag (p.lowCleanPreserve);
        b.wetOn.set (flag (q.distOn) && ! preserve ? 1.0f : 0.0f);
        // the clipping stages of the mid and high bands do not see the lowest notes: those stay clean in the
        // low band, and clipping them only adds intermodulation mud
        const float lowCut = i == 0 || choice (p.bandMode) != 0 ? 0.0f : (i == 1 ? 100.0f : 250.0f);
        const DistSettings ds { choice (q.model), q.drive, q.character, q.bias, q.tone, lowCut };
        for (auto& d : b.dist) d.set (ds);
        b.comp.set (toComp (q.comp));

        static constexpr double freqs[3][3] = { { 60, 110, 190 }, { 350, 700, 1100 }, { 2200, 3800, 7000 } };
        for (int c = 0; c < kMaxChannels; ++c)
        {
            b.eqLow[(size_t) c].set  (FilterType::LowShelf,  freqs[i][0], 0.7, q.eqLow, fs);
            b.eqMid[(size_t) c].set  (FilterType::Bell,      freqs[i][1], 0.9, q.eqMid, fs);
            b.eqHigh[(size_t) c].set (FilterType::HighShelf, freqs[i][2], 0.7, q.eqHigh, fs);
        }
    }

    const AmpSettings as { choice (p.ampModel), p.ampGain, p.ampBass, p.ampMid, p.ampTreble, p.ampPresence, p.ampMaster, p.ampCharacter };
    for (auto& a : amp) a.set (as);
    ampWet.set (flag (p.ampOn) ? 1.0f : 0.0f);
    includeLow.set (flag (p.ampIncludeLow) ? 1.0f : 0.0f);

    CabSettings cs;
    cs.on = flag (p.cabOn); cs.blend = p.cabBlend; cs.lowCutHz = p.cabLowCut; cs.highCutHz = p.cabHighCut; cs.outputDb = p.cabOutput;
    auto slot = [] (const CabSlotParams& c)
    { return CabSlotSettings { choice (c.ir), c.level, choice (c.mic), c.position, c.distance, c.pan, flag (c.phase) }; };
    cs.slot[0] = slot (p.cabA);
    cs.slot[1] = slot (p.cabB);
    cab.set (cs);

    std::array<EqBandSettings, kEqBands> es;
    for (int i = 0; i < kEqBands; ++i)
    {
        const auto& e = p.eq[(size_t) i];
        es[(size_t) i] = { flag (e.on), choice (e.type), e.freq, e.gain, e.q, flag (e.dynamic), choice (e.slope), e.threshold, e.range };
    }
    eq.set (flag (p.eqBypass), es);

    auto mc = toComp (p.comp);
    mc.rmsBlend = p.compDetector; mc.rmsWindowMs = p.compRmsWindow; mc.sidechainHpHz = p.compSidechainHp; mc.link = p.compLink;
    masterComp.set (mc);

    for (int c = 0; c < kMaxChannels; ++c)
    {
        const auto i = (size_t) c;
        sat[i].set (p.satAmount);
        subCut[i].set (FilterType::HighPass, p.subCut, 0.707, 0, fs);
        subShelf[i].set (FilterType::LowShelf, 70.0, 0.7, p.subEnhance * 4.0, fs);
        subLp[i].set (FilterType::LowPass, 180.0, 0.707, 0, fs);
        midExciterHp[i].set (FilterType::HighPass, 500.0, 0.707, 0, fs);
        pickHp1[i].set (FilterType::HighPass, 1800.0, 0.707, 0, fs);
        pickHp2[i].set (FilterType::LowPass, 7000.0, 0.707, 0, fs);
        fizzDet[i].set (p.fizzFreq, 0.8, fs);
        mrHp[i].set (FilterType::HighPass, 32.0, 0.707, 0, fs);
        mrMud[i].set (FilterType::Bell, 300.0, 1.0, -2.5, fs);
        mrBite[i].set (FilterType::Bell, 1500.0, 0.9, 2.0, fs);
        mrAir[i].set (FilterType::LowPass, 9000.0, 0.707, 0, fs);
        sideHp[i].set (p.monoBelow, fs);
    }

    inGain.set (dbToGain (p.inputGain));
    outGain.set (dbToGain (p.outputGain));
    satWet.set (p.satAmount > 0.001f ? 1.0f : 0.0f);
    di.set (p.parallelDi);
    bypassMix.set (flag (p.bypass) ? 1.0f : 0.0f);
    width.set (p.width);
    pickAmt.set (p.pickAttack);
    bandFizz.set (p.fizzAmount);
    limiter.set (flag (p.limiterOn), p.limiterCeiling, p.limiterRelease);
}

void Engine::processBand (int index, const BandParams& p, float* const* buf, int numCh, int n) noexcept
{
    auto& b = bands[(size_t) index];
    b.comp.process (buf, numCh, n);

    std::array<float, kChunk> blend, outG, wetOn;
    for (int i = 0; i < n; ++i)
    {
        blend[(size_t) i] = b.blend.next();
        outG[(size_t) i] = b.distOut.next() * b.calib.next();
        wetOn[(size_t) i] = b.wetOn.next();
    }
    const bool active = flag (p.distOn);
    for (int c = 0; c < numCh; ++c)
    {
        auto& os = b.os[(size_t) c];
        auto& d = b.dist[(size_t) c];
        float* up = os.upsample (buf[c], n);
        const int f = os.factor();
        if (active || wetOn[0] > 0.0f)
            for (int i = 0; i < n * f; ++i)
            {
                const auto k = (size_t) (i / f);
                const float x = up[i];
                const float wet = d.process (x) * outG[k];
                up[i] = x + wetOn[k] * blend[k] * (wet - x);
            }
        os.downsample (buf[c], n);
        for (int i = 0; i < n; ++i)
            buf[c][i] = b.eqHigh[(size_t) c].process (b.eqMid[(size_t) c].process (b.eqLow[(size_t) c].process (buf[c][i])));
    }
}

void Engine::processChunk (float* const* ch, int numCh, int n) noexcept
{
    // Discrete changes (models, routing, oversampling) happen under a short fade.
    if (first)
    {
        cur = next;
        applyTopology (cur);
        update (cur, n);
        for (auto* s : { &inGain, &outGain, &bandFizz, &di, &bypassMix, &ampWet, &includeLow, &satWet, &width, &pickAmt })
            s->snap (0);
        inGain.snap (dbToGain (cur.inputGain)); outGain.snap (dbToGain (cur.outputGain));
        bandFizz.snap (cur.fizzAmount); di.snap (cur.parallelDi); bypassMix.snap (flag (cur.bypass) ? 1.0f : 0.0f);
        ampWet.snap (flag (cur.ampOn) ? 1.0f : 0.0f); includeLow.snap (flag (cur.ampIncludeLow) ? 1.0f : 0.0f);
        satWet.snap (cur.satAmount > 0.001f ? 1.0f : 0.0f); width.snap (cur.width); pickAmt.snap (cur.pickAttack);
        const BandParams* bp[3] = { &cur.low, &cur.mid, &cur.high };
        const bool anySolo = flag (cur.low.solo) || flag (cur.mid.solo) || flag (cur.high.solo);
        for (int i = 0; i < 3; ++i)
        {
            auto& b = bands[(size_t) i];
            const auto& q = *bp[i];
            b.level.snap (! flag (q.mute) && (! anySolo || flag (q.solo)) ? dbToGain (q.level) : 0.0f);
            b.blend.snap (q.blend); b.distOut.snap (dbToGain (q.distOutput));
            b.calib.snap (DistCalibration::get().gain (choice (q.model), q.drive));
            b.wetOn.snap (flag (q.distOn) && ! (i == 0 && flag (cur.lowCleanPreserve)) ? 1.0f : 0.0f);
        }
        first = false;
    }
    else if (topologyDiffers (cur, next) && fadeOut == 0)
    {
        fadeOut = fadeLen;
    }

    EngineParams p = next;
    if (fadeOut > 0)
    {
        // keep the old topology until the fade completes
        p.oversampling = cur.oversampling; p.bandMode = cur.bandMode; p.xoverSlope = cur.xoverSlope; p.ampModel = cur.ampModel;
        p.low.model = cur.low.model; p.mid.model = cur.mid.model; p.high.model = cur.high.model; p.transpose = cur.transpose;
    }
    cur = p;
    update (cur, n);

    auto lowP = ptrs (lowBuf), midP = ptrs (midBuf), highP = ptrs (highBuf), distP = ptrs (distBuf);

    // --- input stage ---
    float inPeak = 0;
    for (int i = 0; i < n; ++i)
    {
        const float g = inGain.next();
        for (int c = 0; c < numCh; ++c)
        {
            rawBypass[(size_t) c][(size_t) i] = ch[c][i];
            ch[c][i] *= g;
            inPeak = std::max (inPeak, std::abs (ch[c][i]));
        }
    }
    inputFifo.push (ch[0], n);
    meters.input.store (std::max (meters.input.load (std::memory_order_relaxed), inPeak), std::memory_order_relaxed);

    gate.process (ch, numCh, n);
    for (int c = 0; c < numCh; ++c) std::copy (ch[c], ch[c] + n, rawDi[(size_t) c].begin());
    if (choice (cur.transpose) != 0) pitch[0].process (ch, numCh, n);
    transient.process (ch, numCh, n);

    // pick-attack side path: transient-only high band, taken before any distortion
    for (int c = 0; c < numCh; ++c)
        for (int i = 0; i < n; ++i)
        {
            const auto k = (size_t) c;
            const float h = pickHp2[k].process (pickHp1[k].process (ch[c][i]));
            const float f = pickFast[k].process (h), s = pickSlow[k].process (h);
            const float onset = std::clamp ((f - s * 1.2f) / (f + 1.0e-6f), 0.0f, 1.0f);
            pickBuf[k][(size_t) i] = h * onset;
        }

    // --- band split ---
    for (int c = 0; c < numCh; ++c)
        for (int i = 0; i < n; ++i)
            xover[(size_t) c].process (ch[c][i], lowP[(size_t) c][i], midP[(size_t) c][i], highP[(size_t) c][i]);

    // --- low band ---
    processBand (0, cur.low, lowP.data(), numCh, n);
    lowTransientShaper.process (lowP.data(), numCh, n);
    for (int c = 0; c < numCh; ++c)
        for (int i = 0; i < n; ++i)
        {
            const auto k = (size_t) c;
            float x = lowP[k][i];
            if (cur.subEnhance > 0.0f)
            {
                // psychoacoustic enhancement: low harmonics of the fundamental plus a shelf
                const float s = subLp[k].process (x);
                const float e = subEnv[k].process (s);
                const float harm = subOctaveLp[k].lp (std::abs (s) - 0.6366f * e);
                x = subShelf[k].process (x) + harm * cur.subEnhance * 0.8f;
            }
            lowP[k][i] = subCut[k].process (x);
        }

    // --- mid band ---
    processBand (1, cur.mid, midP.data(), numCh, n);
    if (cur.midHarmonics > 0.0f)
        for (int c = 0; c < numCh; ++c)
            for (int i = 0; i < n; ++i)
            {
                const float x = midP[(size_t) c][i];
                const float h = std::tanh (x * 3.0f);
                midP[(size_t) c][i] = x + cur.midHarmonics * 0.35f * midExciterHp[(size_t) c].process (h * h);
            }

    // --- high band with dynamic fizz control ---
    processBand (2, cur.high, highP.data(), numCh, n);
    for (int c = 0; c < numCh; ++c)
    {
        const auto k = (size_t) c;
        float lp, bpv, hp, last = 0;
        for (int i = 0; i < n; ++i)
        {
            fizzDet[k].process (highP[k][i], lp, bpv, hp);
            fizzEnv[k].process (hp);
            fizzBroad[k].process (highP[k][i]);
            last = fizzEnv[k].v / (fizzBroad[k].v + 1.0e-5f);
        }
        // cut grows with the share of energy that sits above the fizz frequency; onsets pass
        const float amount = std::clamp ((last - 0.2f) * 2.0f, 0.0f, 1.0f) * cur.fizzAmount;
        const float onsetRelief = 1.0f - std::clamp ((pickFast[k].v - pickSlow[k].v) / (pickFast[k].v + 1.0e-6f), 0.0f, 0.8f);
        fizzShelf[k].set (FilterType::HighShelf, cur.fizzFreq, 0.7, -14.0 * amount * onsetRelief, fs);
        for (int i = 0; i < n; ++i) highP[k][i] = fizzShelf[k].process (highP[k][i]);
    }

    // --- recombine: distorted path (mid + high) and the low path ---
    for (int i = 0; i < n; ++i)
    {
        const float gl = bands[0].level.next(), gm = bands[1].level.next(), gh = bands[2].level.next();
        const float inc = includeLow.next();
        for (int c = 0; c < numCh; ++c)
        {
            const auto k = (size_t) c;
            const float low = lowP[k][i] * gl;
            distP[k][i] = midP[k][i] * gm + highP[k][i] * gh + low * inc;
            lowP[k][i] = lowDelay[k].process (low * (1.0f - inc));
        }
    }

    // --- amplifier ---
    std::array<float, kChunk> wet;
    for (int i = 0; i < n; ++i) wet[(size_t) i] = ampWet.next();
    for (int c = 0; c < numCh; ++c)
    {
        const auto k = (size_t) c;
        std::array<float, kChunk> clean;
        for (int i = 0; i < n; ++i) clean[(size_t) i] = ampBypassDelay[k].process (distP[k][i]);
        float* up = ampOs[k].upsample (distP[k], n);
        if (flag (cur.ampOn) || wet[0] > 0.0f)
            {
            const float level = AmpCalibration::get().gain (choice (cur.ampModel), cur.ampGain);
            for (int i = 0; i < n * ampOs[k].factor(); ++i) up[i] = amp[k].process (up[i]) * level;
        }
        ampOs[k].downsample (distP[k], n);
        for (int i = 0; i < n; ++i) distP[k][i] = clean[(size_t) i] + wet[(size_t) i] * (distP[k][i] - clean[(size_t) i]);
    }

    // --- cabinet (distorted path only), then add the clean low end back ---
    cab.process (distP.data(), numCh, n);
    for (int i = 0; i < n; ++i)
    {
        const float pa = pickAmt.next();
        for (int c = 0; c < numCh; ++c)
        {
            const auto k = (size_t) c;
            ch[c][i] = distP[k][i] + lowP[k][i] + pa * 2.5f * pickDelay[k].process (pickBuf[k][(size_t) i]);
        }
    }

    eq.process (ch, numCh, n);
    masterComp.process (ch, numCh, n);

    // --- final saturation ---
    std::array<float, kChunk> sw;
    for (int i = 0; i < n; ++i) sw[(size_t) i] = satWet.next();
    for (int c = 0; c < numCh; ++c)
    {
        const auto k = (size_t) c;
        float* up = satOs[k].upsample (ch[c], n);
        const int f = satOs[k].factor();
        if (cur.satAmount > 0.001f || sw[0] > 0.0f)
            for (int i = 0; i < n * f; ++i) up[i] += sw[(size_t) (i / f)] * (sat[k].process (up[i]) - up[i]);
        satOs[k].downsample (ch[c], n);
    }

    if (flag (cur.mixReady))
        for (int c = 0; c < numCh; ++c)
        {
            const auto k = (size_t) c;
            for (int i = 0; i < n; ++i) ch[c][i] = mrAir[k].process (mrBite[k].process (mrMud[k].process (mrHp[k].process (ch[c][i]))));
        }

    // --- parallel DI ---
    for (int i = 0; i < n; ++i)
    {
        const float m = di.next();
        for (int c = 0; c < numCh; ++c)
        {
            const float d = diDelay[(size_t) c].process (rawDi[(size_t) c][(size_t) i]);
            ch[c][i] += m * (d - ch[c][i]);
        }
    }

    // --- stereo width: only material above monoBelow is widened ---
    if (numCh == 2)
        for (int i = 0; i < n; ++i)
        {
            const float w = width.next();
            const float mid = 0.5f * (ch[0][i] + ch[1][i]);
            float side = 0.5f * (ch[0][i] - ch[1][i]);
            const float hiMid = sideHp[0].hp (mid);
            const float decor = sideAp[0].lp (hiMid) * 2.0f - hiMid;     // first-order all-pass
            const float hiSide = sideHp[1].hp (side);
            side = hiSide * w + decor * std::max (0.0f, w - 1.0f) * 0.5f;
            ch[0][i] = mid + side;
            ch[1][i] = mid - side;
        }

    for (int i = 0; i < n; ++i)
    {
        const float g = outGain.next();
        for (int c = 0; c < numCh; ++c) ch[c][i] *= g;
    }
    limiter.process (ch, numCh, n);

    // --- bypass, topology fade and meters ---
    float outPeak = 0;
    for (int i = 0; i < n; ++i)
    {
        const float b = bypassMix.next();
        float fade = 1.0f;
        if (fadeOut > 0)
        {
            fade = (float) fadeOut / (float) fadeLen;
            if (--fadeOut == 0) fadeOut = -1;                 // silent until the switch below
        }
        else if (fadeOut < 0) fade = 0.0f;
        else if (fadeIn > 0) fade = std::clamp (1.0f - (float) fadeIn-- / (float) fadeLen, 0.0f, 1.0f);

        for (int c = 0; c < numCh; ++c)
        {
            const float raw = bypassDelay[(size_t) c].process (rawBypass[(size_t) c][(size_t) i]);
            const float y = ch[c][i] * fade;
            ch[c][i] = y + b * (raw - y);
            if (! std::isfinite (ch[c][i])) ch[c][i] = 0.0f;
            outPeak = std::max (outPeak, std::abs (ch[c][i]));
        }
    }
    outputFifo.push (ch[0], n);

    if (fadeOut < 0)
    {
        cur = next;
        applyTopology (cur);
        fadeOut = 0;
        // allow filters and look-ahead to refill before becoming audible
        fadeIn = fadeLen * 4;
    }

    meters.output.store (std::max (meters.output.load (std::memory_order_relaxed), outPeak), std::memory_order_relaxed);
    meters.gateAtt = gate.attenuationDb(); meters.gateOpen = gate.isOpen();
    meters.lowGr = bands[0].comp.gainReductionDb(); meters.midGr = bands[1].comp.gainReductionDb();
    meters.highGr = bands[2].comp.gainReductionDb(); meters.compGr = masterComp.gainReductionDb();
    meters.limGr = limiter.gainReductionDb();
}

void Engine::process (float* const* channels, int numChannels, int numSamples) noexcept
{
    const int numCh = std::clamp (numChannels, 1, kMaxChannels);
    for (int pos = 0; pos < numSamples;)
    {
        const int n = std::min (kChunk, numSamples - pos);
        std::array<float*, kMaxChannels> ch { channels[0] + pos, numCh > 1 ? channels[1] + pos : channels[0] + pos };
        processChunk (ch.data(), numCh, n);
        pos += n;
    }
}
} // namespace sidb
