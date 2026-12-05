#pragma once
#include "../../PluginProcessor/PluginProcessor.h"
#include "../Theme/Theme.h"

namespace sidb::ui
{
class PresetBrowser final : public juce::Component, private juce::ListBoxModel
{
public:
    explicit PresetBrowser (PluginProcessor& p) : proc (p)
    {
        search.setTextToShowWhenEmpty ("Search presets", colour::dim);
        search.onTextChange = [this] { refresh(); };
        category.onChange = [this] { refresh(); };
        name.setTextToShowWhenEmpty ("Preset name", colour::dim);
        listBox.setModel (this);
        listBox.setRowHeight (24);
        for (auto* c : std::initializer_list<juce::Component*> { &search, &category, &listBox, &name, &save, &saveAs, &rename, &remove, &favourite, &import, &exportButton, &close, &status })
            addAndMakeVisible (c);

        save.onClick = [this] { report (proc.presets.save (proc.presets.currentName(), "User", true)); };
        saveAs.setTooltip ("Saves into the category selected above");
        saveAs.onClick = [this]
        {
            const auto c = category.getText();
            const bool filter = c == "All" || c == "Favourites" || c == "Factory" || c == "Init";
            report (proc.presets.save (name.getText(), filter ? juce::String ("User") : c, false));
        };
        rename.onClick = [this] { if (auto* s = selected()) report (proc.presets.rename (*s, name.getText())); };
        favourite.onClick = [this] { if (auto* s = selected()) { proc.presets.toggleFavourite (*s); refresh(); } };
        remove.onClick = [this]
        {
            auto* s = selected();
            if (s == nullptr) return;
            const auto info = *s;
            juce::AlertWindow::showAsync (juce::MessageBoxOptions().withTitle ("Delete preset").withMessage ("Delete \"" + info.name + "\"? This cannot be undone.")
                                              .withButton ("Delete").withButton ("Cancel").withAssociatedComponent (this),
                                          [safe = juce::Component::SafePointer<PresetBrowser> (this), info] (int r)
                                          { if (safe != nullptr && r == 1) safe->report (safe->proc.presets.remove (info)); });
        };
        import.onClick = [this]
        {
            chooser = std::make_unique<juce::FileChooser> ("Import preset", juce::File(), "*.sidbpreset");
            chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                                  [this] (const juce::FileChooser& fc) { if (fc.getResult().existsAsFile()) report (proc.presets.importFile (fc.getResult())); });
        };
        exportButton.onClick = [this]
        {
            chooser = std::make_unique<juce::FileChooser> ("Export current sound", juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
                                                                                       .getChildFile (proc.presets.currentName() + ".sidbpreset"), "*.sidbpreset");
            chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting,
                                  [this] (const juce::FileChooser& fc) { if (fc.getResult() != juce::File()) report (proc.presets.exportTo (fc.getResult())); });
        };
        close.onClick = [this] { setVisible (false); };
    }

    void open()
    {
        const auto keep = category.getText();
        category.clear (juce::dontSendNotification);
        category.addItemList (proc.presets.categories(), 1);
        category.setText (keep.isEmpty() ? "All" : keep, juce::dontSendNotification);
        refresh();
        setVisible (true);
        toFront (true);
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (colour::background.withAlpha (0.97f));
        drawPanel (g, getLocalBounds().reduced (6), "Preset browser");
    }
    void resized() override
    {
        auto r = getLocalBounds().reduced (18);
        r.removeFromTop (18);
        auto top = r.removeFromTop (28);
        close.setBounds (top.removeFromRight (80));
        category.setBounds (top.removeFromRight (180).reduced (6, 0));
        search.setBounds (top);
        auto bottom = r.removeFromBottom (28);
        status.setBounds (r.removeFromBottom (22));
        r.removeFromTop (6);
        listBox.setBounds (r);
        name.setBounds (bottom.removeFromLeft (240));
        for (auto* b : { &saveAs, &save, &rename, &favourite, &remove, &import, &exportButton })
            b->setBounds (bottom.removeFromLeft (96).reduced (4, 0));
    }
    std::function<void()> onChange;

private:
    int getNumRows() override { return (int) items.size(); }
    void paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool isSelected) override
    {
        if (row >= (int) items.size()) return;
        const auto& p = items[(size_t) row];
        if (isSelected) g.fillAll (colour::accent.withAlpha (0.35f));
        g.setFont (font (13.0f, p.name == proc.presets.currentName()));
        g.setColour (colour::text);
        g.drawText ((p.favourite ? juce::String::fromUTF8 ("\xe2\x98\x85 ") : juce::String()) + p.name, 10, 0, w - 220, h, juce::Justification::centredLeft);
        g.setColour (colour::dim);
        g.drawText (p.category + (p.factory ? "  |  Factory" : "  |  User"), w - 220, 0, 210, h, juce::Justification::centredRight);
    }
    void selectedRowsChanged (int row) override { if (row >= 0 && row < (int) items.size()) name.setText (items[(size_t) row].name, false); }
    void listBoxItemClicked (int row, const juce::MouseEvent&) override
    {
        if (row < (int) items.size()) report (proc.presets.load (items[(size_t) row]), false);
    }
    PresetInfo* selected()
    {
        const int r = listBox.getSelectedRow();
        return r >= 0 && r < (int) items.size() ? &items[(size_t) r] : nullptr;
    }
    void refresh()
    {
        items = proc.presets.list (search.getText(), category.getText());
        listBox.updateContent();
        listBox.repaint();
    }
    void report (const juce::Result& r, bool reload = true)
    {
        status.setText (r.wasOk() ? juce::String() : r.getErrorMessage(), juce::dontSendNotification);
        if (reload) refresh(); else listBox.repaint();
        if (onChange) onChange();
    }

    PluginProcessor& proc;
    juce::TextEditor search, name;
    juce::ComboBox category;
    juce::ListBox listBox;
    juce::TextButton save { "Save" }, saveAs { "Save As" }, rename { "Rename" }, remove { "Delete" }, favourite { "Favourite" },
        import { "Import" }, exportButton { "Export" }, close { "Close" };
    juce::Label status;
    std::vector<PresetInfo> items;
    std::unique_ptr<juce::FileChooser> chooser;
};
} // namespace sidb::ui
