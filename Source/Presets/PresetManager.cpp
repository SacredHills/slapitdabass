#include "PresetManager.h"
#include "FactoryPresets.h"
#include <map>

namespace sidb
{
static constexpr const char* kExtension = ".sidbpreset";

PresetManager::PresetManager (juce::AudioProcessorValueTreeState& s) : state (s) {}

juce::File PresetManager::userDirectory()
{
    const auto override = juce::SystemStats::getEnvironmentVariable ("SIDB_PRESET_DIR", {});
    if (override.isNotEmpty()) return juce::File (override);
   #if JUCE_MAC
    return juce::File::getSpecialLocation (juce::File::userHomeDirectory).getChildFile ("Library/Audio/Presets/SacredHills/SlapItDaBass");
   #else
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("SacredHills/SlapItDaBass/Presets");
   #endif
}

juce::File PresetManager::fileFor (const juce::String& name)
{
    return userDirectory().getChildFile (juce::File::createLegalFileName (name) + kExtension);
}

juce::StringArray PresetManager::favourites() const
{
    juce::StringArray f;
    f.addLines (userDirectory().getChildFile ("favourites.txt").loadFileAsString());
    f.removeEmptyStrings();
    return f;
}

void PresetManager::toggleFavourite (const PresetInfo& p)
{
    auto f = favourites();
    if (f.contains (p.name)) f.removeString (p.name); else f.add (p.name);
    userDirectory().createDirectory();
    userDirectory().getChildFile ("favourites.txt").replaceWithText (f.joinIntoString ("\n"));
}

std::vector<PresetInfo> PresetManager::list (const juce::String& search, const juce::String& category) const
{
    std::vector<PresetInfo> all;
    for (const auto& f : factoryPresets())
        all.push_back ({ f.name, f.category, {}, true, false });
    auto files = userDirectory().findChildFiles (juce::File::findFiles, false, juce::String ("*") + kExtension);
    files.sort();
    for (const auto& f : files)
        if (auto xml = juce::parseXML (f))
            if (xml->hasTagName ("SIDBPreset"))
                all.push_back ({ xml->getStringAttribute ("name", f.getFileNameWithoutExtension()),
                                 xml->getStringAttribute ("category", "User"), f, false, false });
    const auto fav = favourites();
    std::vector<PresetInfo> out;
    for (auto& p : all)
    {
        p.favourite = fav.contains (p.name);
        if (search.isNotEmpty() && ! p.name.containsIgnoreCase (search)) continue;
        if (category == "Favourites" && ! p.favourite) continue;
        if (category == "User" && p.factory) continue;
        if (category == "Factory" && ! p.factory) continue;
        if (category.isNotEmpty() && category != "All" && category != "Favourites" && category != "User" && category != "Factory"
            && p.category != category) continue;
        out.push_back (p);
    }
    return out;
}

juce::StringArray PresetManager::categories() const
{
    juce::StringArray c { "All", "Favourites", "Factory", "User" };
    for (const auto& p : list()) c.addIfNotAlreadyThere (p.category);
    return c;
}

void PresetManager::setValue (const juce::String& id, float value)
{
    if (auto* p = state.getParameter (id))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (value));
        p->endChangeGesture();
    }
}

std::unique_ptr<juce::XmlElement> PresetManager::capture (const juce::String& name, const juce::String& category) const
{
    auto xml = std::make_unique<juce::XmlElement> ("SIDBPreset");
    xml->setAttribute ("formatVersion", kFormatVersion);
    xml->setAttribute ("pluginVersion", SIDB_VERSION);
    xml->setAttribute ("name", name);
    xml->setAttribute ("category", category);
    for (const auto& s : parameterSpecs())
    {
        if (s.id == "bypass") continue;
        auto* e = xml->createNewChildElement ("PARAM");
        e->setAttribute ("id", juce::String (s.id));
        e->setAttribute ("value", (double) state.getRawParameterValue (s.id)->load());
    }
    if (getIrPath)
        for (int slot = 0; slot < 2; ++slot)
            if (const auto path = getIrPath (slot); path.isNotEmpty())
            {
                auto* e = xml->createNewChildElement ("IR");
                e->setAttribute ("slot", slot);
                e->setAttribute ("path", path);
            }
    return xml;
}

juce::Result PresetManager::apply (const juce::XmlElement& xml)
{
    if (! xml.hasTagName ("SIDBPreset")) return juce::Result::fail ("Not a Slap It Da Bass preset");
    state.undoManager->beginNewTransaction ("Load preset");

    // Unknown IDs are ignored and missing ones take defaults, so old and new versions interoperate.
    std::map<juce::String, float> values;
    for (auto* e : xml.getChildWithTagNameIterator ("PARAM"))
        values[e->getStringAttribute ("id")] = (float) e->getDoubleAttribute ("value");
    for (const auto& s : parameterSpecs())
    {
        if (s.id == "bypass") continue;
        const auto it = values.find (s.id);
        const float v = it != values.end() && std::isfinite (it->second) ? it->second : s.def;
        setValue (s.id, juce::jlimit (s.min, s.max, v));
    }
    if (setIrPath)
    {
        std::array<juce::String, 2> paths;
        for (auto* e : xml.getChildWithTagNameIterator ("IR"))
            paths[(size_t) juce::jlimit (0, 1, e->getIntAttribute ("slot"))] = e->getStringAttribute ("path");
        for (int slot = 0; slot < 2; ++slot) setIrPath (slot, paths[(size_t) slot]);
    }
    current = xml.getStringAttribute ("name", "Untitled");
    return juce::Result::ok();
}

