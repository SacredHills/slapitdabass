#include "PluginProcessor/PluginProcessor.h"
#include "PluginEditor/PluginEditor.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <cstdio>

using namespace sidb;
static int failures = 0;
#define CHECK(cond, msg) do { if (! (cond)) { ++failures; std::printf ("  FAIL %s:%d %s : %s\n", __FILE__, __LINE__, #cond, juce::String (msg).toRawUTF8()); } } while (0)

static void setParam (PluginProcessor& p, const char* id, float v)
{
    auto* q = p.apvts.getParameter (id);
    q->setValueNotifyingHost (q->convertTo0to1 (v));
}
static float getParam (PluginProcessor& p, const char* id) { return p.apvts.getRawParameterValue (id)->load(); }

static juce::AudioBuffer<float> render (PluginProcessor& p, int channels, int block, int total)
{
    juce::AudioBuffer<float> out (channels, total);
    juce::MidiBuffer midi;
    double phase = 0;
    for (int pos = 0; pos < total; pos += block)
    {
        const int n = std::min (block, total - pos);
        juce::AudioBuffer<float> b (channels, n);
        for (int i = 0; i < n; ++i, phase += 2.0 * 3.14159265 * 55.0 / p.getSampleRate())
            for (int c = 0; c < channels; ++c) b.setSample (c, i, (float) (0.25 * std::sin (phase) + 0.08 * std::sin (phase * 9)));
        p.processBlock (b, midi);
        for (int c = 0; c < channels; ++c) out.copyFrom (c, pos, b, c, 0, n);
    }
    return out;
}

static bool configure (PluginProcessor& p, int in, int out, double fs, int block)
{
    juce::AudioProcessor::BusesLayout l;
    l.inputBuses.add (juce::AudioChannelSet::canonicalChannelSet (in));
    l.outputBuses.add (juce::AudioChannelSet::canonicalChannelSet (out));
    if (! p.setBusesLayout (l)) return false;
    p.setRateAndBufferSizeDetails (fs, block);
    p.prepareToPlay (fs, block);
    return true;
}

static void testLayoutsAndRates()
{
    PluginProcessor p;
    for (auto [in, out] : { std::pair { 1, 1 }, std::pair { 1, 2 }, std::pair { 2, 2 } })
        for (double fs : { 44100.0, 96000.0, 192000.0 })
            for (int block : { 1, 33, 512, 4096 })
            {
                CHECK (configure (p, in, out, fs, block), "layout rejected");
                auto audio = render (p, out, block, std::max (block, 2048));
                CHECK (audio.getMagnitude (0, audio.getNumSamples()) <= 1.0f, "over full scale");
                for (int i = 0; i < audio.getNumSamples(); ++i) if (! std::isfinite (audio.getSample (0, i))) { CHECK (false, "non-finite"); break; }
                if (audio.getNumSamples() >= 2048) CHECK (audio.getMagnitude (0, audio.getNumSamples()) > 0.01f, "silent output");
            }
    CHECK (! configure (p, 2, 1, 48000, 64), "stereo-in mono-out should be rejected");
}

static void testLatencyAndBypass()
{
    PluginProcessor p;
    configure (p, 2, 2, 48000, 256);
    for (int os = 0; os <= 4; ++os)
    {
        setParam (p, "oversampling", (float) os);
        p.prepareToPlay (48000, 256);
        const int reported = p.getLatencySamples();
        CHECK (reported == p.engine().latencyFor (p.currentParams()), "latency mismatch");
        setParam (p, "bypass", 1);
        p.prepareToPlay (48000, 256);
        juce::AudioBuffer<float> b (2, 2048);
        b.clear(); b.setSample (0, 0, 0.5f); b.setSample (1, 0, 0.5f);
        juce::MidiBuffer m;
        p.processBlock (b, m);
        CHECK (std::abs (b.getSample (0, reported) - 0.5f) < 1.0e-4f, "bypass is not delayed by the reported latency at os=" + juce::String (os));
        setParam (p, "bypass", 0);
    }
}

