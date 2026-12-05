#pragma once
#include "../../PluginProcessor/PluginProcessor.h"
#include "../Controls/Controls.h"

namespace sidb::ui
{
/** One virtual microphone in front of a speaker. Drag it: sideways = cone position,
    downwards = distance. Original artwork. */
class MicStage final : public juce::Component, public juce::SettableTooltipClient
{
public:
    MicStage (PluginProcessor& p, int slotIndex) : proc (p), slot (slotIndex), prefix (slotIndex == 0 ? "cab_a_" : "cab_b_")
    {
        setTooltip ("Drag the mic: sideways moves from cone centre to edge, downwards moves it away. Double-click resets.");
    }

    void paint (juce::Graphics& g) override
    {
        const auto tint = slot == 0 ? colour::low : colour::mid;
        g.setColour (colour::well);
        g.fillRoundedRectangle (getLocalBounds().toFloat(), 4.0f);
        const bool user = proc.userIrFile (slot) != juce::File();

        // the cabinet, showing how many drivers it has
        static constexpr int drivers[] = { 4, 8, 1, 2, 6, 0 };
        const int count = drivers[juce::jlimit (0, 5, juce::roundToInt (value ("ir")))];
        auto cab = juce::Rectangle<float> (12.0f, 28.0f, 84.0f, count >= 6 ? 150.0f : 96.0f);
        g.setColour (juce::Colour (0xff25272c));
        g.fillRoundedRectangle (cab, 5.0f);
        g.setColour (colour::panelEdge);
        g.drawRoundedRectangle (cab, 5.0f, 1.5f);
        const int cols = count <= 2 ? 1 : 2, rows = count > 0 ? (count + cols - 1) / cols : 0;
        for (int i = 0; i < count; ++i)
        {
            const auto inner = cab.reduced (6.0f);
            const float w = inner.getWidth() / (float) cols, h = inner.getHeight() / (float) rows, d = std::min (w, h) - 4.0f;
            const juce::Point<float> c (inner.getX() + w * ((float) (i % cols) + 0.5f), inner.getY() + h * ((float) (i / cols) + 0.5f));
            g.setColour (juce::Colour (0xff101113));
            g.fillEllipse (juce::Rectangle<float> (d, d).withCentre (c));
            g.setColour (i == 0 ? tint : colour::panelEdge);
            g.drawEllipse (juce::Rectangle<float> (d, d).withCentre (c), 1.5f);
        }
        g.setColour (colour::dim);
        g.setFont (font (11.0f));
        g.drawText (count > 0 ? factoryIrName (juce::roundToInt (value ("ir"))) : "Direct (no cab)", 6, (int) cab.getBottom() + 4, 100, 14, juce::Justification::centred);

        // the close-up speaker
        const auto c = centre();
        const float r = radius();
        const float rings[] = { 1.0f, 0.9f, 0.72f, 0.54f, 0.36f, 0.2f };
        for (float k : rings)
        {
            g.setColour (juce::Colour (0xff17181b).brighter ((1.0f - k) * 0.35f));
            g.fillEllipse (juce::Rectangle<float> (2 * r * k, 2 * r * k).withCentre (c));
            g.setColour (colour::panelEdge);
            g.drawEllipse (juce::Rectangle<float> (2 * r * k, 2 * r * k).withCentre (c), 1.0f);
        }

        g.setFont (font (11.0f, true));
        g.setColour (tint);
        g.drawText (slot == 0 ? "MIC A" : "MIC B", 10, 6, 60, 16, juce::Justification::centredLeft);
        if (user)
        {
            g.setColour (colour::text);
            g.drawFittedText ("Custom IR loaded:\nmic placement is part of the file", getLocalBounds().reduced (20), juce::Justification::centredBottom, 2);
            return;
        }
        g.setFont (font (10.5f));
        g.setColour (colour::dim);
        g.drawText ("centre", juce::Rectangle<float> (c.x - 30, c.y - 20, 60, 12), juce::Justification::centred);
        g.drawText ("edge", juce::Rectangle<float> (c.x + r - 36, c.y - 20, 40, 12), juce::Justification::centred);

        const auto m = micPoint();
        const float size = 1.0f - 0.3f * value ("dist");
        g.setColour (tint.withAlpha (0.35f));
        g.drawLine (c.x, c.y, m.x, m.y, 1.0f);
        juce::Path mic;
        mic.addRoundedRectangle (-9.0f, -9.0f, 18.0f, 18.0f, 9.0f);
        mic.addRoundedRectangle (-5.0f, 7.0f, 10.0f, 24.0f, 3.0f);
        mic.applyTransform (juce::AffineTransform::scale (size).rotated (-0.5f).translated (m.x, m.y));
        g.setColour (tint);
        g.fillPath (mic);
        g.setColour (colour::text);
        g.strokePath (mic, juce::PathStrokeType (1.2f));
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (proc.userIrFile (slot) != juce::File()) return;
        dragging = true;
        for (auto* s : { "pos", "dist" }) param (s).beginChangeGesture();
        mouseDrag (e);
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (! dragging) return;
        set ("pos", std::abs (e.position.x - centre().x) / radius());
        set ("dist", (e.position.y - centre().y) / (radius() * 0.8f));
        repaint();
    }
    void mouseUp (const juce::MouseEvent&) override
    {
        if (dragging) for (auto* s : { "pos", "dist" }) param (s).endChangeGesture();
        dragging = false;
    }
    void mouseDoubleClick (const juce::MouseEvent&) override
    {
        for (auto* s : { "pos", "dist" })
        {
            auto& q = param (s);
            q.beginChangeGesture(); q.setValueNotifyingHost (q.getDefaultValue()); q.endChangeGesture();
        }
        repaint();
    }

private:
    juce::Point<float> centre() const { return { 112.0f + ((float) getWidth() - 112.0f) * 0.5f, (float) getHeight() * 0.46f }; }
    float radius() const { return std::min (((float) getWidth() - 124.0f) * 0.5f, (float) getHeight() * 0.44f); }
    juce::Point<float> micPoint() const { return centre() + juce::Point<float> (value ("pos") * radius(), value ("dist") * radius() * 0.8f); }
    float value (const char* s) const { return proc.apvts.getRawParameterValue (prefix + s)->load(); }
    juce::RangedAudioParameter& param (const char* s) { return *proc.apvts.getParameter (prefix + s); }
    void set (const char* s, float v) { auto& q = param (s); q.setValueNotifyingHost (q.convertTo0to1 (juce::jlimit (0.0f, 1.0f, v))); }

    PluginProcessor& proc;
    const int slot;
    const juce::String prefix;
    bool dragging = false;
};
} // namespace sidb::ui
