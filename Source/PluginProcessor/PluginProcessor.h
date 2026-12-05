#pragma once
#include "../DSP/Engine.h"
#include "../Parameters/ParameterSpec.h"
#include "../Presets/PresetManager.h"
#include <juce_audio_utils/juce_audio_utils.h>
#include <atomic>
#include <map>
#include <memory>

namespace sidb
{
class PluginProcessor final : public juce::AudioProcessor,
                              private juce::AsyncUpdater,
                              private juce::Timer
{
public:
    PluginProcessor();
    ~PluginProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    void reset() override;
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlockBypassed (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;
    using juce::AudioProcessor::processBlockBypassed;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override                  { return true; }
    const juce::String getName() const override      { return "Slap It Da Bass"; }
    bool acceptsMidi() const override                { return false; }
    bool producesMidi() const override               { return false; }
    double getTailLengthSeconds() const override     { return 0.6; }
    int getNumPrograms() override                    { return 1; }
    int getCurrentProgram() override                 { return 0; }
    void setCurrentProgram (int) override            {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    juce::AudioProcessorParameter* getBypassParameter() const override { return apvts.getParameter ("bypass"); }
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::UndoManager undo;
    juce::AudioProcessorValueTreeState apvts;
    PresetManager presets;

    Engine& engine() noexcept { return *dsp; }
    float cpuLoad() const { return (float) load.getLoadAsProportion(); }
    EngineParams currentParams() const noexcept;

    // --- cabinet IR selection (message thread) ---
    /** Empty file = use the factory cabinet chosen by the cab_x_ir parameter. */
    juce::Result setUserIr (int slot, const juce::File&);
    juce::File userIrFile (int slot) const;
    bool userIrMissing (int slot) const noexcept { return missing[(size_t) slot]; }
    const ImpulseResponse& loadedIr (int slot) const noexcept { return irs[(size_t) slot]; }
    /** Loads whatever the current parameters / state ask for, if it changed. */
    void syncCabinets (bool force = false);

    // --- A/B comparison and morphing (message thread) ---
    int activeSlot() const noexcept { return slotIndex; }
    void selectSlot (int);
    void copyToOtherSlot();
    /** 0 = slot A, 1 = slot B. Continuous parameters interpolate, switches flip at the middle. */
    void morph (float amount);

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void handleAsyncUpdate() override;
    void timerCallback() override;
    std::map<juce::String, float> snapshot() const;
    void restore (const std::map<juce::String, float>&);

    std::unique_ptr<Engine> dsp = std::make_unique<Engine>();
    std::vector<std::atomic<float>*> raw;
    juce::AudioProcessLoadMeasurer load;
    std::atomic<int> wantedLatency { 0 };
    std::array<ImpulseResponse, 2> irs;
    std::array<juce::String, 2> loadedKey;
    std::array<bool, 2> missing {};
    std::array<std::map<juce::String, float>, 2> ab;
    int slotIndex = 0;
    bool prepared = false;
    juce::CriticalSection irLock;      // never taken on the audio thread

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PluginProcessor)
};
} // namespace sidb