static void testStateRoundTrip()
{
    PluginProcessor a;
    juce::Random rng (5);
    for (const auto& s : parameterSpecs()) if (auto* q = a.apvts.getParameter (s.id)) q->setValueNotifyingHost (rng.nextFloat());
    juce::MemoryBlock data;
    a.getStateInformation (data);
    PluginProcessor b;
    b.setStateInformation (data.getData(), (int) data.getSize());
    for (const auto& s : parameterSpecs())
        CHECK (std::abs (getParam (a, s.id.c_str()) - getParam (b, s.id.c_str())) < 1.0e-3f * std::max (1.0f, std::abs (getParam (a, s.id.c_str()))), "state lost: " + juce::String (s.id));
    const char junk[] = "not a state";
    b.setStateInformation (junk, sizeof (junk));
}

static void testPresets (const juce::File& dir)
{
    PluginProcessor p;
    configure (p, 2, 2, 48000, 256);
    for (const auto& info : p.presets.list ({}, "Factory"))
    {
        CHECK (p.presets.load (info).wasOk(), "load " + info.name);
        CHECK (render (p, 2, 256, 8192).getMagnitude (0, 8192) > 0.001f, "silent preset " + info.name);
    }
    setParam (p, "mid_drive", 0.77f);
    CHECK (p.presets.save ("My Tone", "User", false).wasOk(), "save");
    CHECK (p.presets.save ("My Tone", "User", false).failed(), "must not overwrite silently");
    CHECK (p.presets.save ("Modern Djent", "User", true).failed(), "factory name protected");
    setParam (p, "mid_drive", 0.1f);
    CHECK (p.presets.loadByName ("My Tone").wasOk() && std::abs (getParam (p, "mid_drive") - 0.77f) < 1.0e-3f, "recall");
    auto mine = p.presets.list ("my to");
    CHECK (mine.size() == 1, "search");
    p.presets.toggleFavourite (mine[0]);
    CHECK (p.presets.list ({}, "Favourites").size() == 1, "favourites");
    CHECK (p.presets.rename (mine[0], "Renamed").wasOk(), "rename");
    const auto exported = dir.getChildFile ("export.sidbpreset");
    CHECK (p.presets.exportTo (exported).wasOk(), "export");
    CHECK (p.presets.importFile (exported).wasOk(), "import");
    CHECK (p.presets.list ({}, "User").size() >= 2, "import adds a preset");
    // a preset from another version: unknown parameter ignored, missing ones default
    dir.getChildFile ("presets/old.sidbpreset").replaceWithText ("<SIDBPreset name=\"Old\"><PARAM id=\"mid_drive\" value=\"0.5\"/><PARAM id=\"gone\" value=\"3\"/><PARAM id=\"amp_gain\" value=\"99\"/></SIDBPreset>");
    CHECK (p.presets.loadByName ("Old").wasOk(), "legacy preset");
    CHECK (std::abs (getParam (p, "amp_gain") - 1.0f) < 1.0e-4f, "out-of-range values are clamped");
    CHECK (std::abs (getParam (p, "out_gain")) < 1.0e-4f, "missing values default");
    for (const auto& info : p.presets.list ({}, "User")) CHECK (p.presets.remove (info).wasOk(), "delete");
}

static void testUserIr (const juce::File& dir)
{
    const auto file = dir.getChildFile ("ir.wav");
    {
        juce::AudioBuffer<float> ir (2, 4000);
        ir.clear(); ir.setSample (0, 0, 1.0f); ir.setSample (1, 3, 0.8f);
        juce::WavAudioFormat wav;
        std::unique_ptr<juce::OutputStream> stream = file.createOutputStream();
        auto writer = wav.createWriterFor (stream, juce::AudioFormatWriterOptions().withSampleRate (44100).withNumChannels (2).withBitsPerSample (24));
        CHECK (writer != nullptr && writer->writeFromAudioSampleBuffer (ir, 0, 4000), "write wav");
    }
    PluginProcessor a;
    configure (a, 2, 2, 96000, 256);
    CHECK (a.setUserIr (0, file).wasOk(), "load ir");
    CHECK (! a.loadedIr (0).right.empty() && a.loadedIr (0).sampleRate == 96000.0, "stereo + resampled");
    CHECK (a.setUserIr (1, dir.getChildFile ("nope.wav")).failed(), "reject missing file");
    juce::MemoryBlock data;
    a.getStateInformation (data);
    file.deleteFile();
    PluginProcessor b;
    configure (b, 2, 2, 48000, 256);
    b.setStateInformation (data.getData(), (int) data.getSize());
    CHECK (b.userIrMissing (0) && b.userIrFile (0) == file, "missing IR is reported and the path kept");
    CHECK (render (b, 2, 256, 8192).getMagnitude (0, 8192) > 0.001f, "falls back to factory IR");
}

