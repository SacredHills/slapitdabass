#pragma once
#include "../Theme/Theme.h"
#include "../../Parameters/ParameterSpec.h"
#include <juce_audio_processors/juce_audio_processors.h>

namespace sidb::ui
{
inline const ParamSpec* findSpec (const juce::String& id)
{
    for (const auto& s : parameterSpecs()) if (id == juce::String (s.id)) return &s;
    return nullptr;
}

inline juce::String tooltipFor (const ParamSpec& s)
{
    const juce::String id (s.id);
    static const std::pair<const char*, const char*> tips[] = {
        { "in_gain", "Input trim. Aim for peaks around -12 to -6 dBFS." },
        { "gate_thresh", "Level below which the gate closes." }, { "gate_hyst", "Gap between open and close levels; prevents chatter." },
        { "oversampling", "Higher settings reduce aliasing but use more CPU and add latency." },
        { "band_mode", "Free bands (independent low, mid and high filters), linked three-band or two-band crossovers, or full band." }, { "low_preserve", "Keeps the low band free of saturation." },
        { "sub_cut", "High-pass on the low band to save headroom." }, { "pick_attack", "Adds pick transients taken before distortion." },
        { "fizz_amount", "Dynamically tames harsh distortion highs while letting attacks through." },
        { "amp_low", "Sends the low band through the amp and cabinet too." }, { "parallel_di", "Blends the unprocessed DI back in, time-aligned." },
        { "mix_ready", "Fixed EQ that makes room in a dense mix. It does not replace mixing." },
        { "width", "Widens only content above Mono Below. 100% = unchanged." },
        { "cab_a_pan", "Pans mic A (stereo only)." }, { "cab_b_pan", "Pans mic B (stereo only)." } };
    if (id.endsWith ("_slope") && id.startsWith ("eq")) return "Steepness of a high-pass or low-pass band.";
    for (const auto& [key, text] : tips) if (id == key) return text;
    return juce::String (s.name) + (s.unit.empty() ? "" : " (" + juce::String (s.unit) + ")") + ". Double-click to reset, right-click to type a value.";
}

/** Rotary knob with caption, value box, double-click reset and right-click text entry. */
class Knob final : public juce::Component
{
public:
    Knob (juce::AudioProcessorValueTreeState& state, const juce::String& id, const juce::String& caption, juce::Colour tint = colour::accent)
    {
        const auto* spec = findSpec (id);
        jassert (spec != nullptr);
        setComponentID (id);
        slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 72, 15);
        slider.setColour (juce::Slider::trackColourId, tint);
        addAndMakeVisible (slider);
        label.setText (caption, juce::dontSendNotification);
        label.setJustificationType (juce::Justification::centred);
        label.setFont (font (11.5f));
        label.setColour (juce::Label::textColourId, colour::dim);
        label.setInterceptsMouseClicks (false, false);
        addAndMakeVisible (label);
        attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (state, id, slider);
        slider.setDoubleClickReturnValue (true, spec->def);
        slider.setTooltip (tooltipFor (*spec));
        slider.setPopupMenuEnabled (false);
        slider.addMouseListener (this, false);
        slider.setTitle (spec->name);
    }
    void mouseDown (const juce::MouseEvent& e) override { if (e.mods.isPopupMenu()) slider.showTextBox(); }
    void resized() override
    {
        auto r = getLocalBounds();
        label.setBounds (r.removeFromTop (14));
        slider.setBounds (r);
    }
    juce::Slider slider;
private:
    juce::Label label;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};

class Toggle final : public juce::TextButton
{
public:
    Toggle (juce::AudioProcessorValueTreeState& state, const juce::String& id, const juce::String& caption)
        : juce::TextButton (caption), attachment (state, id, *this)
    {
        setComponentID (id);
        setClickingTogglesState (true);
        if (const auto* spec = findSpec (id)) setTooltip (tooltipFor (*spec));
    }
private:
    juce::AudioProcessorValueTreeState::ButtonAttachment attachment;
};

class Choice final : public juce::Component
{
public:
    Choice (juce::AudioProcessorValueTreeState& state, const juce::String& id, const juce::String& caption)
    {
        const auto* spec = findSpec (id);
        jassert (spec != nullptr);
        setComponentID (id);
        for (int i = 0; i < (int) spec->choices.size(); ++i) box.addItem (spec->choices[(size_t) i], i + 1);
        box.setTooltip (tooltipFor (*spec));
        addAndMakeVisible (box);
        label.setText (caption, juce::dontSendNotification);
        label.setFont (font (11.5f));
        label.setColour (juce::Label::textColourId, colour::dim);
        addAndMakeVisible (label);
        attachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (state, id, box);
    }
    void resized() override
    {
        auto r = getLocalBounds();
        if (label.getText().isNotEmpty()) label.setBounds (r.removeFromTop (14));
        box.setBounds (r.removeFromTop (std::min (24, r.getHeight())));
    }
    juce::ComboBox box;
private:
    juce::Label label;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> attachment;
};
/** A compact drag-to-change value field, for settings that do not need a knob. */
class NumberBox final : public juce::Component
{
public:
    NumberBox (juce::AudioProcessorValueTreeState& state, const juce::String& id, const juce::String& caption)
    {
        const auto* spec = findSpec (id);
        jassert (spec != nullptr);
        setComponentID (id);
        slider.setSliderStyle (juce::Slider::LinearBar);
        slider.setColour (juce::Slider::trackColourId, colour::panelEdge);
        addAndMakeVisible (slider);
        label.setText (caption, juce::dontSendNotification);
        label.setFont (font (11.5f));
        label.setJustificationType (juce::Justification::centredRight);
        label.setColour (juce::Label::textColourId, colour::dim);
        addAndMakeVisible (label);
        attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (state, id, slider);
        slider.setDoubleClickReturnValue (true, spec->def);
        slider.setTooltip (tooltipFor (*spec));
    }
    void resized() override
    {
        auto r = getLocalBounds();
        label.setBounds (r.removeFromLeft (getWidth() * 2 / 5));
        slider.setBounds (r);
    }
    juce::Slider slider;
private:
    juce::Label label;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};

/** A choice parameter shown as a row of buttons. */
class ChoiceButtons final : public juce::Component
{
public:
    ChoiceButtons (juce::AudioProcessorValueTreeState& state, const juce::String& id)
        : attachment (*state.getParameter (id), [this] (float v) { show (juce::roundToInt (v)); })
    {
        const auto* spec = findSpec (id);
        jassert (spec != nullptr);
        setComponentID (id);
        for (int i = 0; i < (int) spec->choices.size(); ++i)
        {
            auto* b = buttons.add (new juce::TextButton (spec->choices[(size_t) i]));
            b->onClick = [this, i] { attachment.setValueAsCompleteGesture ((float) i); };
            addAndMakeVisible (b);
        }
        attachment.sendInitialUpdate();
    }
    void resized() override
    {
        auto r = getLocalBounds();
        for (int i = 0; i < buttons.size(); ++i)
            buttons[i]->setBounds (r.removeFromLeft (r.getWidth() / (buttons.size() - i)).reduced (3, 0));
    }
private:
    void show (int index) { for (int i = 0; i < buttons.size(); ++i) buttons[i]->setToggleState (i == index, juce::dontSendNotification); }
    juce::OwnedArray<juce::TextButton> buttons;
    juce::ParameterAttachment attachment;
};
} // namespace sidb::ui
