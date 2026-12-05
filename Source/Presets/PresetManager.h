#pragma once
#include <juce_audio_processors/juce_audio_processors.h>

namespace sidb
{
struct PresetInfo
{
    juce::String name, category;
    juce::File file;               // empty for factory presets
    bool factory = false, favourite = false;
};

/** Factory and user presets. Message thread only. */
class PresetManager
{
public:
    static constexpr int kFormatVersion = 1;
    explicit PresetManager (juce::AudioProcessorValueTreeState&);

    std::function<juce::String (int)> getIrPath;
    std::function<void (int, const juce::String&)> setIrPath;

    /** Per-user folder. Installers and uninstallers never touch it. */
    static juce::File userDirectory();

    std::vector<PresetInfo> list (const juce::String& search = {}, const juce::String& category = {}) const;
    juce::StringArray categories() const;

    juce::Result load (const PresetInfo&);
    juce::Result loadByName (const juce::String&);
    juce::Result save (const juce::String& name, const juce::String& category, bool overwrite);
    juce::Result rename (const PresetInfo&, const juce::String& newName);
    juce::Result remove (const PresetInfo&);
    juce::Result importFile (const juce::File&);
    juce::Result exportTo (const juce::File&) const;
    void step (int delta);
    void toggleFavourite (const PresetInfo&);

    juce::String currentName() const          { return current; }
    void setCurrentName (const juce::String& n) { current = n; }

private:
    std::unique_ptr<juce::XmlElement> capture (const juce::String& name, const juce::String& category) const;
    juce::Result apply (const juce::XmlElement&);
    void setValue (const juce::String& id, float value);
    juce::StringArray favourites() const;
    static juce::File fileFor (const juce::String& name);

    juce::AudioProcessorValueTreeState& state;
    juce::String current { "Init" };
};
} // namespace sidb