static void testAbMorphUndo()
{
    PluginProcessor p;
    setParam (p, "mid_drive", 0.2f);
    p.copyToOtherSlot();
    p.selectSlot (1);
    setParam (p, "mid_drive", 0.8f);
    p.selectSlot (0);
    CHECK (std::abs (getParam (p, "mid_drive") - 0.2f) < 1.0e-3f, "slot A");
    p.selectSlot (1);
    CHECK (std::abs (getParam (p, "mid_drive") - 0.8f) < 1.0e-3f, "slot B");
    p.selectSlot (0);
    p.morph (0.5f);
    CHECK (std::abs (getParam (p, "mid_drive") - 0.5f) < 1.0e-3f, "morph midpoint");
}

static void collectIds (juce::Component& c, juce::StringArray& ids)
{
    if (c.getComponentID().isNotEmpty()) ids.addIfNotAlreadyThere (c.getComponentID());
    for (auto* child : c.getChildren()) collectIds (*child, ids);
}

/** Every parameter must be reachable in the editor. Also writes screenshots of each page. */
template <typename T>
static void findAll (juce::Component& c, std::vector<T*>& out)
{
    if (auto* t = dynamic_cast<T*> (&c)) out.push_back (t);
    for (auto* child : c.getChildren()) findAll (*child, out);
}

static juce::MouseEvent mouseAt (juce::Component& c, juce::Point<float> at)
{
    const auto now = juce::Time::getCurrentTime();
    return { juce::Desktop::getInstance().getMainMouseSource(), at, juce::ModifierKeys::leftButtonModifier,
             0.0f, 0.0f, 0.0f, 0.0f, 0.0f, &c, &c, now, at, now, 1, false };
}

static void testMicDrag (PluginProcessor& p, juce::Component& view)
{
    std::vector<sidb::ui::MicStage*> stages;
    findAll (view, stages);
    CHECK (stages.size() == 2, "two mic stages");
    if (stages.size() != 2) return;
    auto& stage = *stages[0];
    auto drag = [&] (juce::Point<float> to)
    {
        const auto from = stage.micPoint();
        stage.mouseDown (mouseAt (stage, from));
        stage.mouseDrag (mouseAt (stage, to));
        stage.mouseUp (mouseAt (stage, to));
    };
    const float otherPos = getParam (p, "cab_b_pos");
    // the mic stays under the pointer, in both directions
    for (const auto to : { juce::Point<float> (200.0f, 140.0f), juce::Point<float> (330.0f, 200.0f), juce::Point<float> (160.0f, 110.0f) })
    {
        drag (to);
        CHECK (stage.micPoint().getDistanceFrom (to) < 4.0f, "mic follows the pointer");
    }
    drag ({ (float) stage.getWidth(), (float) stage.getHeight() });
    CHECK (getParam (p, "cab_a_pos") > 0.99f && getParam (p, "cab_a_dist") > 0.99f, "drag to the far edge");
    drag ({ 0.0f, 0.0f });
    CHECK (getParam (p, "cab_a_pos") < 0.01f && getParam (p, "cab_a_dist") < 0.01f, "drag to centre, close");
    CHECK (std::abs (getParam (p, "cab_b_pos") - otherPos) < 1.0e-6f, "mic B must not move");
    stage.mouseDoubleClick (mouseAt (stage, {}));
    CHECK (std::abs (getParam (p, "cab_a_pos") - 0.3f) < 1.0e-3f && std::abs (getParam (p, "cab_a_dist") - 0.2f) < 1.0e-3f, "double-click reset");
}

