#pragma once
#include "../../PluginProcessor/PluginProcessor.h"
#include "../Controls/Controls.h"
#include "../../DSP/Analysis/Tuner.h"
#include <juce_dsp/juce_dsp.h>

namespace sidb::ui
{
/** FFT of the engine's analyser FIFOs, smoothed for display. */
class Analyser
{
public:
    static constexpr int kOrder = 12, kSize = 1 << kOrder;
    void update (const SampleFifo& fifo)
    {
        fifo.latest (time);
        std::fill (data.begin(), data.end(), 0.0f);
        std::copy (time.begin(), time.end(), data.begin());
        window.multiplyWithWindowingTable (data.data(), kSize);
        fft.performFrequencyOnlyForwardTransform (data.data(), true);
        for (int i = 0; i < kSize / 2; ++i)
        {
            const float db = juce::Decibels::gainToDecibels (data[(size_t) i] * 4.0f / kSize, -100.0f);
            smooth[(size_t) i] = std::max (db, smooth[(size_t) i] - 3.0f);
        }
    }
    float at (double hz, double fs) const
    {
        const double bin = juce::jlimit (0.0, kSize / 2 - 2.0, hz * kSize / fs);
        const int i = (int) bin;
        return smooth[(size_t) i] + (float) (bin - i) * (smooth[(size_t) i + 1] - smooth[(size_t) i]);
    }
private:
    juce::dsp::FFT fft { kOrder };
    juce::dsp::WindowingFunction<float> window { (size_t) kSize, juce::dsp::WindowingFunction<float>::hann, false };
    std::vector<float> time = std::vector<float> (kSize), data = std::vector<float> (2 * kSize);
    std::vector<float> smooth = std::vector<float> (kSize / 2, -100.0f);
};

class FrequencyPlot : public juce::Component
{
protected:
    static constexpr double kMinHz = 20.0, kMaxHz = 20000.0;
    float xFor (double hz) const { return (float) (std::log (hz / kMinHz) / std::log (kMaxHz / kMinHz)) * (float) getWidth(); }
    double hzFor (float x) const { return kMinHz * std::pow (kMaxHz / kMinHz, juce::jlimit (0.0f, 1.0f, x / (float) getWidth())); }

