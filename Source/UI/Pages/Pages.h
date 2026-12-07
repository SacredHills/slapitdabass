#pragma once
#include "../Components/Meters.h"
#include "../Displays/CabStage.h"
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
    void setControlEnabled (const juce::String& id, bool enabled)
    {
        for (auto* c : getChildren()) if (c->getComponentID() == id) c->setEnabled (enabled);
    }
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

/** One of the three big modules on the main screen. */
class BandModule final : public juce::Component
{
public:
    BandModule (PluginProcessor& p, juce::String t, juce::Colour c, const juce::String& band, bool compression)
        : title (std::move (t)), tint (c),
          proc (p), bandId (band), compressing (compression),
          power (p.apvts, band + (compression ? "_comp_on" : "_dist_on"), "ON"),
          solo (p.apvts, band + "_solo", "SOLO"), mute (p.apvts, band + "_mute", "MUTE"),
          big (p.apvts, band + (compression ? "_comp_thresh" : "_drive"), compression ? "THRESHOLD" : "DRIVE", c),
          second (p.apvts, band + (compression ? "_drive" : "_tone"), compression ? "SATURATE" : "TONE", c),
          level (p.apvts, band + "_level", "LEVEL", c)
    {
        if (! compression) model = std::make_unique<Choice> (p.apvts, band + "_model", "");
        for (auto* k : std::initializer_list<juce::Component*> { &power, &solo, &mute, &big, &second, &level }) addAndMakeVisible (k);
        if (model != nullptr) addAndMakeVisible (*model);
        if (compression) addAndMakeVisible (meter);
    }
    void refresh()
    {
        if (compressing)
            meter.push (proc.engine().meters.lowGr, proc.apvts.getRawParameterValue (bandId + "_comp_on")->load() > 0.5f);
    }
    void paint (juce::Graphics& g) override
    {
        drawPanel (g, getLocalBounds(), {});
        g.setColour (tint);
        g.fillRect (0, 0, getWidth(), 3);
        g.setFont (font (16.0f, true));
        g.setColour (colour::text);
        g.drawText (title, 0, 12, getWidth(), 22, juce::Justification::centred);
    }
    void resized() override
    {
        auto r = getLocalBounds().reduced (12);
        r.removeFromTop (28);
        auto row = r.removeFromTop (22);
        power.setBounds (row.removeFromLeft (40));
        mute.setBounds (row.removeFromRight (48));
        row.removeFromRight (4);
        solo.setBounds (row.removeFromRight (48));
        if (model != nullptr) model->setBounds (row.reduced (10, 0));
        auto knobs = r.withSizeKeepingCentre (std::min (330, r.getWidth()), std::min (126, r.getHeight()));
        if (compressing) meter.setBounds (knobs.removeFromLeft (38));
        const int side = knobs.getWidth() * 3 / 10;
        big.setBounds (knobs.removeFromLeft (knobs.getWidth() - 2 * side));
        second.setBounds (knobs.removeFromLeft (side).withTrimmedTop (14));
        level.setBounds (knobs.withTrimmedTop (14));
    }
private:
    juce::String title;
    juce::Colour tint;
    PluginProcessor& proc;
    const juce::String bandId;
    const bool compressing;
    CompressionMeter meter;
    Toggle power, solo, mute;
    Knob big, second, level;
    std::unique_ptr<Choice> model;
};

class TonePage final : public Page
{
public:
    explicit TonePage (PluginProcessor& p)
        : spectrum (p), mode (p.apvts, "band_mode", ""), slope (p.apvts, "xover_slope", ""),
          lowX (p.apvts, "xover_low", "Low"), midX (p.apvts, "mid_center", "Mid"), highX (p.apvts, "xover_high", "High"), proc (p),
          low (p, "LOW COMPRESSION", colour::low, "low", true), mid (p, "MID DISTORTION", colour::mid, "mid", false),
          high (p, "HIGH DISTORTION", colour::high, "high", false)
    {
        for (auto* c : std::initializer_list<juce::Component*> { &spectrum, &mode, &slope, &lowX, &midX, &highX, &low, &mid, &high }) addAndMakeVisible (c);
    }
    void refresh() override
    {
        spectrum.refresh(); low.refresh();
        const bool free = proc.apvts.getRawParameterValue ("band_mode")->load() < 0.5f;
        midX.setEnabled (free); slope.setEnabled (free);
    }
    void resized() override
    {
        auto r = getLocalBounds();
        spectrum.setBounds (r.removeFromTop (r.getHeight() * 3 / 5));
        r.removeFromTop (6);
        auto row = r.removeFromTop (24);
        mode.setBounds (row.removeFromLeft (130));
        row.removeFromLeft (8);
        slope.setBounds (row.removeFromLeft (130));
        row.removeFromLeft (8);
        highX.setBounds (row.removeFromRight (170));
        row.removeFromRight (8);
        midX.setBounds (row.removeFromRight (170));
        row.removeFromRight (8);
        lowX.setBounds (row.removeFromRight (170));
        row.removeFromLeft (0);
        r.removeFromTop (8);
        const int w = (r.getWidth() - 16) / 3;
        low.setBounds (r.removeFromLeft (w)); r.removeFromLeft (8);
        mid.setBounds (r.removeFromLeft (w)); r.removeFromLeft (8);
        high.setBounds (r);
    }
private:
    CrossoverDisplay spectrum;
    Choice mode, slope;
    NumberBox lowX, midX, highX;
    PluginProcessor& proc;
    BandModule low, mid, high;
};