juce::Result PresetManager::load (const PresetInfo& info)
{
    if (info.factory)
    {
        for (const auto& f : factoryPresets())
            if (info.name == f.name)
            {
                juce::XmlElement xml ("SIDBPreset");
                xml.setAttribute ("name", f.name);
                for (const auto& [id, v] : f.values)
                {
                    auto* e = xml.createNewChildElement ("PARAM");
                    e->setAttribute ("id", juce::String (id));
                    e->setAttribute ("value", (double) v);
                }
                // oversampling is a performance choice, not part of a factory sound
                const float os = state.getRawParameterValue ("oversampling")->load();
                const auto r = apply (xml);
                setValue ("oversampling", os);
                return r;
            }
        return juce::Result::fail ("Unknown factory preset");
    }
    if (auto xml = juce::parseXML (info.file)) return apply (*xml);
    return juce::Result::fail ("Could not read " + info.file.getFileName());
}

juce::Result PresetManager::loadByName (const juce::String& name)
{
    for (const auto& p : list())
        if (p.name == name) return load (p);
    return juce::Result::fail ("No preset named " + name);
}

juce::Result PresetManager::save (const juce::String& name, const juce::String& category, bool overwrite)
{
    const auto clean = name.trim();
    if (clean.isEmpty()) return juce::Result::fail ("Please enter a preset name");
    for (const auto& f : factoryPresets())
        if (clean.equalsIgnoreCase (f.name)) return juce::Result::fail ("That name belongs to a factory preset");
    const auto file = fileFor (clean);
    if (file.existsAsFile() && ! overwrite) return juce::Result::fail ("A preset with that name already exists");
    if (auto r = userDirectory().createDirectory(); r.failed()) return r;
    if (! capture (clean, category.isEmpty() ? "User" : category)->writeTo (file))
        return juce::Result::fail ("Could not write " + file.getFullPathName());
    current = clean;
    return juce::Result::ok();
}

juce::Result PresetManager::rename (const PresetInfo& info, const juce::String& newName)
{
    if (info.factory) return juce::Result::fail ("Factory presets cannot be renamed");
    auto xml = juce::parseXML (info.file);
    const auto clean = newName.trim();
    if (xml == nullptr || clean.isEmpty()) return juce::Result::fail ("Cannot rename this preset");
    const auto target = fileFor (clean);
    if (target != info.file && target.existsAsFile()) return juce::Result::fail ("A preset with that name already exists");
    xml->setAttribute ("name", clean);
    if (! xml->writeTo (target)) return juce::Result::fail ("Could not write the renamed preset");
    if (target != info.file) info.file.deleteFile();
    if (current == info.name) current = clean;
    return juce::Result::ok();
}

juce::Result PresetManager::remove (const PresetInfo& info)
{
    if (info.factory) return juce::Result::fail ("Factory presets cannot be deleted");
    return info.file.deleteFile() ? juce::Result::ok() : juce::Result::fail ("Could not delete the preset");
}

juce::Result PresetManager::importFile (const juce::File& source)
{
    auto xml = juce::parseXML (source);
    if (xml == nullptr || ! xml->hasTagName ("SIDBPreset")) return juce::Result::fail ("Not a Slap It Da Bass preset file");
    const auto base = xml->getStringAttribute ("name", source.getFileNameWithoutExtension());
    auto name = base;
    for (int i = 2; fileFor (name).existsAsFile(); ++i) name = base + " " + juce::String (i);   // never overwrite
    xml->setAttribute ("name", name);
    if (auto r = userDirectory().createDirectory(); r.failed()) return r;
    return xml->writeTo (fileFor (name)) ? juce::Result::ok() : juce::Result::fail ("Could not copy the preset");
}

juce::Result PresetManager::exportTo (const juce::File& target) const
{
    return capture (current, "User")->writeTo (target.withFileExtension (kExtension)) ? juce::Result::ok()
                                                                                      : juce::Result::fail ("Could not export");
}

void PresetManager::step (int delta)
{
    const auto all = list();
    if (all.empty()) return;
    int index = 0;
    for (int i = 0; i < (int) all.size(); ++i) if (all[(size_t) i].name == current) index = i;
    index = (index + delta + (int) all.size()) % (int) all.size();
    load (all[(size_t) index]);
}
} // namespace sidb
