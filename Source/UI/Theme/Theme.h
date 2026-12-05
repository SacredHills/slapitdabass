#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

namespace sidb::ui
{
namespace colour
{
    inline const juce::Colour background { 0xff121315 }, panel { 0xff1c1e22 }, panelEdge { 0xff2e3138 }, well { 0xff0c0d0f },
        text { 0xffe6e3dc }, dim { 0xff8b8e96 }, accent { 0xffe2562b }, low { 0xff3fa7a0 }, mid { 0xffd99a2b }, high { 0xffc4483f }, ok { 0xff6fbf73 };
}

inline juce::Font font (float size, bool bold = false)
{
    return juce::Font (juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain));
}

class LookAndFeel final : public juce::LookAndFeel_V4
{
public:
    LookAndFeel()
    {
        setColour (juce::ResizableWindow::backgroundColourId, colour::background);
        setColour (juce::Label::textColourId, colour::text);
        setColour (juce::Slider::textBoxTextColourId, colour::text);
        setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
        setColour (juce::ComboBox::backgroundColourId, colour::well);
        setColour (juce::ComboBox::outlineColourId, colour::panelEdge);
        setColour (juce::ComboBox::textColourId, colour::text);
        setColour (juce::PopupMenu::backgroundColourId, colour::panel);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, colour::accent);
        setColour (juce::TextButton::buttonColourId, colour::well);
        setColour (juce::TextButton::buttonOnColourId, colour::accent);
        setColour (juce::TextButton::textColourOffId, colour::text);
        setColour (juce::TextButton::textColourOnId, juce::Colours::white);
        setColour (juce::TextEditor::backgroundColourId, colour::well);
        setColour (juce::TextEditor::outlineColourId, colour::panelEdge);
        setColour (juce::ListBox::backgroundColourId, colour::well);
        setColour (juce::TooltipWindow::backgroundColourId, colour::well);
        setColour (juce::TooltipWindow::textColourId, colour::text);
        setColour (juce::Slider::thumbColourId, colour::accent);
        setColour (juce::Slider::trackColourId, colour::accent);
    }

    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float start, float end, juce::Slider& s) override
    {
        const auto area = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (3.0f);
        const float r = std::min (area.getWidth(), area.getHeight()) * 0.5f;
        const auto c = area.getCentre();
        const float angle = start + pos * (end - start);
        const auto tint = s.findColour (juce::Slider::trackColourId);

        juce::Path back, value;
        back.addCentredArc (c.x, c.y, r - 1.5f, r - 1.5f, 0, start, end, true);
        const bool bipolar = s.getMinimum() < 0 && s.getMaximum() > 0;
        const float from = bipolar ? start + (float) s.valueToProportionOfLength (0.0) * (end - start) : start;
        value.addCentredArc (c.x, c.y, r - 1.5f, r - 1.5f, 0, std::min (from, angle), std::max (from, angle), true);
        g.setColour (colour::well);
        g.strokePath (back, juce::PathStrokeType (3.0f));
        g.setColour (s.isEnabled() ? tint : colour::dim);
        g.strokePath (value, juce::PathStrokeType (3.0f));

        const float body = r - 6.0f;
        g.setColour (juce::Colour (0xff34373e));
        g.fillEllipse (c.x - body, c.y - body, body * 2, body * 2);
        g.setColour (juce::Colour (0xff4c5058));
        g.drawEllipse (c.x - body, c.y - body, body * 2, body * 2, 1.0f);
        g.setColour (colour::text);
        g.drawLine ({ c.getPointOnCircumference (body * 0.35f, angle), c.getPointOnCircumference (body - 1.0f, angle) }, 2.0f);
    }

    juce::Font getTextButtonFont (juce::TextButton&, int) override { return font (12.5f, true); }
    juce::Font getComboBoxFont (juce::ComboBox&) override          { return font (13.0f); }
};

inline void drawPanel (juce::Graphics& g, juce::Rectangle<int> r, const juce::String& title, juce::Colour tint = colour::accent)
{
    g.setColour (colour::panel);
    g.fillRoundedRectangle (r.toFloat(), 4.0f);
    g.setColour (colour::panelEdge);
    g.drawRoundedRectangle (r.toFloat().reduced (0.5f), 4.0f, 1.0f);
    if (title.isNotEmpty())
    {
        g.setColour (tint);
        g.fillRect (r.getX() + 8, r.getY() + 8, 3, 11);
        g.setColour (colour::text);
        g.setFont (font (12.0f, true));
        g.drawText (title.toUpperCase(), r.getX() + 16, r.getY() + 5, r.getWidth() - 20, 17, juce::Justification::centredLeft);
    }
}
} // namespace sidb::ui
