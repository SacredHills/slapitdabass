#pragma once
#include "Amplifiers/Amplifier.h"
#include "Analysis/SampleFifo.h"
#include "Cabinet/CabinetSection.h"
#include "Common/Oversampler.h"
#include "Crossover/Crossover.h"
#include "Distortion/Distortion.h"
#include "Dynamics/TransientShaper.h"
#include "EngineParams.h"
#include "Gate/NoiseGate.h"
#include "Limiter/Limiter.h"
#include "Pitch/PitchShifter.h"
#include "Saturation/FinalSaturation.h"

namespace sidb
{
struct Meters
{
    std::atomic<float> input { 0 }, output { 0 };              // block peak, linear (max-held until read)
    std::atomic<float> gateAtt { 0 }, lowGr { 0 }, midGr { 0 }, highGr { 0 }, compGr { 0 }, limGr { 0 };
    std::atomic<bool> gateOpen { true };
};

/** The complete signal chain. No allocation, locks or file access in process(). */
class Engine
{
public:
    void prepare (double sampleRate, int numChannels);
    void reset() noexcept;

    /** Set parameters for the following process() calls (audio thread). */
    void setParams (const EngineParams& p) noexcept { next = p; }
    void process (float* const* channels, int numChannels, int numSamples) noexcept;

    /** Latency in samples that the given settings produce. Safe from any thread. */
    int latencyFor (const EngineParams& p) const noexcept;
    double sampleRate() const noexcept { return fs; }

    CabinetSection& cabinet() noexcept { return cab; }
    Meters meters;
    SampleFifo inputFifo, outputFifo;
    float eqDynamicGain (int band) const noexcept { return eq.dynamicGainDb (band); }

private:
    void processChunk (float* const* ch, int numCh, int n) noexcept;
    void applyTopology (const EngineParams& p) noexcept;
    void update (const EngineParams& p, int n) noexcept;
    bool topologyDiffers (const EngineParams& a, const EngineParams& b) const noexcept;

    struct BandState
    {
        std::array<Distortion, kMaxChannels> dist;
        std::array<Oversampler, kMaxChannels> os;
        std::array<Biquad, kMaxChannels> eqLow, eqMid, eqHigh;
        Compressor comp;
        Smoothed level, blend, distOut, calib, wetOn;
    };
    void processBand (int index, const BandParams& p, float* const* buf, int numCh, int n) noexcept;

    using Buffer = std::array<std::array<float, kChunk>, kMaxChannels>;
    static std::array<float*, kMaxChannels> ptrs (Buffer& b) noexcept { return { b[0].data(), b[1].data() }; }

    double fs = 48000;
    EngineParams next, cur;
    bool first = true;
    int fadeOut = 0, fadeIn = 0, fadeLen = 1, stages = 2;

    NoiseGate gate;
    std::array<PitchShifter, 1> pitch;
    TransientShaper transient, lowTransientShaper;
    std::array<Crossover, kMaxChannels> xover;
    std::array<BandState, 3> bands;
    std::array<Amplifier, kMaxChannels> amp;
    std::array<Oversampler, kMaxChannels> ampOs, satOs;
    std::array<FinalSaturation, kMaxChannels> sat;
    CabinetSection cab;
    Equalizer eq;
    Compressor masterComp;
    Limiter limiter;

    std::array<Biquad, kMaxChannels> subCut, subShelf, subLp, midExciterHp, pickHp1, pickHp2, mrHp, mrMud, mrBite, mrAir;
    std::array<Biquad, kMaxChannels> fizzShelf;
    std::array<Svf, kMaxChannels> fizzDet;
    std::array<Envelope, kMaxChannels> fizzEnv, fizzBroad, subEnv, pickFast, pickSlow;
    std::array<OnePole, kMaxChannels> subOctaveLp, sideHp, sideAp;

    std::array<Delay, kMaxChannels> lowDelay, diDelay, bypassDelay, pickDelay, ampBypassDelay;

    Smoothed inGain, outGain, bandFizz, di, bypassMix, ampWet, includeLow, satWet, width, pickAmt;
    Buffer lowBuf {}, midBuf {}, highBuf {}, distBuf {}, rawDi {}, rawBypass {}, pickBuf {};
};
} // namespace sidb