static void testLevelDrag (PluginProcessor& p, juce::Component& view)
{
    std::vector<sidb::ui::CrossoverDisplay*> displays;
    findAll (view, displays);
    CHECK (displays.size() == 1, "one crossover display");
    if (displays.size() != 1) return;
    auto& d = *displays[0];
    CHECK (d.getHeight() > 340, "display takes about half the window");
    const char* ids[] = { "low_level", "mid_level", "high_level" };
    for (int band = 0; band < 3; ++band)
    {
        const float before = getParam (p, ids[band]);
        const float others = getParam (p, ids[(band + 1) % 3]);
        const auto from = d.nodePoint (band);
        const auto to = from.translated (0.0f, -40.0f);
        d.mouseDown (mouseAt (d, from));
        d.mouseDrag (mouseAt (d, to));
        d.mouseUp (mouseAt (d, to));
        CHECK (getParam (p, ids[band]) > before + 3.0f, "dragging up raises the level");
        CHECK (d.nodePoint (band).getDistanceFrom (to) < 3.0f, "point follows the pointer");
        CHECK (std::abs (getParam (p, ids[(band + 1) % 3]) - others) < 1.0e-6f, "other bands unchanged");
        d.mouseDoubleClick (mouseAt (d, d.nodePoint (band)));
        auto* q = p.apvts.getParameter (ids[band]);
        CHECK (std::abs (q->getValue() - q->getDefaultValue()) < 1.0e-4f, "double-click resets the level");
    }

    // free bands: every handle moves only its own frequency and level
    auto sideways = [&] (int band, float dx)
    {
        const char* fid[] = { "xover_low", "mid_center", "xover_high" };
        float before[3]; for (int i = 0; i < 3; ++i) before[i] = getParam (p, fid[i]);
        const auto from = d.nodePoint (band), to = from.translated (dx, 0.0f);
        d.mouseDown (mouseAt (d, from));
        d.mouseDrag (mouseAt (d, to));
        d.mouseUp (mouseAt (d, to));
        std::array<float, 3> ratio;
        for (int i = 0; i < 3; ++i) ratio[(size_t) i] = getParam (p, fid[i]) / before[i];
        return ratio;
    };
    { PluginProcessor fresh; CHECK (getParam (fresh, "band_mode") > 2.5f, "free bands are the default"); }
    CHECK (getParam (p, "band_mode") > 2.5f, "free bands selected for the drag test");
    for (int band = 0; band < 3; ++band)
        for (float dx : { -25.0f, 25.0f })
        {
            const auto r = sideways (band, dx);
            for (int i = 0; i < 3; ++i)
                if (i == band) CHECK (dx < 0 ? r[(size_t) i] < 0.97f : r[(size_t) i] > 1.03f, "handle moves its own frequency");
                else CHECK (std::abs (r[(size_t) i] - 1.0f) < 1.0e-4f, "other bands' frequencies stay put");
        }
}

/** Renders the real processor and returns how much the tone differs, ignoring overall level. */
static double toneChange (const char* id, float a, float b, const char* preset = "Modern Djent")
{
    auto one = [&] (float v)
    {
        PluginProcessor p;
        configure (p, 2, 2, 48000, 512);
        p.presets.loadByName (preset);
        auto* q = p.apvts.getParameter (id);
        q->setValueNotifyingHost (q->convertTo0to1 (v));
        p.syncCabinets();
        return render (p, 2, 512, 48000);
    };
    const auto x = one (a), y = one (b);
    double xy = 0, xx = 0, rr = 0, yy = 0;
    for (int i = 9600; i < x.getNumSamples(); ++i) { xy += x.getSample (0, i) * y.getSample (0, i); xx += x.getSample (0, i) * x.getSample (0, i); }
    for (int i = 9600; i < x.getNumSamples(); ++i)
    {
        const double e = y.getSample (0, i) - (xy / xx) * x.getSample (0, i);
        rr += e * e; yy += y.getSample (0, i) * y.getSample (0, i);
    }
    return std::sqrt (rr / yy);
}