    void drawGrid (juce::Graphics& g)
    {
        g.fillAll (colour::well);
        g.setFont (font (10.0f));
        for (double hz : { 30.0, 50.0, 100.0, 200.0, 500.0, 1000.0, 2000.0, 5000.0, 10000.0 })
        {
            g.setColour (colour::panelEdge.withAlpha (0.7f));
            g.drawVerticalLine ((int) xFor (hz), 0.0f, (float) getHeight());
            g.setColour (colour::dim.withAlpha (0.7f));
            g.drawText (hz >= 1000 ? juce::String ((int) (hz / 1000)) + "k" : juce::String ((int) hz),
                        (int) xFor (hz) + 2, getHeight() - 13, 30, 12, juce::Justification::centredLeft);
        }
    }
    void drawSpectrum (juce::Graphics& g, const Analyser& a, double fs, juce::Colour c, bool fill)
    {
        juce::Path p;
        const float h = (float) getHeight();
        for (int x = 0; x <= getWidth(); x += 2)
        {
            const float y = juce::jmap (a.at (hzFor ((float) x), fs), -90.0f, 0.0f, h, 4.0f);
            if (x == 0) p.startNewSubPath (0.0f, std::min (y, h)); else p.lineTo ((float) x, std::min (y, h));
        }
        if (fill)
        {
            auto f = p; f.lineTo ((float) getWidth(), h); f.lineTo (0, h); f.closeSubPath();
            g.setColour (c.withAlpha (0.16f));
            g.fillPath (f);
        }
        g.setColour (c);
        g.strokePath (p, juce::PathStrokeType (1.0f));
    }
};

/** Input/output spectrum with the band split drawn over it. Drag the L / M / H points up and down
    for band level, and the vertical lines sideways for the crossover frequencies. */
class CrossoverDisplay final : public FrequencyPlot, public juce::SettableTooltipClient
{
public:
    explicit CrossoverDisplay (PluginProcessor& p) : proc (p)
    {
        setTooltip ("Drag L, M or H up and down for band level (double-click resets). Drag the vertical lines for the crossovers (double-click to type).");
        editor.setJustification (juce::Justification::centred);
        editor.setInputRestrictions (7, "0123456789.");
        editor.onReturnKey = [this] { if (editing != nullptr) setValue (editing, editor.getText().getFloatValue(), true); hideEditor(); };
        editor.onEscapeKey = [this] { hideEditor(); };
        editor.onFocusLost = [this] { hideEditor(); };
        addChildComponent (editor);
    }
    void refresh()
    {
        in.update (proc.engine().inputFifo);
        out.update (proc.engine().outputFifo);
        repaint();
    }
    /** Where the level handle of a band (0 low, 1 mid, 2 high) is drawn. */
    juce::Point<float> nodePoint (int band) const
    {
        const double f1 = lowHz(), f2 = highHz();
        const int mode = (int) value ("band_mode");
        // handles sit on their crossover points (like an EQ); the mid handle sits at the middle of its band
        const double hz = mode == 3 ? (band == 0 ? f1 : band == 1 ? (double) value ("mid_center") : (double) value ("xover_high"))
                        : mode == 2 ? std::sqrt (kMinHz * kMaxHz)
                        : band == 0 ? f1
                        : band == 1 ? std::sqrt (f1 * (mode == 1 ? 4000.0 : f2))
                                    : f2;
        return { xFor (hz), levelY (value (levelId (band))) };
    }
    bool hasBand (int band) const
    {
        const int mode = (int) value ("band_mode");
        return mode == 0 || mode == 3 || (mode == 1 && band < 2) || (mode == 2 && band == 1);
    }
    void paint (juce::Graphics& g) override
    {
        drawGrid (g);
        const double fs = std::max (8000.0, proc.engine().sampleRate());
        const int mode = (int) value ("band_mode");
        const float x1 = xFor (lowHz()), x2 = xFor (highHz());
        const float w = (float) getWidth(), h = (float) getHeight();
        auto zone = [&] (float a, float b, juce::Colour c, const char* name)
        {
            g.setColour (c.withAlpha (0.05f));
            g.fillRect (a, 0.0f, b - a, h);
            g.setColour (c);
            g.setFont (font (12.0f, true));
            g.drawText (name, juce::Rectangle<float> (a, 6.0f, b - a, 14.0f), juce::Justification::centred);
        };
        if (mode == 3) {}
        else if (mode == 2) zone (0, w, colour::mid, "FULL BAND");
        else if (mode == 1) { zone (0, x1, colour::low, "LOW"); zone (x1, w, colour::mid, "MID / HIGH"); }
        else { zone (0, x1, colour::low, "LOW"); zone (x1, x2, colour::mid, "MID"); zone (x2, w, colour::high, "HIGH"); }
        drawSpectrum (g, in, fs, colour::dim.withAlpha (0.45f), false);
        drawSpectrum (g, out, fs, colour::accent.withAlpha (0.55f), true);

        g.setColour (colour::panelEdge.withAlpha (0.8f));
        g.drawHorizontalLine ((int) levelY (0.0f), 0.0f, w);

        // each band's split filter at its level, and their sum
        const bool anySolo = (hasBand (0) && value ("low_solo") > 0.5f) || (hasBand (1) && value ("mid_solo") > 0.5f)
                             || (hasBand (2) && value ("high_solo") > 0.5f);
        auto audible = [&] (int b)
        {
            const juce::String n = bandName (b);
            return value (n + "_mute") < 0.5f && (! anySolo || value (n + "_solo") > 0.5f);
        };
        juce::Path curves[3], sum;
        for (int x = 0; x <= getWidth(); x += 3)
        {
            double total = 0;
            std::complex<double> totalC;
            for (int b = 0; b < 3; ++b)
            {
                if (! hasBand (b)) continue;
                const double gain = juce::Decibels::decibelsToGain (value (levelId (b)));
                std::complex<double> resp;
                if (value ("band_mode") > 2.5f) resp = freeResponse (b, hzFor ((float) x)) * gain;
                const double mag = value ("band_mode") > 2.5f ? std::abs (resp) : splitMagnitude (b, hzFor ((float) x)) * gain;
                if (audible (b)) { total += mag; totalC += resp; }
                const float y = std::min (h + 4.0f, levelY ((float) juce::Decibels::gainToDecibels (mag, -90.0)));
                if (x == 0) curves[b].startNewSubPath (0, y); else curves[b].lineTo ((float) x, y);
            }
            const double shown = value ("band_mode") > 2.5f ? std::abs (totalC) : total;
            const float y = std::min (h + 4.0f, levelY ((float) juce::Decibels::gainToDecibels (shown, -90.0)));
            if (x == 0) sum.startNewSubPath (0, y); else sum.lineTo ((float) x, y);
        }
        for (int b = 0; b < 3; ++b)
            if (hasBand (b))
            {
                g.setColour (bandColour (b).withAlpha (audible (b) ? 0.9f : 0.3f));
                g.strokePath (curves[b], juce::PathStrokeType (1.4f));
            }
        g.setColour (colour::text);
        g.strokePath (sum, juce::PathStrokeType (2.2f));

        auto line = [&] (float x, const char* id)
        {
            const auto pill = juce::Rectangle<float> (x - 30.0f, h - 34.0f, 60.0f, 18.0f);
            g.setColour (colour::text.withAlpha (0.45f));
            g.fillRect (x - 0.5f, 22.0f, 1.0f, h - 22.0f);
            g.setColour (colour::text);
            g.fillRoundedRectangle (pill, 3.0f);
            g.setColour (colour::well);
            g.setFont (font (11.0f, true));
            g.drawText (juce::String (juce::roundToInt (value (id))) + " Hz", pill, juce::Justification::centred);
        };
        if (mode != 2 && mode != 3) line (x1, "xover_low");
        if (mode == 0) line (x2, "xover_high");

        for (int b = 0; b < 3; ++b)
        {
            if (! hasBand (b)) continue;
            const auto c = nodePoint (b);
            const auto dot = juce::Rectangle<float> (24.0f, 24.0f).withCentre (c);
            g.setColour (audible (b) ? bandColour (b) : colour::panelEdge);
            g.fillEllipse (dot);
            g.setColour (colour::text);
            g.drawEllipse (dot, b == node ? 2.5f : 1.2f);
            g.setColour (colour::well);
            g.setFont (font (12.0f, true));
            g.drawText (b == 0 ? "L" : b == 1 ? "M" : "H", dot, juce::Justification::centred);
            g.setColour (colour::text);
            g.setFont (font (11.0f));
            g.drawText (juce::String (value (levelId (b)), 1) + " dB", dot.withSizeKeepingCentre (70.0f, 14.0f).translated (0.0f, -22.0f), juce::Justification::centred);
        }
    }
    void mouseDown (const juce::MouseEvent& e) override
    {
        node = hitNode (e.position);
        dragging = node >= 0 ? levelId (node) : hitLine (e.position.x);
        if (dragging == nullptr) return;
        grabOffset = node >= 0 ? e.position.y - nodePoint (node).y : 0.0f;
        grabX = node >= 0 ? e.position.x - nodePoint (node).x : 0.0f;
        startLow = lowHz(); startHigh = highHz(); startX = e.position.x;
        for (auto* id : touched()) param (id).beginChangeGesture();
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (dragging == nullptr) return;
        if (node < 0) { setValue (dragging, (float) hzFor (e.position.x), false); repaint(); return; }
        setValue (levelId (node), levelForY (e.position.y - grabOffset), false);
        const int mode = (int) value ("band_mode");
        const double hz = hzFor (e.position.x - grabX);
        if (mode == 3)
        {
            // fully independent handles: each one sets only its own frequency and level
            setValue (node == 0 ? "xover_low" : node == 1 ? "mid_center" : "xover_high", (float) hz, false);
        }
        else if (mode != 2)
        {
            if (node == 0)
                setValue ("xover_low", (float) std::min (hz, (mode == 0 ? startHigh : 1.0e9) / 1.5), false);
            else if (node == 2)
                setValue ("xover_high", (float) std::max (hz, startLow * 1.5), false);
            else if (node == 1 && mode == 0)
            {
                // slide the whole mid band, keeping its width; L and H mark its edges so they follow
                const double shift = hz / std::sqrt (startLow * startHigh);
                const double lo = juce::jlimit (40.0, 600.0, startLow * shift);
                setValue ("xover_low", (float) lo, false);
                setValue ("xover_high", (float) std::max (startHigh * (lo / startLow), lo * 1.5), false);
            }
        }
        repaint();
    }
    void mouseUp (const juce::MouseEvent&) override
    {
        if (dragging != nullptr) for (auto* id : touched()) param (id).endChangeGesture();
        dragging = nullptr;
        node = -1;
        repaint();
    }
    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        const int n = hitNode (e.position);
        if (n >= 0)
        {
            auto& q = param (levelId (n));
            q.beginChangeGesture(); q.setValueNotifyingHost (q.getDefaultValue()); q.endChangeGesture();
            repaint();
            return;
        }
        editing = hitLine (e.position.x);
        if (editing == nullptr) return;
        editor.setBounds (juce::jlimit (0, getWidth() - 70, (int) e.position.x - 35), getHeight() - 60, 70, 22);
        editor.setText (juce::String (juce::roundToInt (value (editing))), false);
        editor.setVisible (true);
        editor.grabKeyboardFocus();
    }
    void mouseMove (const juce::MouseEvent& e) override
    {
        setMouseCursor (hitNode (e.position) >= 0 ? juce::MouseCursor::UpDownResizeCursor
                        : hitLine (e.position.x) != nullptr ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::NormalCursor);
    }
private:
    static constexpr float kTopDb = 24.0f, kBottomDb = -42.0f;
    float levelY (float db) const { return juce::jmap (db, kTopDb, kBottomDb, 0.0f, (float) getHeight()); }
    float levelForY (float y) const { return juce::jmap (y, 0.0f, (float) getHeight(), kTopDb, kBottomDb); }
    static const char* bandName (int b) { return b == 0 ? "low" : b == 1 ? "mid" : "high"; }
    static const char* levelId (int b) { return b == 0 ? "low_level" : b == 1 ? "mid_level" : "high_level"; }
    static juce::Colour bandColour (int b) { return b == 0 ? colour::low : b == 1 ? colour::mid : colour::high; }
    double lowHz() const { return value ("xover_low"); }
    double highHz() const { return std::max (value ("xover_high"), value ("xover_low") * 1.5f); }

