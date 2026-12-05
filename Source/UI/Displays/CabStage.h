#pragma once
#include "../../PluginProcessor/PluginProcessor.h"
#include "../Controls/Controls.h"
#include "../../DSP/Cabinet/Microphone.h"

namespace sidb::ui
{
/** One virtual microphone below a speaker, seen from centre (left) to edge (right). The mic follows
    the pointer: sideways = cone position, downwards = distance. Original artwork. */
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
        auto cab = juce::Rectangle<float> (12.0f, 92.0f, 84.0f, count >= 6 ? 150.0f : 96.0f);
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

        g.setFont (font (15.0f, true));
        g.setColour (tint);
        g.drawText (juce::String ("MIC ") + letter() + "  -  " + micName (juce::roundToInt (value ("mic"))), 10, 6, getWidth() - 20, 18, juce::Justification::centredLeft);

        // say so when this mic cannot be heard
        {
            const float blend = proc.apvts.getRawParameterValue ("cab_blend")->load();
            const float share = slot == 0 ? 1.0f - blend : blend;
            const bool cabOn = proc.apvts.getRawParameterValue ("cab_on")->load() > 0.5f;
            const bool heard = cabOn && share > 0.005f;
            g.setFont (font (12.0f, true));
            g.setColour (heard ? colour::dim : colour::high);
            g.drawText (! cabOn ? juce::String ("NOT HEARD: cab is off")
                        : heard ? juce::String (juce::roundToInt (share * 100.0f)) + "% of cab mix"
                                : juce::String ("NOT HEARD: move the A / B knob toward ") + letter(),
                        getLocalBounds().reduced (10, 6).removeFromTop (18), juce::Justification::centredRight);
        }

        // half a speaker: dust cap at the left (centre), surround at the right (edge)
        const auto a = dragArea();
        const float top = 32.0f, depth = a.getY() - top - 12.0f;
        juce::Path cone;
        cone.startNewSubPath (a.getX(), top);
        cone.lineTo (a.getRight() + 14.0f, top);
        cone.lineTo (a.getRight() + 14.0f, top + 8.0f);
        cone.quadraticTo (a.getCentreX(), top + depth * 0.55f, a.getX() + a.getWidth() * 0.24f, top + depth * 0.62f);
        cone.quadraticTo (a.getX() + a.getWidth() * 0.2f, top + depth, a.getX(), top + depth);
        cone.closeSubPath();
        g.setColour (juce::Colour (0xff2b2e34));
        g.fillPath (cone);
        g.setColour (colour::dim);
        g.strokePath (cone, juce::PathStrokeType (1.2f));

        g.setColour (colour::panelEdge.withAlpha (0.6f));
        for (int i = 0; i <= 4; ++i) g.drawVerticalLine ((int) (a.getX() + a.getWidth() * (float) i / 4.0f), a.getY(), a.getBottom());
        for (int i = 0; i <= 2; ++i) g.drawHorizontalLine ((int) (a.getY() + a.getHeight() * (float) i / 2.0f), a.getX(), a.getRight());
        g.setFont (font (11.0f));
        g.setColour (colour::dim);
        g.drawText ("CENTRE", juce::Rectangle<float> (a.getX(), a.getBottom() + 3.0f, 60.0f, 13.0f), juce::Justification::centredLeft);
        g.drawText ("EDGE", juce::Rectangle<float> (a.getRight() - 60.0f, a.getBottom() + 3.0f, 60.0f, 13.0f), juce::Justification::centredRight);
        g.drawText ("close", juce::Rectangle<float> (a.getRight() + 3.0f, a.getY() - 6.0f, 30.0f, 12.0f), juce::Justification::centredLeft);
        g.drawText ("far", juce::Rectangle<float> (a.getRight() + 3.0f, a.getBottom() - 6.0f, 30.0f, 12.0f), juce::Justification::centredLeft);

        // the mic points up at the speaker; its letter is on the body
        const auto m = micPoint();
        g.setColour (tint.withAlpha (0.45f));
        g.drawLine (m.x, top + depth * 0.7f, m.x, m.y - 13.0f, 1.0f);
        const auto head = juce::Rectangle<float> (26.0f, 26.0f).withCentre (m);
        g.setColour (tint);
        g.fillRoundedRectangle (m.x - 7.0f, m.y + 9.0f, 14.0f, 24.0f, 3.0f);
        g.fillEllipse (head);
        g.setColour (colour::text);
        g.drawEllipse (head, 1.5f);
        g.setColour (colour::well);
        g.setFont (font (14.0f, true));
        g.drawText (letter(), head, juce::Justification::centred);
    }

    /** The mic is centred on this point. */
    juce::Point<float> micPoint() const
    {
        const auto a = dragArea();
        return { a.getX() + value ("pos") * a.getWidth(), a.getY() + value ("dist") * a.getHeight() };
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (proc.userIrFile (slot) != juce::File() || e.position.x < 108.0f) return;
        dragging = true;
        // grabbing the mic keeps it under the same spot of the pointer; clicking elsewhere moves it there
        grabOffset = e.position.getDistanceFrom (micPoint()) < 18.0f ? e.position - micPoint() : juce::Point<float>();
        for (auto* s : { "pos", "dist" }) param (s).beginChangeGesture();
        mouseDrag (e);
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (! dragging) return;
        const auto a = dragArea();
        const auto at = e.position - grabOffset;
        set ("pos", (at.x - a.getX()) / a.getWidth());
        set ("dist", (at.y - a.getY()) / a.getHeight());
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
    juce::Rectangle<float> dragArea() const
    {
        return { 132.0f, 92.0f, std::max (10.0f, (float) getWidth() - 132.0f - 40.0f), std::max (10.0f, (float) getHeight() - 92.0f - 40.0f) };
    }
    const char* letter() const { return slot == 0 ? "A" : "B"; }
    float value (const char* s) const { return proc.apvts.getRawParameterValue (prefix + s)->load(); }
    juce::RangedAudioParameter& param (const char* s) { return *proc.apvts.getParameter (prefix + s); }
    void set (const char* s, float v) { auto& q = param (s); q.setValueNotifyingHost (q.convertTo0to1 (juce::jlimit (0.0f, 1.0f, v))); }

    PluginProcessor& proc;
    const int slot;
    const juce::String prefix;
    bool dragging = false;
    juce::Point<float> grabOffset;
};
} // namespace sidb::ui
