#include "PluginEditor.h"

namespace sidb
{
using namespace ui;

MainView::MainView (PluginProcessor& p)
    : proc (p),
      inGain (p.apvts, "in_gain", "Input"), outGain (p.apvts, "out_gain", "Output"),
      gateThresh (p.apvts, "gate_thresh", "Gate Thresh"), ceiling (p.apvts, "limiter_ceiling", "Ceiling"),
      transpose (p.apvts, "transpose", "Transpose"),
      gateOn (p.apvts, "gate_on", "Gate"), limiterOn (p.apvts, "limiter_on", "Limiter"),
      browser (p)
{
    setLookAndFeel (&lookAndFeel);
    for (auto* c : std::initializer_list<juce::Component*> { &previous, &next, &presetName, &saveButton, &slotA, &slotB, &copySlot, &undoButton, &redoButton,
                                                            &settings, &morph, &cpu, &inGain, &outGain, &gateThresh, &ceiling, &transpose, &gateOn,
                                                            &limiterOn, &inMeter, &outMeter, &gateLight })
        addAndMakeVisible (c);

    previous.onClick = [this] { proc.presets.step (-1); };
    next.onClick = [this] { proc.presets.step (1); };
    presetName.onClick = [this] { browser.open(); };
    presetName.setTooltip ("Open the preset browser");
    saveButton.setTooltip ("Save the current user preset, or open the browser to name a new one");
    saveButton.onClick = [this]
    {
        if (proc.presets.save (proc.presets.currentName(), "User", true).failed()) browser.open();
    };
    slotA.onClick = [this] { proc.selectSlot (0); };
    slotB.onClick = [this] { proc.selectSlot (1); };
    copySlot.setTooltip ("Copy the current sound to the other A/B slot");
    copySlot.onClick = [this] { proc.copyToOtherSlot(); };
    undoButton.onClick = [this] { proc.undo.undo(); };
    redoButton.onClick = [this] { proc.undo.redo(); };

    morph.setSliderStyle (juce::Slider::LinearHorizontal);
    morph.setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
    morph.setRange (0.0, 1.0);
    morph.setTooltip ("Morph between the sounds in slot A and slot B");
    morph.onDragStart = [this] { proc.undo.beginNewTransaction ("Morph"); };
    morph.onValueChange = [this] { proc.morph ((float) morph.getValue()); };

    settings.onClick = [this]
    {
        juce::PopupMenu m, size, os;
        auto* editor = findParentComponentOfClass<juce::AudioProcessorEditor>();
        for (int percent : { 75, 100, 125, 150, 200 })
            size.addItem (juce::String (percent) + "%", [editor = juce::Component::SafePointer<juce::AudioProcessorEditor> (editor), percent]
                          { if (editor != nullptr) editor->setSize (kWidth * percent / 100, kHeight * percent / 100); });
        auto* param = proc.apvts.getParameter ("oversampling");
        const auto choices = param->getAllValueStrings();
        for (int i = 0; i < choices.size(); ++i)
            os.addItem (choices[i], true, juce::roundToInt (param->convertFrom0to1 (param->getValue())) == i,
                        [param, i] { param->setValueNotifyingHost (param->convertTo0to1 ((float) i)); });
        m.addSubMenu ("Window size", size);
        m.addSubMenu ("Oversampling", os);
        m.addSeparator();
        m.addItem ("Version " SIDB_VERSION, false, false, [] {});
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&settings));
    };

    cpu.setJustificationType (juce::Justification::centredRight);
    cpu.setFont (font (11.5f));
    cpu.setColour (juce::Label::textColourId, colour::dim);
    gateLight.setJustificationType (juce::Justification::centred);
    gateLight.setFont (font (11.0f, true));

    pages.add (new MainPage (proc));
    pages.add (new BandsPage (proc));
    pages.add (new DynamicsPage (proc));
    pages.add (new CabPage (proc));
    pages.add (new EqPage (proc));
    pages.add (new ToolsPage (proc));
    const char* names[] = { "MAIN", "BANDS", "DYNAMICS", "CABINET", "EQ", "TUNER & TOOLS" };
    for (int i = 0; i < pages.size(); ++i)
    {
        addChildComponent (pages[i]);
        auto* t = tabs.add (new juce::TextButton (names[i]));
        t->onClick = [this, i] { showPage (i); };
        addAndMakeVisible (t);
    }
    addChildComponent (browser);
    setSize (kWidth, kHeight);
    showPage (0);
    timerCallback();
    startTimerHz (30);
}

MainView::~MainView() { stopTimer(); setLookAndFeel (nullptr); }

void MainView::showPage (int index)
{
    page = juce::jlimit (0, pages.size() - 1, index);
    for (int i = 0; i < pages.size(); ++i)
    {
        pages[i]->setVisible (i == page);
        tabs[i]->setToggleState (i == page, juce::dontSendNotification);
    }
    pages[page]->refresh();
}