class AmpPage final : public Page
{
public:
    explicit AmpPage (PluginProcessor& p)
        : model (p.apvts, "amp_model"), power (p.apvts, "amp_on", "AMP ON"), includeLow (p.apvts, "amp_low", "LOW BAND THROUGH AMP")
    {
        const std::pair<const char*, const char*> ids[] = { { "amp_gain", "GAIN" }, { "amp_bass", "BASS" }, { "amp_mid", "MID" }, { "amp_treble", "TREBLE" },
                                                            { "amp_presence", "PRESENCE" }, { "amp_character", "CHARACTER" }, { "amp_master", "MASTER" } };
        for (const auto& [id, name] : ids) addAndMakeVisible (knobs.add (new Knob (p.apvts, id, name)));
        for (auto* c : std::initializer_list<juce::Component*> { &model, &power, &includeLow }) addAndMakeVisible (c);
    }
    void paint (juce::Graphics& g) override
    {
        // a plain original faceplate
        const auto face = getLocalBounds().withSizeKeepingCentre (getWidth(), 300).toFloat();
        g.setColour (colour::panel);
        g.fillRoundedRectangle (face, 8.0f);
        g.setColour (colour::panelEdge);
        g.drawRoundedRectangle (face.reduced (0.5f), 8.0f, 1.5f);
        g.setColour (colour::accent);
        g.fillRect (face.getX() + 24, face.getY() + 76, face.getWidth() - 48, 2.0f);
        g.setColour (colour::text);
        g.setFont (font (24.0f, true));
        g.drawText (ampModelNames()[(size_t) juce::jlimit (0, 3, current)], face.withHeight (76), juce::Justification::centred);
    }
    void refresh() override
    {
        const int now = juce::roundToInt (parameterValue());
        if (now != current) { current = now; repaint(); }
    }
    void resized() override
    {
        auto face = getLocalBounds().withSizeKeepingCentre (getWidth(), 300);
        model.setBounds (face.getX(), face.getY() - 52, face.getWidth(), 36);
        auto row = face.reduced (20).withTrimmedTop (84).removeFromTop (130);
        const int w = row.getWidth() / knobs.size();
        for (auto* k : knobs) k->setBounds (row.removeFromLeft (w));
        auto buttons = face.reduced (24).removeFromBottom (30);
        power.setBounds (buttons.removeFromLeft (120));
        includeLow.setBounds (buttons.removeFromRight (220));
    }
    std::function<float()> parameterValue = [] { return 0.0f; };
private:
    ChoiceButtons model;
    Toggle power, includeLow;
    juce::OwnedArray<Knob> knobs;
    int current = 0;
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
            sections[i * 3]->setBounds (col.removeFromTop (140)); col.removeFromTop (6);
            sections[i * 3 + 1]->setBounds (col.removeFromTop (106)); col.removeFromTop (6);
            sections[i * 3 + 2]->setBounds (col.removeFromTop (214)); col.removeFromTop (6);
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

/** One cabinet and its virtual microphone. */
class MicColumn final : public juce::Component
{
public:
    MicColumn (PluginProcessor& p, int slotIndex)
        : proc (p), slot (slotIndex), id (slotIndex == 0 ? "cab_a_" : "cab_b_"),
          cabinet (p.apvts, id + "ir", slotIndex == 0 ? "Cabinet A" : "Cabinet B"), mic (p.apvts, id + "mic", slotIndex == 0 ? "Microphone A" : "Microphone B"), phase (p.apvts, id + "phase", "PHASE"),
          position (p.apvts, id + "pos", "Position", tint()), distance (p.apvts, id + "dist", "Distance", tint()),
          level (p.apvts, id + "level", "Level", tint()), pan (p.apvts, id + "pan", "Pan", tint()), stage (p, slotIndex)
    {
        for (auto* c : std::initializer_list<juce::Component*> { &cabinet, &mic, &phase, &position, &distance, &level, &pan, &stage, &load, &clear, &file })
            addAndMakeVisible (c);
        load.onClick = [this] { choose(); };
        clear.onClick = [this] { proc.setUserIr (slot, {}); update(); };
        file.setFont (font (11.5f));
        update();
    }
    void update()
    {
        const auto f = proc.userIrFile (slot);
        const bool user = f != juce::File() && ! proc.userIrMissing (slot);
        file.setText (f == juce::File() ? "Factory cabinet"
                      : proc.userIrMissing (slot) ? "MISSING: " + f.getFullPathName() + " (using factory)" : "Custom IR: " + f.getFileName(),
                      juce::dontSendNotification);
        file.setColour (juce::Label::textColourId, proc.userIrMissing (slot) ? colour::high : colour::dim);
        for (auto* c : std::initializer_list<juce::Component*> { &mic, &position, &distance }) c->setEnabled (! user);
        clear.setEnabled (f != juce::File());
        stage.repaint();
    }
    void resized() override
    {
        auto r = getLocalBounds();
        auto top = r.removeFromTop (40);
        cabinet.setBounds (top.removeFromLeft (top.getWidth() / 2).reduced (0, 0).withTrimmedRight (4));
        mic.setBounds (top.withTrimmedLeft (4));
        auto knobs = r.removeFromBottom (92);
        auto files = r.removeFromBottom (30);
        load.setBounds (files.removeFromLeft (110).reduced (0, 3));
        clear.setBounds (files.removeFromLeft (110).reduced (6, 3));
        file.setBounds (files);
        r.removeFromTop (4);
        stage.setBounds (r);
        phase.setBounds (knobs.removeFromRight (76).withSizeKeepingCentre (70, 26));
        const int w = knobs.getWidth() / 4;
        for (auto* k : std::initializer_list<Knob*> { &position, &distance, &level, &pan }) k->setBounds (knobs.removeFromLeft (w));
    }
private:
    juce::Colour tint() const { return slot == 0 ? colour::low : colour::mid; }
    void choose()
    {
        chooser = std::make_unique<juce::FileChooser> ("Load impulse response", proc.userIrFile (slot), "*.wav");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this] (const juce::FileChooser& fc)
        {
            if (! fc.getResult().existsAsFile()) return;
            const auto r = proc.setUserIr (slot, fc.getResult());
            update();
            if (r.failed()) file.setText (r.getErrorMessage(), juce::dontSendNotification);
        });
    }
    PluginProcessor& proc;
    const int slot;
    const juce::String id;
    Choice cabinet, mic;
    Toggle phase;
    Knob position, distance, level, pan;
    MicStage stage;
    juce::TextButton load { "Load IR..." }, clear { "Factory" };
    juce::Label file;
    std::unique_ptr<juce::FileChooser> chooser;
};

