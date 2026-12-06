#include "PluginProcessor.h"
#include "../PluginEditor/PluginEditor.h"
#include <juce_audio_formats/juce_audio_formats.h>

namespace sidb
{
juce::AudioProcessorValueTreeState::ParameterLayout PluginProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    for (const auto& s : parameterSpecs())
    {
        const juce::ParameterID id { s.id, 1 };
        const juce::String name (s.name);
        if (s.kind == ParamKind::Bool)
            layout.add (std::make_unique<juce::AudioParameterBool> (id, name, s.def > 0.5f));
        else if (s.kind == ParamKind::Choice)
        {
            juce::StringArray choices;
            for (const auto& c : s.choices) choices.add (c);
            layout.add (std::make_unique<juce::AudioParameterChoice> (id, name, choices, (int) s.def));
        }
        else
        {
            juce::NormalisableRange<float> range (s.min, s.max, s.id == "transpose" ? 1.0f : 0.0f);
            if (s.centre != 0.0f) range.setSkewForCentre (s.centre);
            const juce::String unit (s.unit);
            auto text = [unit] (float v, int)
            {
                const int decimals = std::abs (v) >= 100.0f ? 0 : std::abs (v) >= 10.0f ? 1 : 2;
                return juce::String (v, decimals) + (unit.isEmpty() ? "" : " " + unit);
            };
            layout.add (std::make_unique<juce::AudioParameterFloat> (id, name, range, s.def,
                        juce::AudioParameterFloatAttributes().withLabel (unit).withStringFromValueFunction (text)
                            .withValueFromStringFunction ([] (const juce::String& t) { return t.getFloatValue(); })));
        }
    }
    return layout;
}

PluginProcessor::PluginProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, &undo, "PARAMETERS", createLayout()),
      presets (apvts)
{
    for (const auto& s : parameterSpecs()) raw.push_back (apvts.getRawParameterValue (s.id));
    presets.getIrPath = [this] (int slot) { return userIrFile (slot).getFullPathName(); };
    presets.setIrPath = [this] (int slot, const juce::String& path)
    {
        apvts.state.setProperty (slot == 0 ? "irPathA" : "irPathB", path, &undo);
        syncCabinets (true);
    };
    ab[0] = ab[1] = snapshot();
    startTimerHz (20);
}

PluginProcessor::~PluginProcessor()
{
    stopTimer();
    cancelPendingUpdate();
}

EngineParams PluginProcessor::currentParams() const noexcept
{
    EngineParams p;
    const auto& specs = parameterSpecs();
    for (size_t i = 0; i < specs.size(); ++i) specs[i].ref (p) = raw[i]->load (std::memory_order_relaxed);
    return p;
}

void PluginProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    const juce::ScopedLock sl (irLock);
    dsp->prepare (sampleRate, getTotalNumOutputChannels());
    load.reset (sampleRate, samplesPerBlock);
    prepared = true;
    syncCabinets (true);
    const auto p = currentParams();
    dsp->setParams (p);
    wantedLatency = dsp->latencyFor (p);
    setLatencySamples (wantedLatency);
}

void PluginProcessor::reset() { dsp->reset(); }

bool PluginProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto in = l.getMainInputChannelSet(), out = l.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo()) return false;
    return in == out || (in == juce::AudioChannelSet::mono() && out == juce::AudioChannelSet::stereo());
}

void PluginProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    juce::AudioProcessLoadMeasurer::ScopedTimer timer (load, buffer.getNumSamples());
    const int numIn = getTotalNumInputChannels(), numOut = getTotalNumOutputChannels();
    if (buffer.getNumSamples() == 0 || numOut == 0) return;
    if (numIn == 1 && numOut > 1) buffer.copyFrom (1, 0, buffer, 0, 0, buffer.getNumSamples());

    const auto p = currentParams();
    dsp->setParams (p);
    dsp->process (buffer.getArrayOfWritePointers(), std::min (numOut, buffer.getNumChannels()), buffer.getNumSamples());

    const int latency = dsp->latencyFor (p);
    if (latency != wantedLatency.load())
    {
        wantedLatency = latency;
        triggerAsyncUpdate();
    }
}

void PluginProcessor::processBlockBypassed (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    auto p = currentParams();
    p.bypass = 1;                         // delayed dry signal, so host latency stays correct
    dsp->setParams (p);
    if (getTotalNumInputChannels() == 1 && getTotalNumOutputChannels() > 1) buffer.copyFrom (1, 0, buffer, 0, 0, buffer.getNumSamples());
    if (buffer.getNumSamples() > 0)
        dsp->process (buffer.getArrayOfWritePointers(), std::min (getTotalNumOutputChannels(), buffer.getNumChannels()), buffer.getNumSamples());
}

void PluginProcessor::handleAsyncUpdate() { setLatencySamples (wantedLatency); }

void PluginProcessor::timerCallback()
{
    syncCabinets();
    const juce::ScopedLock sl (irLock);
    dsp->cabinet().collectGarbage();
}

juce::File PluginProcessor::userIrFile (int slot) const
{
    const auto path = apvts.state.getProperty (slot == 0 ? "irPathA" : "irPathB").toString();
    return path.isEmpty() ? juce::File() : juce::File (path);
}

