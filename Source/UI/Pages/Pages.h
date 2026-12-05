#pragma once
#include "../Components/Meters.h"
#include "../Displays/SpectrumDisplay.h"

namespace sidb::ui
{
/** A titled panel that lays out controls: choices and toggles in a top row, knobs in a grid. */
class Section final : public juce::Component
{
public:
    Section (PluginProcessor& p, juce::String t, const juce::StringArray& ids, juce::Colour c = colour::accent, int knobsPerRow = 0)
        : title (std::move (t)), tint (c), perRow (knobsPerRow)
    {
        for (const auto& entry : ids)
        {
            const auto id = entry.upToFirstOccurrenceOf (":", false, false);
            const auto caption = entry.fromFirstOccurrenceOf (":", false, false);
            const auto* spec = findSpec (id);
            jassert (spec != nullptr);
            if (spec->kind == ParamKind::Float)       knobs.add (new Knob (p.apvts, id, caption, tint));
            else if (spec->kind == ParamKind::Choice) choices.add (new Choice (p.apvts, id, caption));
            else                                      toggles.add (new Toggle (p.apvts, id, caption));
        }
        for (auto* k : knobs) addAndMakeVisible (k);
        for (auto* k : choices) addAndMakeVisible (k);
        for (auto* k : toggles) addAndMakeVisible (k);
    }
    void paint (juce::Graphics& g) override { drawPanel (g, getLocalBounds(), title, tint); }
    void resized() override
    {
        auto r = getLocalBounds().reduced (8);
        r.removeFromTop (16);
        if (choices.size() + toggles.size() > 0)
        {
            const int n = choices.size() + toggles.size();
            const int rows = r.getWidth() < 200 ? n : (n > 3 && r.getWidth() < 420) ? 2 : 1;
            const int perLine = (n + rows - 1) / rows;
            int index = 0;
            juce::Rectangle<int> line;
            auto place = [&] (juce::Component& c, bool isToggle)
            {
                if (index % perLine == 0) line = r.removeFromTop (40);
                auto cell = line.removeFromLeft (line.getWidth() / (perLine - index % perLine)).reduced (3, 0);
                c.setBounds (isToggle ? cell.withTrimmedTop (14).withHeight (22) : cell);
                ++index;
            };
            for (auto* c : choices) place (*c, false);
            for (auto* t : toggles) place (*t, true);
        }
        if (knobs.isEmpty()) return;
        const int cols = perRow > 0 ? perRow : std::max (1, std::min (knobs.size(), r.getWidth() / 64));
        const int rows = (knobs.size() + cols - 1) / cols;
        const int h = std::min (92, r.getHeight() / rows), w = r.getWidth() / cols;
        for (int i = 0; i < knobs.size(); ++i)
            knobs[i]->setBounds (r.getX() + (i % cols) * w, r.getY() + (i / cols) * h, w, h - 2);
    }
private:
    juce::String title;
    juce::Colour tint;
    int perRow;
    juce::OwnedArray<Knob> knobs;
    juce::OwnedArray<Choice> choices;
    juce::OwnedArray<Toggle> toggles;
};

class Page : public juce::Component
{
public:
    virtual void refresh() {}
protected:
    Section& section (PluginProcessor& p, const juce::String& title, const juce::StringArray& ids, juce::Colour c = colour::accent, int perRow = 0)
    {
        auto* s = sections.add (new Section (p, title, ids, c, perRow));
        addAndMakeVisible (s);
        return *s;
    }
    juce::OwnedArray<Section> sections;
};

class MainPage final : public Page
{
public:
    explicit MainPage (PluginProcessor& p) : spectrum (p)
    {
        addAndMakeVisible (spectrum);
        section (p, "Crossover", { "band_mode:Mode", "xover_slope:Slope", "xover_low:Low/Mid", "xover_high:Mid/High" }, colour::accent, 2);
        section (p, "Low", { "low_model:Saturation", "low_solo:Solo", "low_mute:Mute", "low_drive:Drive", "low_blend:Blend", "low_comp_thresh:Comp", "low_level:Level" }, colour::low, 4);
        section (p, "Mid", { "mid_model:Model", "mid_solo:Solo", "mid_mute:Mute", "mid_drive:Drive", "mid_tone:Tone", "mid_blend:Blend", "mid_level:Level" }, colour::mid, 4);
        section (p, "High", { "high_model:Model", "high_solo:Solo", "high_mute:Mute", "high_drive:Drive", "high_tone:Tone", "high_blend:Blend", "high_level:Level" }, colour::high, 4);
        section (p, "Amplifier", { "amp_model:Model", "amp_on:Amp On", "amp_gain:Gain", "amp_bass:Bass", "amp_mid:Mid", "amp_treble:Treble",
                                   "amp_presence:Presence", "amp_master:Master", "amp_character:Character" });
        section (p, "Cabinet", { "cab_a_ir:Cab A", "cab_b_ir:Cab B", "cab_on:Cab On", "cab_blend:Blend", "cab_a_level:Level A", "cab_b_level:Level B", "cab_output:Level" }, colour::accent, 4);
    }
    void refresh() override { spectrum.refresh(); }
    void resized() override
    {
        auto r = getLocalBounds();
        auto top = r.removeFromTop (216);
        sections[0]->setBounds (top.removeFromRight (150));
        top.removeFromRight (6);
        spectrum.setBounds (top);
        r.removeFromTop (6);
        auto bands = r.removeFromTop (236);
        const int w = (bands.getWidth() - 12) / 3;
        sections[1]->setBounds (bands.removeFromLeft (w)); bands.removeFromLeft (6);
        sections[2]->setBounds (bands.removeFromLeft (w)); bands.removeFromLeft (6);
        sections[3]->setBounds (bands);
        r.removeFromTop (6);
        sections[4]->setBounds (r.removeFromLeft (r.getWidth() * 3 / 5));
        r.removeFromLeft (6);
        sections[5]->setBounds (r);
    }
private:
    CrossoverDisplay spectrum;
};

class BandsPage final : public Page
{
public:
    explicit BandsPage (PluginProcessor& p)
    {
        const char* ids[3] = { "low", "mid", "high" };
        const juce::Colour cols[3] = { colour::low, colour::mid, colour::high };
        for (int i = 0; i < 3; ++i)
        {
            const juce::String b (ids[i]), t = b.toUpperCase();
            section (p, t + " drive", { b + "_model:Model", b + "_dist_on:Drive On", b + "_drive:Drive", b + "_character:Character", b + "_bias:Bias",
                                        b + "_tone:Tone", b + "_blend:Blend", b + "_dist_out:Output" }, cols[i], 6);
            section (p, t + " EQ and level", { b + "_eq_low:Low", b + "_eq_mid:Mid", b + "_eq_high:High", b + "_level:Level" }, cols[i], 4);
            section (p, t + " compressor", { b + "_comp_on:Comp On", b + "_comp_thresh:Thresh", b + "_comp_ratio:Ratio", b + "_comp_attack:Attack",
                                             b + "_comp_release:Release", b + "_comp_knee:Knee", b + "_comp_makeup:Makeup", b + "_comp_mix:Mix" }, cols[i], 4);
        }
        section (p, "Low-end engine", { "low_preserve:Clean Low", "amp_low:Low Via Amp", "sub_cut:Sub Cut", "sub_enhance:Enhance", "low_transient:Transient" }, colour::low);
        section (p, "Mid harmonics", { "mid_harmonics:Harmonics" }, colour::mid);
        section (p, "Attack and fizz", { "pick_attack:Pick", "fizz_amount:Fizz Ctrl", "fizz_freq:Fizz Freq" }, colour::high);
    }
    void resized() override
    {
        const int w = (getWidth() - 12) / 3;
        for (int i = 0; i < 3; ++i)
        {
            auto col = juce::Rectangle<int> (i * (w + 6), 0, w, getHeight());
            sections[i * 3]->setBounds (col.removeFromTop (160)); col.removeFromTop (6);
            sections[i * 3 + 1]->setBounds (col.removeFromTop (100)); col.removeFromTop (6);
            sections[i * 3 + 2]->setBounds (col.removeFromTop (230)); col.removeFromTop (6);
            sections[9 + i]->setBounds (col);
        }
    }
};

class DynamicsPage final : public Page
{
public:
    explicit DynamicsPage (PluginProcessor& p) : proc (p)
    {
        section (p, "Noise gate", { "gate_on:Gate On", "gate_thresh:Threshold", "gate_attack:Attack", "gate_hold:Hold", "gate_release:Release", "gate_range:Range", "gate_hyst:Hysteresis" });
        section (p, "Transient shaper", { "trans_attack:Attack", "trans_sustain:Sustain", "trans_sens:Sensitivity", "trans_out:Output" });
        section (p, "Compressor", { "comp_on:Comp On", "comp_thresh:Threshold", "comp_ratio:Ratio", "comp_attack:Attack", "comp_release:Release", "comp_knee:Knee",
                                    "comp_makeup:Makeup", "comp_mix:Mix", "comp_detector:Peak/RMS", "comp_rms:RMS Time", "comp_schp:SC HPF", "comp_link:Link" }, colour::accent, 6);
        section (p, "Limiter", { "limiter_on:Limiter On", "limiter_ceiling:Ceiling", "limiter_release:Release" });
        for (auto* m : { &gate, &low, &mid, &high, &comp, &lim }) addAndMakeVisible (m);
    }
    void refresh() override
    {
        auto& m = proc.engine().meters;
        gate.push (m.gateAtt); low.push (m.lowGr); mid.push (m.midGr); high.push (m.highGr); comp.push (m.compGr); lim.push (m.limGr);
    }
    void resized() override
    {
        auto r = getLocalBounds();
        auto top = r.removeFromTop (170);
        sections[0]->setBounds (top.removeFromLeft (top.getWidth() * 3 / 5)); top.removeFromLeft (6);
        sections[1]->setBounds (top);
        r.removeFromTop (6);
        auto middle = r.removeFromTop (260);
        sections[2]->setBounds (middle.removeFromLeft (middle.getWidth() * 3 / 4)); middle.removeFromLeft (6);
        sections[3]->setBounds (middle);
        r.removeFromTop (14);
        for (auto* m : { &gate, &low, &mid, &high, &comp, &lim }) m->setBounds (r.removeFromTop (22));
    }
private:
    PluginProcessor& proc;
    ReductionMeter gate { "Gate" }, low { "Low" }, mid { "Mid" }, high { "High" }, comp { "Comp" }, lim { "Limit" };
};

class CabPage final : public Page
{
public:
    explicit CabPage (PluginProcessor& p) : proc (p), display (p)
    {
        const char* ids[2] = { "a", "b" };
        for (int i = 0; i < 2; ++i)
        {
            const juce::String c = "cab_" + juce::String (ids[i]);
            section (p, "Cabinet " + juce::String (ids[i]).toUpperCase(), { c + "_ir:Factory IR", c + "_level:Level", c + "_tone:Mic Position", c + "_dist:Mic Distance" },
                     i == 0 ? colour::low : colour::mid);
            load[i].setButtonText ("Load WAV IR...");
            load[i].onClick = [this, i] { choose (i); };
            clear[i].setButtonText ("Use factory IR");
            clear[i].onClick = [this, i] { proc.setUserIr (i, {}); update(); };
            addAndMakeVisible (load[i]); addAndMakeVisible (clear[i]); addAndMakeVisible (file[i]);
        }
        section (p, "Cabinet bus", { "cab_on:Cab On", "amp_low:Low Via Cab", "cab_blend:A/B Blend", "cab_lowcut:Low Cut", "cab_highcut:High Cut", "cab_output:Level" });
        addAndMakeVisible (display);
        update();
    }
    void refresh() override { if (++ticks % 8 == 0) update(); }
    void resized() override
    {
        auto r = getLocalBounds();
        auto top = r.removeFromTop (230);
        const int w = (top.getWidth() - 6) / 2;
        for (int i = 0; i < 2; ++i)
        {
            auto col = top.removeFromLeft (w); top.removeFromLeft (6);
            auto buttons = col.removeFromBottom (28);
            file[i].setBounds (col.removeFromBottom (22));
            sections[i]->setBounds (col);
            load[i].setBounds (buttons.removeFromLeft (buttons.getWidth() / 2).reduced (3));
            clear[i].setBounds (buttons.reduced (3));
        }
        r.removeFromTop (6);
        sections[2]->setBounds (r.removeFromTop (170));
        r.removeFromTop (6);
        display.setBounds (r);
    }
private:
    void update()
    {
        for (int i = 0; i < 2; ++i)
        {
            const auto f = proc.userIrFile (i);
            file[i].setText (f == juce::File() ? "Factory impulse response"
                             : proc.userIrMissing (i) ? "MISSING: " + f.getFullPathName() + " (using factory IR)" : "User IR: " + f.getFileName(),
                             juce::dontSendNotification);
            file[i].setColour (juce::Label::textColourId, proc.userIrMissing (i) ? colour::high : colour::dim);
        }
        display.repaint();
    }
    void choose (int slot)
    {
        chooser = std::make_unique<juce::FileChooser> ("Load impulse response", proc.userIrFile (slot), "*.wav");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this, slot] (const juce::FileChooser& fc)
        {
            if (! fc.getResult().existsAsFile()) return;
            const auto r = proc.setUserIr (slot, fc.getResult());
            update();
            if (r.failed()) file[slot].setText (r.getErrorMessage(), juce::dontSendNotification);
        });
    }
    PluginProcessor& proc;
    IrDisplay display;
    juce::TextButton load[2], clear[2];
    juce::Label file[2];
    std::unique_ptr<juce::FileChooser> chooser;
    int ticks = 0;
};