class CabPage final : public Page
{
public:
    explicit CabPage (PluginProcessor& p) : a (p, 0), b (p, 1), response (p)
    {
        addAndMakeVisible (a);
        addAndMakeVisible (b);
        section (p, "Mix", { "cab_on:Cab On", "amp_low:Low Via Cab", "cab_blend:A / B", "cab_lowcut:Low Cut", "cab_highcut:High Cut", "cab_output:Level" });
        addAndMakeVisible (response);
    }
    void refresh() override
    {
        ++ticks;
        if (ticks % 3 == 0) { a.update(); b.update(); }
        if (ticks % 8 == 0) response.repaint();
    }
    void resized() override
    {
        auto r = getLocalBounds();
        auto bottom = r.removeFromBottom (160);
        const int w = (r.getWidth() - 12) / 2;
        a.setBounds (r.removeFromLeft (w));
        b.setBounds (r.removeFromRight (w));
        bottom.removeFromTop (8);
        sections[0]->setBounds (bottom.removeFromLeft (w));
        bottom.removeFromLeft (12);
        response.setBounds (bottom);
    }
private:
    MicColumn a, b;
    IrDisplay response;
    int ticks = 0;
};

class EqPage final : public Page
{
public:
    explicit EqPage (PluginProcessor& p) : proc (p), display (p), bypass (p.apvts, "eq_bypass", "Bypass EQ")
    {
        addAndMakeVisible (display);
        addAndMakeVisible (bypass);
        addAndMakeVisible (reset);
        for (int i = 0; i < kEqBands; ++i)
        {
            const juce::String e = "eq" + juce::String (i + 1) + "_";
            auto& s = section (p, "Band " + juce::String (i + 1), { e + "type:Type", e + "slope:Slope", e + "on:Band On", e + "dyn:Dynamic", e + "freq:Freq", e + "gain:Gain",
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
    void refresh() override
    {
        display.refresh();
        // slope applies to pass filters; gain and dynamics to bell and shelves
        for (int i = 0; i < kEqBands; ++i)
        {
            const juce::String e = "eq" + juce::String (i + 1) + "_";
            const int type = juce::roundToInt (proc.apvts.getRawParameterValue (e + "type")->load());
            const bool pass = type == (int) FilterType::HighPass || type == (int) FilterType::LowPass;
            const bool hasGain = type <= (int) FilterType::HighShelf;
            sections[i]->setControlEnabled (e + "slope", pass);
            for (auto* n : { "gain", "dyn", "thresh", "range" }) sections[i]->setControlEnabled (e + n, hasGain);
        }
    }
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
    PluginProcessor& proc;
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