    /** Complex response of a band in free mode (matches Crossover): low = two one-pole low-passes,
        high = two one-pole high-passes, mid = one-pole high-pass and low-pass two octaves either side of its centre. */
    std::complex<double> freeResponse (int band, double hz) const
    {
        auto lp = [hz] (double fc) { return 1.0 / (1.0 + std::complex<double> (0.0, hz / fc)); };
        auto hp = [hz] (double fc) { const std::complex<double> s (0.0, hz / fc); return s / (1.0 + s); };
        if (band == 0) return lp (lowHz()) * lp (lowHz());
        if (band == 2) return hp (value ("xover_high")) * hp (value ("xover_high"));
        const double c = value ("mid_center");
        return hp (c / 4.0) * lp (c * 4.0);
    }

    /** Linkwitz-Riley magnitude of the path that feeds one band. */
    double splitMagnitude (int band, double hz) const
    {
        const int mode = (int) value ("band_mode");
        if (mode == 2) return 1.0;
        const int slope = juce::jlimit (0, 3, (int) value ("xover_slope"));
        const double n = slope == 0 ? 2.0 : slope == 1 ? 4.0 : slope == 2 ? 8.0 : 16.0;
        const double a = std::pow (hz / lowHz(), n), b = std::pow (hz / highHz(), n);
        if (band == 0) return 1.0 / (1.0 + a);
        const double aboveLow = a / (1.0 + a);
        if (mode == 1) return aboveLow;
        return band == 1 ? aboveLow / (1.0 + b) : aboveLow * b / (1.0 + b);
    }
    float value (const juce::String& id) const { return proc.apvts.getRawParameterValue (id)->load(); }
    juce::RangedAudioParameter& param (const char* id) { return *proc.apvts.getParameter (id); }
    int hitNode (juce::Point<float> at) const
    {
        for (int b = 0; b < 3; ++b)
            if (hasBand (b) && at.getDistanceFrom (nodePoint (b)) < 18.0f) return b;
        return -1;
    }
    const char* hitLine (float x) const
    {
        const int mode = (int) value ("band_mode");
        if (mode == 3) return nullptr;
        if (mode != 2 && std::abs (x - xFor (lowHz())) < 14) return "xover_low";
        if (mode == 0 && std::abs (x - xFor (highHz())) < 14) return "xover_high";
        return nullptr;
    }
    void setValue (const char* id, float v, bool gesture)
    {
        auto& p = param (id);
        const auto range = p.getNormalisableRange();
        if (gesture) p.beginChangeGesture();
        p.setValueNotifyingHost (p.convertTo0to1 (juce::jlimit (range.start, range.end, v)));
        if (gesture) p.endChangeGesture();
    }
    void hideEditor() { editor.setVisible (false); editing = nullptr; }
    std::vector<const char*> touched() const
    {
        if (node < 0) return { dragging };
        const int mode = (int) value ("band_mode");
        std::vector<const char*> ids { levelId (node) };
        if (mode == 3) { ids.push_back (node == 0 ? "xover_low" : node == 1 ? "mid_center" : "xover_high"); return ids; }
        if (mode != 2 && node == 0) ids.push_back ("xover_low");
        if (mode != 2 && node == 2) ids.push_back ("xover_high");
        if (mode == 0 && node == 1) { ids.push_back ("xover_low"); ids.push_back ("xover_high"); }
        return ids;
    }