static void testMicsAudible()
{
    // through the real processor: every mic control must change the tone, not just the level
    for (int m = 1; m < 7; ++m)
    {
        const auto c = toneChange ("cab_a_mic", 0, (float) m);
        std::printf ("    mic 0 -> %d: %.2f\n", m, c);
        CHECK (c > 0.2, "mic type barely audible");
    }
    const auto pos = toneChange ("cab_a_pos", 0, 1), dist = toneChange ("cab_a_dist", 0, 1);
    std::printf ("    position: %.2f\n    distance: %.2f\n", pos, dist);
    CHECK (pos > 0.4 && dist > 0.4, "position or distance barely audible");
}

static void testEditor (const juce::File& shots)
{
    PluginProcessor p;
    configure (p, 2, 2, 48000, 512);
    p.presets.loadByName ("Modern Djent");
    p.syncCabinets();
    std::unique_ptr<juce::AudioProcessorEditor> editor (p.createEditor());
    auto& view = dynamic_cast<PluginEditor&> (*editor).view();
    juce::StringArray ids;
    collectIds (view, ids);
    for (const auto& s : parameterSpecs()) CHECK (ids.contains (juce::String (s.id)), "no control for " + juce::String (s.id));
    render (p, 2, 512, 48000);
    view.showPage (0);
    p.apvts.getParameter ("band_mode")->setValueNotifyingHost (1.0f);    // factory presets use the linked crossover
    testLevelDrag (p, view);
    view.showPage (2);
    testMicDrag (p, view);
    p.presets.loadByName ("Modern Djent");
    // show a steep slope in the EQ screenshot
    auto* slope = p.apvts.getParameter ("eq1_slope");
    slope->setValueNotifyingHost (1.0f);
    CHECK (std::abs (getParam (p, "eq1_slope") - 3.0f) < 1.0e-3f, "48 dB/oct selectable");
    p.apvts.getParameter ("eq1_on")->setValueNotifyingHost (1.0f);
    shots.createDirectory();
    for (int i = 0; i <= view.numPages(); ++i)
    {
        if (i < view.numPages()) view.showPage (i); else { view.showPage (0); view.showBrowser(); }
        const auto image = view.createComponentSnapshot (view.getLocalBounds(), true, 1.0f);
        juce::PNGImageFormat png;
        auto file = shots.getChildFile ("page" + juce::String (i) + ".png");
        file.deleteFile();
        if (auto stream = file.createOutputStream()) CHECK (png.writeImageToStream (image, *stream), "png");
    }
    editor->setSize (590, 380);
    editor->setSize (2360, 1520);
}

int main()
{
    const juce::ScopedJuceInitialiser_GUI gui;
    const auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("sidb-tests");
    dir.deleteRecursively();
    dir.createDirectory();
   #if JUCE_WINDOWS
    _putenv_s ("SIDB_PRESET_DIR", dir.getChildFile ("presets").getFullPathName().toRawUTF8());
   #else
    setenv ("SIDB_PRESET_DIR", dir.getChildFile ("presets").getFullPathName().toRawUTF8(), 1);
   #endif
    auto run = [] (const char* name, const std::function<void()>& f)
    {
        const int before = failures;
        std::printf ("[ RUN  ] %s\n", name); std::fflush (stdout);
        f();
        std::printf ("[ %s ] %s\n", failures == before ? " OK " : "FAIL", name);
    };
    run ("layouts_rates_blocks", testLayoutsAndRates);
    run ("latency_and_bypass", testLatencyAndBypass);
    run ("state_round_trip", testStateRoundTrip);
    run ("presets", [&] { testPresets (dir); });
    run ("user_impulse_responses", [&] { testUserIr (dir); });
    run ("ab_and_morph", testAbMorphUndo);
    run ("cab_mics_audible", testMicsAudible);
    if (juce::Desktop::getInstance().getDisplays().getPrimaryDisplay() != nullptr)
        run ("editor_coverage_and_screenshots", [] { testEditor (juce::File::getCurrentWorkingDirectory().getChildFile ("ui-screenshots")); });
    else
        std::printf ("[ SKIP ] editor test: no display\n");
    std::printf ("\n%d failed checks\n", failures);
    return failures == 0 ? 0 : 1;
}