class EqPage final : public Page
{
public:
    explicit EqPage (PluginProcessor& p) : display (p), bypass (p.apvts, "eq_bypass", "Bypass EQ")
    {
        addAndMakeVisible (display);
        addAndMakeVisible (bypass);
        addAndMakeVisible (reset);
        for (int i = 0; i < kEqBands; ++i)
        {
            const juce::String e = "eq" + juce::String (i + 1) + "_";
            auto& s = section (p, "Band " + juce::String (i + 1), { e + "type:Type", e + "on:Band On", e + "dyn:Dynamic", e + "freq:Freq", e + "gain:Gain",
                                                                   e + "q:Q", e + "thresh:Dyn Thresh", e + "range:Dyn Range" }, colour::mid, 5);
            s.setVisible (i == 0);
            auto* b = tabs.add (new juce::TextButton (juce::String (i + 1)));
            b->onClick = [this, i] { select (i); };
            addAndMakeVisible (b);
        }
        display.onSelect = [this] (int i) { select (i); };
        reset.onClick = [&p]
        {
            p.undo.beginNewTransaction ("Reset EQ");
            for (const auto& s : parameterSpecs())
                if (juce::String (s.id).startsWith ("eq"))
                    if (auto* q = p.apvts.getParameter (s.id)) q->setValueNotifyingHost (q->getDefaultValue());
        };
        select (0);
    }
    void refresh() override { display.refresh(); }
    void resized() override
    {
        auto r = getLocalBounds();
        display.setBounds (r.removeFromTop (r.getHeight() - 234));
        r.removeFromTop (6);
        auto row = r.removeFromTop (26);
        for (auto* b : tabs) b->setBounds (row.removeFromLeft (44).reduced (2, 0));
        bypass.setBounds (row.removeFromRight (100));
        reset.setBounds (row.removeFromRight (100).reduced (6, 0));
        r.removeFromTop (6);
        for (auto* s : sections) s->setBounds (r);
    }
private:
    void select (int i)
    {
        display.selected = i;
        for (int k = 0; k < sections.size(); ++k) sections[k]->setVisible (k == i);
        for (int k = 0; k < tabs.size(); ++k) tabs[k]->setToggleState (k == i, juce::dontSendNotification);
    }
    EqDisplay display;
    Toggle bypass;
    juce::TextButton reset { "Reset EQ" };
    juce::OwnedArray<juce::TextButton> tabs;
};

class ToolsPage final : public Page
{
public:
    explicit ToolsPage (PluginProcessor& p) : tuner (p)
    {
        section (p, "Engine", { "oversampling:Oversampling", "bypass:Bypass" });
        section (p, "Pitch transpose", { "transpose:Semitones" });
        section (p, "Output stage", { "mix_ready:Mix-Ready", "sat_amount:Saturation", "parallel_di:Parallel DI", "width:Width", "mono_below:Mono Below" });
        addAndMakeVisible (tuner);
    }
    void refresh() override { tuner.refresh(); }
    void resized() override
    {
        auto r = getLocalBounds();
        auto top = r.removeFromTop (170);
        sections[0]->setBounds (top.removeFromLeft (240)); top.removeFromLeft (6);
        sections[1]->setBounds (top.removeFromLeft (160)); top.removeFromLeft (6);
        sections[2]->setBounds (top);
        r.removeFromTop (6);
        tuner.setBounds (r);
    }
private:
    TunerDisplay tuner;
};
} // namespace sidb::ui