    PluginProcessor& proc;
    Analyser in, out;
    juce::TextEditor editor;
    const char* dragging = nullptr;
    const char* editing = nullptr;
    int node = -1;
    float grabOffset = 0.0f, grabX = 0.0f, startX = 0.0f;
    double startLow = 200.0, startHigh = 1600.0;
};

/** Eight-band EQ curve over the output spectrum. Drag nodes; mouse wheel changes Q. */
class EqDisplay final : public FrequencyPlot
{
public:
    explicit EqDisplay (PluginProcessor& p) : proc (p) {}
    std::function<void (int)> onSelect;
    int selected = 0;
    void refresh() { out.update (proc.engine().outputFifo); repaint(); }
    void paint (juce::Graphics& g) override
    {
        drawGrid (g);
        const double fs = std::max (8000.0, proc.engine().sampleRate());
        drawSpectrum (g, out, fs, colour::dim.withAlpha (0.7f), true);
        g.setColour (colour::panelEdge);
        g.drawHorizontalLine ((int) yFor (0), 0.0f, (float) getWidth());
        const auto p = proc.currentParams();
        juce::Path curve;
        for (int x = 0; x <= getWidth(); x += 2)
        {
            double db = 0;
            if (p.eqBypass < 0.5f)
                for (int i = 0; i < kEqBands; ++i)
                {
                    const auto& e = p.eq[(size_t) i];
                    if (e.on < 0.5f) continue;
                    const float dyn = e.dynamic > 0.5f ? proc.engine().eqDynamicGain (i) : 0.0f;
                    std::array<BiquadCoeffs, kMaxEqSections> parts;
                    const int count = eqSections ((FilterType) (int) e.type, e.freq, e.q, e.gain + dyn, (int) e.slope, fs, parts);
                    for (int k = 0; k < count; ++k)
                        db += juce::Decibels::gainToDecibels (parts[(size_t) k].magnitude (hzFor ((float) x), fs), -90.0);
                }
            if (x == 0) curve.startNewSubPath (0, yFor ((float) db)); else curve.lineTo ((float) x, yFor ((float) db));
        }
        g.setColour (colour::accent);
        g.strokePath (curve, juce::PathStrokeType (2.0f));
        for (int i = 0; i < kEqBands; ++i)
        {
            const auto& e = p.eq[(size_t) i];
            const auto c = juce::Rectangle<float> (16, 16).withCentre ({ xFor (e.freq), yFor (hasGain (e) ? e.gain : 0.0f) });
            g.setColour (e.on > 0.5f ? (i == selected ? colour::text : colour::mid) : colour::panelEdge);
            g.fillEllipse (c);
            g.setColour (colour::well);
            g.setFont (font (10.0f, true));
            g.drawText (juce::String (i + 1), c, juce::Justification::centred);
        }
    }
    void mouseDown (const juce::MouseEvent& e) override
    {
        const auto p = proc.currentParams();
        dragging = -1;
        float best = 14.0f;
        for (int i = 0; i < kEqBands; ++i)
        {
            const auto& b = p.eq[(size_t) i];
            const float d = e.position.getDistanceFrom ({ xFor (b.freq), yFor (hasGain (b) ? b.gain : 0.0f) });
            if (d < best) { best = d; dragging = i; }
        }
        if (dragging < 0) return;
        selected = dragging;
        if (onSelect) onSelect (selected);
        set ("on", 1.0f);
        for (auto* s : { "freq", "gain" }) param (s).beginChangeGesture();
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (dragging < 0) return;
        set ("freq", (float) hzFor (e.position.x));
        set ("gain", juce::jmap (e.position.y, 0.0f, (float) getHeight(), 18.0f, -18.0f));
    }
    void mouseUp (const juce::MouseEvent&) override
    {
        if (dragging >= 0) for (auto* s : { "freq", "gain" }) param (s).endChangeGesture();
        dragging = -1;
    }
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override
    {
        const float q = proc.apvts.getRawParameterValue (id ("q"))->load();
        set ("q", q * std::pow (2.0f, w.deltaY));
    }
private:
    static bool hasGain (const EqParams& e) { return (int) e.type <= 2; }
    float yFor (float db) const { return juce::jmap (db, 18.0f, -18.0f, 0.0f, (float) getHeight()); }
    juce::String id (const char* s) const { return "eq" + juce::String (selected + 1) + "_" + s; }
    juce::RangedAudioParameter& param (const char* s) { return *proc.apvts.getParameter (id (s)); }
    void set (const char* s, float v)
    {
        auto& p = param (s);
        const auto r = p.getNormalisableRange();
        p.setValueNotifyingHost (p.convertTo0to1 (juce::jlimit (r.start, r.end, v)));
    }
    PluginProcessor& proc;
    Analyser out;
    int dragging = -1;
};

