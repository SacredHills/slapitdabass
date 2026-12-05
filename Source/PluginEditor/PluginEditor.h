#pragma once
#include "../UI/Components/PresetBrowser.h"
#include "../UI/Pages/Pages.h"

namespace sidb
{
/** Fixed-layout design surface; the editor scales it to any window size (and any DPI). */
class MainView final : public juce::Component, private juce::Timer
{
public:
    static constexpr int kWidth = 1180, kHeight = 820;
    explicit MainView (PluginProcessor&);
    ~MainView() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void showPage (int);
    int numPages() const noexcept { return pages.size(); }
    void showBrowser() { browser.open(); }

private:
    void timerCallback() override;

    PluginProcessor& proc;
    ui::LookAndFeel lookAndFeel;
    juce::TooltipWindow tooltips { this, 600 };

    juce::TextButton previous { "<" }, next { ">" }, presetName, saveButton { "Save" }, slotA { "A" }, slotB { "B" }, copySlot { "Copy" },
        undoButton { "Undo" }, redoButton { "Redo" }, settings { "Settings" };
    juce::Slider morph;
    juce::Label cpu;

    ui::Knob inGain, outGain, gateThresh, ceiling, transpose;
    ui::Toggle gateOn, limiterOn;
    ui::LevelMeter inMeter, outMeter;
    juce::Label gateLight;

    juce::OwnedArray<juce::TextButton> tabs, subTabs;
    juce::OwnedArray<ui::Page> pages;
    ui::PresetBrowser browser;
    int page = 0;
};

class PluginEditor final : public juce::AudioProcessorEditor
{
public:
    explicit PluginEditor (PluginProcessor&);
    void paint (juce::Graphics& g) override { g.fillAll (ui::colour::background); }
    void resized() override;
    MainView& view() noexcept { return main; }
private:
    MainView main;
};
} // namespace sidb