void MainView::timerCallback()
{
    auto& m = proc.engine().meters;
    inMeter.push (m.input.exchange (0.0f));
    outMeter.push (m.output.exchange (0.0f));
    const bool gating = proc.apvts.getRawParameterValue ("gate_on")->load() > 0.5f;
    gateLight.setText (! gating ? "OFF" : m.gateOpen ? "OPEN" : "CLOSED", juce::dontSendNotification);
    gateLight.setColour (juce::Label::textColourId, ! gating ? colour::dim : m.gateOpen ? colour::ok : colour::high);
    presetName.setButtonText (proc.presets.currentName());
    slotA.setToggleState (proc.activeSlot() == 0, juce::dontSendNotification);
    slotB.setToggleState (proc.activeSlot() == 1, juce::dontSendNotification);
    undoButton.setEnabled (proc.undo.canUndo());
    redoButton.setEnabled (proc.undo.canRedo());
    const double fs = proc.engine().sampleRate();
    cpu.setText ("CPU " + juce::String (proc.cpuLoad() * 100.0f, 1) + "%   Latency " + juce::String (proc.getLatencySamples() * 1000.0 / fs, 1) + " ms",
                 juce::dontSendNotification);
    pages[page]->refresh();
}

void MainView::paint (juce::Graphics& g)
{
    g.fillAll (colour::background);
    g.setColour (colour::panel);
    g.fillRect (0, 0, kWidth, 52);
    g.setColour (colour::accent);
    g.fillRect (0, 51, kWidth, 1);
    // original mark: three bars for the three bands
    g.setColour (colour::low);  g.fillRect (14, 28, 6, 12);
    g.setColour (colour::mid);  g.fillRect (22, 20, 6, 20);
    g.setColour (colour::high); g.fillRect (30, 12, 6, 28);
    g.setColour (colour::text);
    g.setFont (font (19.0f, true));
    g.drawText ("SLAP IT DA BASS", 44, 8, 190, 22, juce::Justification::centredLeft);
    g.setColour (colour::dim);
    g.setFont (font (10.0f));
    g.drawText ("MODERN BASS PROCESSOR", 45, 30, 190, 12, juce::Justification::centredLeft);
    drawPanel (g, { 8, 60, 96, kHeight - 68 }, "Input");
    drawPanel (g, { kWidth - 104, 60, 96, kHeight - 68 }, "Output");
}

void MainView::resized()
{
    auto header = juce::Rectangle<int> (240, 12, kWidth - 248, 28);
    previous.setBounds (header.removeFromLeft (28));
    presetName.setBounds (header.removeFromLeft (220).reduced (3, 0));
    next.setBounds (header.removeFromLeft (28));
    saveButton.setBounds (header.removeFromLeft (56).reduced (4, 0));
    header.removeFromLeft (10);
    slotA.setBounds (header.removeFromLeft (30));
    morph.setBounds (header.removeFromLeft (90));
    slotB.setBounds (header.removeFromLeft (30));
    copySlot.setBounds (header.removeFromLeft (52).reduced (3, 0));
    header.removeFromLeft (10);
    undoButton.setBounds (header.removeFromLeft (52));
    redoButton.setBounds (header.removeFromLeft (52).reduced (3, 0));
    settings.setBounds (header.removeFromRight (76));
    cpu.setBounds (header);

    inMeter.setBounds (34, 84, 44, 280);
    inGain.setBounds (16, 374, 80, 88);
    gateOn.setBounds (22, 472, 68, 24);
    gateLight.setBounds (16, 498, 80, 16);
    gateThresh.setBounds (16, 518, 80, 88);
    transpose.setBounds (16, 620, 80, 88);

    outMeter.setBounds (kWidth - 78, 84, 44, 280);
    outGain.setBounds (kWidth - 96, 374, 80, 88);
    limiterOn.setBounds (kWidth - 90, 472, 68, 24);
    ceiling.setBounds (kWidth - 96, 518, 80, 88);

    auto centre = juce::Rectangle<int> (112, 60, kWidth - 224, kHeight - 68);
    auto row = centre.removeFromTop (26);
    for (auto* t : tabs) t->setBounds (row.removeFromLeft (t == tabs.getLast() ? 130 : 100).reduced (1, 0));
    centre.removeFromTop (6);
    for (auto* pg : pages) pg->setBounds (centre);
    browser.setBounds (centre);
}

PluginEditor::PluginEditor (PluginProcessor& p) : juce::AudioProcessorEditor (p), main (p)
{
    addAndMakeVisible (main);
    setResizable (true, true);
    setResizeLimits (MainView::kWidth * 3 / 4, MainView::kHeight * 3 / 4, MainView::kWidth * 2, MainView::kHeight * 2);
    getConstrainer()->setFixedAspectRatio ((double) MainView::kWidth / MainView::kHeight);
    const int w = (int) p.apvts.state.getProperty ("editorWidth", MainView::kWidth);
    setSize (w, w * MainView::kHeight / MainView::kWidth);
}

void PluginEditor::resized()
{
    const float scale = (float) getWidth() / (float) MainView::kWidth;
    main.setTransform (juce::AffineTransform::scale (scale));
    static_cast<PluginProcessor&> (processor).apvts.state.setProperty ("editorWidth", getWidth(), nullptr);
}
} // namespace sidb