/** Magnitude response preview of the loaded cabinet IRs. */
class IrDisplay final : public FrequencyPlot
{
public:
    explicit IrDisplay (PluginProcessor& p) : proc (p) {}
    void paint (juce::Graphics& g) override
    {
        drawGrid (g);
        for (int slot = 0; slot < 2; ++slot)
        {
            const auto& ir = proc.loadedIr (slot);
            if (ir.left.empty()) continue;
            juce::Path p;
            for (int x = 0; x <= getWidth(); x += 3)
            {
                const double w = juce::MathConstants<double>::twoPi * hzFor ((float) x) / ir.sampleRate;
                const std::complex<double> step = std::polar (1.0, -w);
                std::complex<double> z (1, 0), sum;
                for (size_t n = 0; n < std::min<size_t> (ir.left.size(), 4096); ++n) { sum += (double) ir.left[n] * z; z *= step; }
                const float y = juce::jmap (juce::Decibels::gainToDecibels ((float) std::abs (sum), -60.0f), 18.0f, -36.0f, 0.0f, (float) getHeight());
                if (x == 0) p.startNewSubPath (0, y); else p.lineTo ((float) x, y);
            }
            g.setColour (slot == 0 ? colour::low : colour::mid);
            g.strokePath (p, juce::PathStrokeType (1.6f));
            g.setFont (font (11.0f, true));
            g.drawText (slot == 0 ? "CAB A" : "CAB B", 8, 6 + 14 * slot, 80, 14, juce::Justification::centredLeft);
        }
    }
private:
    PluginProcessor& proc;
};