static juce::Result readIrFile (const juce::File& file, double targetRate, ImpulseResponse& ir)
{
    juce::WavAudioFormat wav;
    auto stream = file.createInputStream();
    if (stream == nullptr) return juce::Result::fail ("Cannot open " + file.getFileName());
    std::unique_ptr<juce::AudioFormatReader> reader (wav.createReaderFor (stream.release(), true));
    if (reader == nullptr) return juce::Result::fail (file.getFileName() + " is not a readable WAV file");
    if (reader->numChannels < 1 || reader->sampleRate < 8000 || reader->lengthInSamples < 1)
        return juce::Result::fail (file.getFileName() + " has no usable audio");

    const int length = (int) std::min<juce::int64> (reader->lengthInSamples, (juce::int64) (kMaxIrSeconds * reader->sampleRate));
    const bool stereo = reader->numChannels > 1;
    juce::AudioBuffer<float> buf (stereo ? 2 : 1, length);
    buf.clear();
    reader->read (&buf, 0, length, 0, true, stereo);

    auto convert = [&] (int channel)
    {
        std::vector<float> v (buf.getReadPointer (channel), buf.getReadPointer (channel) + length);
        for (auto& s : v) if (! std::isfinite (s)) s = 0;
        const int fade = std::min (length / 8, 512);
        if (reader->lengthInSamples > length)
            for (int i = 0; i < fade; ++i) v[(size_t) (length - 1 - i)] *= (float) i / (float) fade;
        return resampleIr (v, reader->sampleRate, targetRate);
    };
    ir = {};
    ir.sampleRate = targetRate;
    ir.userSupplied = true;
    ir.left = convert (0);
    if (stereo) ir.right = convert (1);
    trimIr (ir);
    normaliseIr (ir);
    return juce::Result::ok();
}

juce::Result PluginProcessor::setUserIr (int slot, const juce::File& file)
{
    if (file != juce::File())
    {
        ImpulseResponse test;
        const auto r = readIrFile (file, 48000.0, test);
        if (r.failed()) return r;
    }
    apvts.state.setProperty (slot == 0 ? "irPathA" : "irPathB", file == juce::File() ? juce::String() : file.getFullPathName(), &undo);
    syncCabinets (true);
    return juce::Result::ok();
}

void PluginProcessor::syncCabinets (bool force)
{
    const juce::ScopedLock sl (irLock);
    if (! prepared) return;
    const double rate = dsp->sampleRate();
    for (int slot = 0; slot < 2; ++slot)
    {
        const int factory = juce::roundToInt (apvts.getRawParameterValue (slot == 0 ? "cab_a_ir" : "cab_b_ir")->load());
        const auto file = userIrFile (slot);
        const auto key = file.getFullPathName() + "|" + juce::String (factory) + "|" + juce::String (rate);
        if (! force && key == loadedKey[(size_t) slot]) continue;
        loadedKey[(size_t) slot] = key;

        ImpulseResponse ir;
        missing[(size_t) slot] = false;
        if (file == juce::File() || readIrFile (file, rate, ir).failed())
        {
            missing[(size_t) slot] = file != juce::File();      // keep the path so it can be relinked
            ir = makeFactoryIr (factory, rate);
        }
        dsp->cabinet().load (slot, ir);
        irs[(size_t) slot] = std::move (ir);
    }
}

std::map<juce::String, float> PluginProcessor::snapshot() const
{
    std::map<juce::String, float> m;
    const auto& specs = parameterSpecs();
    for (size_t i = 0; i < specs.size(); ++i) m[specs[i].id] = raw[i]->load();
    return m;
}

void PluginProcessor::restore (const std::map<juce::String, float>& values)
{
    for (const auto& [id, v] : values)
        if (id != "bypass")
            if (auto* p = apvts.getParameter (id))
            {
                const float n = p->convertTo0to1 (v);
                if (std::abs (n - p->getValue()) > 1.0e-6f) p->setValueNotifyingHost (n);
            }
}

void PluginProcessor::selectSlot (int slot)
{
    if (slot == slotIndex) return;
    ab[(size_t) slotIndex] = snapshot();
    slotIndex = slot;
    restore (ab[(size_t) slot]);
}

void PluginProcessor::copyToOtherSlot() { ab[(size_t) (1 - slotIndex)] = snapshot(); }

void PluginProcessor::morph (float amount)
{
    std::map<juce::String, float> m;
    for (const auto& s : parameterSpecs())
    {
        const float a = ab[0][s.id], b = ab[1][s.id];
        m[s.id] = s.kind == ParamKind::Float ? a + amount * (b - a) : (amount < 0.5f ? a : b);
    }
    restore (m);
}

void PluginProcessor::getStateInformation (juce::MemoryBlock& data)
{
    auto state = apvts.copyState();
    state.setProperty ("pluginVersion", SIDB_VERSION, nullptr);
    state.setProperty ("presetName", presets.currentName(), nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, data);
}

void PluginProcessor::setStateInformation (const void* data, int size)
{
    auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return;
    // Parameters absent from older projects take their defaults.
    for (const auto& s : parameterSpecs())
        if (auto* p = apvts.getParameter (s.id)) p->setValueNotifyingHost (p->getDefaultValue());
    apvts.replaceState (juce::ValueTree::fromXml (*xml));
    presets.setCurrentName (apvts.state.getProperty ("presetName", "Init").toString());
    undo.clearUndoHistory();
    syncCabinets (true);
    ab[0] = ab[1] = snapshot();
    slotIndex = 0;
}

juce::AudioProcessorEditor* PluginProcessor::createEditor() { return new PluginEditor (*this); }
} // namespace sidb

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new sidb::PluginProcessor(); }
