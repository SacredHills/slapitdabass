#pragma once
#include "../Theme/Theme.h"

namespace sidb::ui
{
/** Vertical peak meter, -60..+3 dBFS, with peak hold. */
class LevelMeter final : public juce::Component
{
public:
    void push (float linearPeak)
    {
        const float db = juce::Decibels::gainToDecibels (linearPeak, -90.0f);
        level = std::max (db, level - 2.0f);
        if (db >= hold) { hold = db; age = 0; } else if (++age > 45) hold -= 1.0f;
        repaint();
    }
    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        auto text = r.removeFromBottom (14);
        g.setColour (colour::well);
        g.fillRect (r);
        auto y = [&] (float db) { return r.getBottom() - r.getHeight() * juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 63.0f); };
        g.setColour (level > -1.0f ? colour::high : level > -9.0f ? colour::mid : colour::ok);
        g.fillRect (r.withTop (y (level)).reduced (2.0f, 0.0f));
        g.setColour (colour::text);
        g.fillRect (r.getX() + 2, y (hold), r.getWidth() - 4, 1.5f);
        g.setColour (colour::panelEdge);
        for (float db : { 0.0f, -6.0f, -12.0f, -24.0f, -48.0f }) g.fillRect (r.getX(), y (db), 4.0f, 1.0f);
        g.setColour (colour::dim);
        g.setFont (font (10.5f));
        g.drawText (hold > -60 ? juce::String (hold, 1) : "-inf", text, juce::Justification::centred);
    }
private:
    float level = -90, hold = -90;
    int age = 0;
};

/** Vertical gain-reduction meter for a main-screen module: fills downward, 0..18 dB. */
class CompressionMeter final : public juce::Component, public juce::SettableTooltipClient
{
public:
    CompressionMeter() { setTooltip ("Gain reduction: how many dB the compressor is turning the signal down right now."); }
    void push (float db, bool on)
    {
        value = on ? std::max (db, value - 0.8f) : 0.0f;   // fast rise, readable fall
        active = on;
        repaint();
    }
    float reduction() const { return value; }
    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        g.setFont (font (10.5f, true));
        g.setColour (colour::dim);
        g.drawText ("GR", r.removeFromTop (14.0f), juce::Justification::centred);
        const auto text = r.removeFromBottom (15.0f);
        auto bar = r.withSizeKeepingCentre (14.0f, r.getHeight() - 2.0f);
        g.setColour (colour::well);
        g.fillRect (bar);
        g.setColour (colour::mid);
        g.fillRect (bar.withHeight (bar.getHeight() * juce::jlimit (0.0f, 1.0f, value / 18.0f)));
        g.setColour (colour::panelEdge);
        for (float db : { 3.0f, 6.0f, 9.0f, 12.0f, 15.0f }) g.fillRect (bar.getX() - 4.0f, bar.getY() + bar.getHeight() * db / 18.0f, 4.0f, 1.0f);
        g.setColour (colour::text);
        g.drawText (! active ? juce::String ("off") : value < 0.05f ? juce::String ("0 dB") : "-" + juce::String (value, 1), text, juce::Justification::centred);
    }
private:
    float value = 0;
    bool active = false;
};

/** Horizontal gain-reduction bar, 0..24 dB. */
class ReductionMeter final : public juce::Component
{
public:
    explicit ReductionMeter (juce::String n) : name (std::move (n)) {}
    void push (float db) { if (std::abs (db - value) > 0.05f) { value = db; repaint(); } }
    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds();
        g.setFont (font (10.5f));
        g.setColour (colour::dim);
        g.drawText (name, r.removeFromLeft (46), juce::Justification::centredLeft);
        g.drawText (juce::String (value, 1) + " dB", r.removeFromRight (44), juce::Justification::centredRight);
        auto bar = r.reduced (2, 4).toFloat();
        g.setColour (colour::well);
        g.fillRect (bar);
        g.setColour (colour::mid);
        g.fillRect (bar.removeFromRight (bar.getWidth() * juce::jlimit (0.0f, 1.0f, value / 24.0f)));
    }
private:
    juce::String name;
    float value = 0;
};
} // namespace sidb::ui