class TunerDisplay final : public juce::Component
{
public:
    explicit TunerDisplay (PluginProcessor& p) : proc (p) {}
    void refresh()
    {
        const double fs = std::max (8000.0, proc.engine().sampleRate());
        buffer.resize ((size_t) std::min (SampleFifo::kSize, (int) (fs * 0.17)));
        proc.engine().inputFifo.latest (buffer);
        const auto r = detectPitch (buffer, fs);
        if (r.valid) { result = r; age = 0; } else if (++age > 10) result = {};
        repaint();
    }
    void paint (juce::Graphics& g) override
    {
        g.fillAll (colour::well);
        auto r = getLocalBounds().reduced (20);
        g.setColour (result.valid && std::abs (result.cents) < 4 ? colour::ok : colour::text);
        g.setFont (font (96.0f, true));
        g.drawText (result.valid ? juce::String (noteName (result.note)) + juce::String (result.octave) : "--", r.removeFromTop (r.getHeight() / 2), juce::Justification::centred);
        g.setFont (font (20.0f));
        g.setColour (colour::dim);
        g.drawText (result.valid ? juce::String (result.frequency, 2) + " Hz     " + juce::String (result.cents, 1) + " cents" : "Play a single note",
                    r.removeFromTop (30), juce::Justification::centred);
        auto bar = r.withSizeKeepingCentre (std::min (560, r.getWidth()), 40).toFloat();
        g.setColour (colour::panelEdge);
        for (int c = -50; c <= 50; c += 10)
        {
            const float x = bar.getX() + bar.getWidth() * (float) (c + 50) / 100.0f;
            g.fillRect (x, bar.getY(), c == 0 ? 3.0f : 1.0f, bar.getHeight());
        }
        if (result.valid)
        {
            const float x = bar.getX() + bar.getWidth() * (float) (juce::jlimit (-50.0, 50.0, result.cents) + 50.0) / 100.0f;
            g.setColour (std::abs (result.cents) < 4 ? colour::ok : colour::accent);
            g.fillRect (x - 3.0f, bar.getY() - 6.0f, 6.0f, bar.getHeight() + 12.0f);
        }
    }
private:
    PluginProcessor& proc;
    std::vector<float> buffer;
    TunerResult result;
    int age = 0;
};
} // namespace sidb::ui
