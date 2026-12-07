#pragma once
#include "Compression/Compressor.h"
#include "Equalizer/Equalizer.h"

namespace sidb
{
/** Everything the engine needs, as plain floats so the parameter table can address any field.
    Booleans are > 0.5, choices are the index. */
struct CompParams
{
    float on = 0, threshold = -18, ratio = 4, attack = 10, release = 120, knee = 6, makeup = 0, mix = 1;
};

struct BandParams
{
    float distOn = 1, model = 0, drive = 0.3f, character = 0.5f, bias = 0, tone = 0.7f, blend = 1, distOutput = 0;
    float eqLow = 0, eqMid = 0, eqHigh = 0, level = 0, solo = 0, mute = 0;
    CompParams comp;
};

struct EqParams
{
    float on = 0, type = 0, freq = 1000, gain = 0, q = 0.9f, dynamic = 0, threshold = -24, range = -6, slope = 0;
};

struct CabSlotParams { float ir = 0, level = 0, mic = 0, position = 0.3f, distance = 0.2f, pan = 0, phase = 0; };

struct EngineParams
{
    // global
    float inputGain = 0, outputGain = 0, bypass = 0, oversampling = 2;   // 0 off, 1..4 = 2x..16x
    // gate
    float gateOn = 0, gateThreshold = -55, gateAttack = 0.5f, gateHold = 40, gateRelease = 120, gateRange = 60, gateHysteresis = 6;
    // pitch
    float transpose = 0;
    // transient shaper
    float transAttack = 0, transSustain = 0, transSensitivity = 0.5f, transOutput = 0;
    // crossover
    float bandMode = 3, xoverLow = 220, xoverHigh = 1400, xoverSlope = 0, midCentre = 500;
    BandParams low, mid, high;
    // low-end engine
    float lowCleanPreserve = 0, subCut = 28, subEnhance = 0, lowTransient = 0;
    // mid / high extras
    float midHarmonics = 0, fizzAmount = 0.3f, fizzFreq = 4500, pickAttack = 0;
    // amplifier
    float ampOn = 1, ampModel = 0, ampGain = 0.45f, ampBass = 0.5f, ampMid = 0.5f, ampTreble = 0.5f,
          ampPresence = 0.5f, ampMaster = 0.5f, ampCharacter = 0.5f, ampIncludeLow = 0;
    // cabinet
    float cabOn = 1, cabBlend = 0, cabLowCut = 30, cabHighCut = 10000, cabOutput = 0;
    CabSlotParams cabA, cabB { 1, 0, 0, 0.3f, 0.2f, 0, 0 };
    // eq
    float eqBypass = 0;
    std::array<EqParams, kEqBands> eq;
    // dynamics (master compressor)
    CompParams comp;
    float compDetector = 0.5f, compRmsWindow = 10, compSidechainHp = 40, compLink = 1;
    // output stage
    float satAmount = 0, mixReady = 0, parallelDi = 0, width = 1, monoBelow = 180;
    float limiterOn = 1, limiterCeiling = -0.3f, limiterRelease = 80;

    EngineParams()
    {
        static constexpr float f[kEqBands] = { 40, 90, 200, 450, 900, 2000, 4500, 9000 };
        for (int i = 0; i < kEqBands; ++i) eq[(size_t) i].freq = f[i];
        eq[0].type = (float) FilterType::HighPass;
        eq[1].type = (float) FilterType::LowShelf;
        eq[6].type = (float) FilterType::HighShelf;
        eq[7].type = (float) FilterType::LowPass;
        low.model = 3; low.drive = 0.12f; low.tone = 0.6f; low.blend = 0.5f;
        low.comp = { 1, -24, 4, 15, 140, 6, 4, 1 };
        mid.model = 0; mid.drive = 0.35f;
        high.model = 2; high.drive = 0.45f; high.tone = 0.8f; high.level = -3;
    }
};
} // namespace sidb
