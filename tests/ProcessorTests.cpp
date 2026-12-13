// Offline tests of the whole processor: every saturation type, oversampling,
// drive compensation, ducking, stereo width and state save/load.
// Links against the plugin's shared-code target.

#define CATCH_CONFIG_RUNNER
#include <catch2/catch_session.hpp>
#include <catch2/catch_test_macros.hpp>

#include "PluginProcessor.h"
#include "Presets.h"

#if JUCE_WINDOWS
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #include <windows.h>
#endif

using namespace access808;

namespace
{
    constexpr double sr = 48000.0;
    constexpr int block = 256;

    void setParam (Access808Processor& p, const char* id, float value)
    {
        auto* param = p.apvts.getParameter (id);
        REQUIRE (param != nullptr);
        param->setValueNotifyingHost (param->convertTo0to1 (value));
    }

    struct Result
    {
        std::vector<float> left, right;
        float rms() const
        {
            double sum = 0.0;
            for (auto s : left) sum += (double) s * s;
            return (float) std::sqrt (sum / (double) juce::jmax ((size_t) 1, left.size()));
        }
        float peak() const
        {
            float m = 0.0f;
            for (size_t i = 0; i < left.size(); ++i)
                m = juce::jmax (m, std::abs (left[i]), std::abs (right[i]));
            return m;
        }
        bool finite() const
        {
            for (size_t i = 0; i < left.size(); ++i)
                if (! std::isfinite (left[i]) || ! std::isfinite (right[i])) return false;
            return true;
        }
    };

    // Plays one note for `seconds`. `kick` fills the sidechain input with a
    // loud 50 Hz burst in the first 50 ms of every 250 ms.
    Result play (Access808Processor& p, float seconds, int note = 36, bool kick = false, int measureFromBlock = 8)
    {
        p.prepareToPlay (sr, block);
        juce::AudioBuffer<float> buffer (2, block);
        Result r;
        const int blocks = (int) (seconds * sr / block);
        int sample = 0;

        for (int b = 0; b < blocks; ++b)
        {
            buffer.clear();
            if (kick)
                for (int i = 0; i < block; ++i)
                {
                    const int t = (sample + i) % (int) (0.25 * sr);
                    const float v = t < (int) (0.05 * sr) ? 0.9f * std::sin (6.2831853f * 50.0f * (float) t / (float) sr) : 0.0f;
                    buffer.setSample (0, i, v);
                    buffer.setSample (1, i, v);
                }

            juce::MidiBuffer midi;
            if (b == 0)
                midi.addEvent (juce::MidiMessage::noteOn (1, note, (juce::uint8) 127), 0);

            p.processBlock (buffer, midi);

            if (b >= measureFromBlock)
                for (int i = 0; i < block; ++i)
                {
                    r.left.push_back (buffer.getSample (0, i));
                    r.right.push_back (buffer.getSample (1, i));
                }
            sample += block;
        }
        return r;
    }

    std::unique_ptr<Access808Processor> makeProcessor()
    {
        auto p = std::make_unique<Access808Processor>();
        p->setRateAndBufferSizeDetails (sr, block);
        setParam (*p, ids::sustain, 1.0f);
        setParam (*p, ids::clickLevel, 0.0f);
        return p;
    }
}

TEST_CASE ("Every saturation type gives finite, bounded output at full drive")
{
    for (int type = 0; type < 7; ++type)
        for (int os : { 0, 1 })
        {
            auto p = makeProcessor();
            setParam (*p, ids::saturationType, (float) type);
            setParam (*p, ids::oversampling, (float) os);
            setParam (*p, ids::drive, 36.0f);
            setParam (*p, ids::output, 0.0f);
            const auto r = play (*p, 0.5f);
            INFO ("type " << type << " oversampling " << os);
            REQUIRE (r.finite());
            REQUIRE (r.peak() < 4.0f);
            REQUIRE (r.rms() > 0.01f);
        }
}

TEST_CASE ("Drive compensation keeps loudness within a few dB")
{
    auto rmsAt = [] (float driveDb, bool comp)
    {
        auto p = makeProcessor();
        setParam (*p, ids::drive, driveDb);
        setParam (*p, ids::driveCompensation, comp ? 1.0f : 0.0f);
        setParam (*p, ids::output, 0.0f);
        return play (*p, 0.5f).rms();
    };

    const float clean = rmsAt (0.0f, true);
    const float hotComp = rmsAt (30.0f, true);
    const float hotRaw = rmsAt (30.0f, false);

    const float compDiffDb = std::abs (juce::Decibels::gainToDecibels (hotComp / clean));
    const float rawDiffDb  = std::abs (juce::Decibels::gainToDecibels (hotRaw / clean));
    INFO ("compensated " << compDiffDb << " dB, uncompensated " << rawDiffDb << " dB");
    REQUIRE (compDiffDb < 4.0f);
    REQUIRE (compDiffDb < rawDiffDb);
}

TEST_CASE ("Ducking lowers the 808 while the kick plays")
{
    auto withKick = [] (float amount)
    {
        auto p = makeProcessor();
        setParam (*p, ids::duckAmount, amount);
        setParam (*p, ids::duckThreshold, -12.0f);
        return play (*p, 1.0f, 36, true).rms();
    };

    const float dry = withKick (0.0f);
    const float ducked = withKick (1.0f);
    REQUIRE (ducked < dry * 0.8f);
}

TEST_CASE ("Stereo width keeps the mono sum identical to the centre")
{
    auto p = makeProcessor();
    setParam (*p, ids::stereoWidth, 1.0f);
    setParam (*p, ids::waveShape, 1.0f);
    setParam (*p, ids::drive, 18.0f);
    const auto wide = play (*p, 0.5f, 48);

    auto q = makeProcessor();
    setParam (*q, ids::stereoWidth, 0.0f);
    setParam (*q, ids::waveShape, 1.0f);
    setParam (*q, ids::drive, 18.0f);
    const auto narrow = play (*q, 0.5f, 48);

    double sideEnergy = 0.0, monoError = 0.0;
    for (size_t i = 0; i < wide.left.size(); ++i)
    {
        sideEnergy += std::abs (wide.left[i] - wide.right[i]);
        monoError  += std::abs ((wide.left[i] + wide.right[i]) - (narrow.left[i] + narrow.right[i]));
    }
    REQUIRE (sideEnergy > 1.0);     // it really is wider
    REQUIRE (monoError < 1.0e-3);   // and folds to mono exactly
}

TEST_CASE ("State and factory presets round-trip")
{
    auto p = makeProcessor();
    p->setCurrentProgram (4);
    setParam (*p, ids::glideTime, 333.0f);

    juce::MemoryBlock state;
    p->getStateInformation (state);

    auto q = std::make_unique<Access808Processor>();
    q->setStateInformation (state.getData(), (int) state.getSize());
    REQUIRE (q->apvts.getRawParameterValue (ids::glideTime)->load() == 333.0f);
    REQUIRE (q->getCurrentProgram() == 4);
    REQUIRE (q->presets.getCurrentName() == p->presets.getCurrentName());
}

TEST_CASE ("Decay Sync sets the decay as a note length at the tempo")
{
    // No play head in the test, so the tempo is the 120 BPM fallback: a 1/8
    // note is 250 ms. With sustain 0 the note is silent soon after that.
    auto tailRms = [] (int decaySyncIndex)
    {
        auto p = makeProcessor();
        setParam (*p, ids::sustain, 0.0f);
        setParam (*p, ids::decay, 3000.0f);
        setParam (*p, ids::decaySync, (float) decaySyncIndex);
        const auto r = play (*p, 0.5f, 36, false, 0);
        Result tail;
        const auto from = r.left.size() - (size_t) (0.1 * sr); // the last 100 ms, from 400 ms on
        tail.left.assign (r.left.begin() + (long) from, r.left.end());
        tail.right = tail.left;
        return tail.rms();
    };

    REQUIRE (tailRms (2) < 0.001f);            // 1/8 note: decayed
    REQUIRE (tailRms (0) > 0.05f);             // off: the 3 s decay is still loud
    REQUIRE (tailRms (2) < tailRms (0) * 0.01f);

    // Decay's value text says when Decay Sync replaces it.
    auto p = makeProcessor();
    auto* decay = p->apvts.getParameter (ids::decay);
    REQUIRE_FALSE (decay->getCurrentValueAsText().contains ("inactive"));
    setParam (*p, ids::decaySync, 4.0f);
    REQUIRE (decay->getCurrentValueAsText().contains ("inactive, Decay Sync is on"));
}

TEST_CASE ("User presets save over, export and import without overwriting")
{
    // A throwaway user folder, so the real presets are never touched.
    const auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory)
                         .getChildFile ("Access808PresetTest").getNonexistentSibling();
    PresetManager::setUserPresetDirectoryForTests (dir);
    struct Restore { juce::File d; ~Restore() { PresetManager::setUserPresetDirectoryForTests ({}); d.deleteRecursively(); } } restore { dir };

    auto p = makeProcessor();
    auto& pm = p->presets;
    auto glideTime = [&] { return p->apvts.getRawParameterValue (ids::glideTime)->load(); };

    setParam (*p, ids::glideTime, 200.0f);
    REQUIRE (pm.saveUser ("My 808", "Bass").isEmpty());
    const int idx = pm.indexOfDisplayName ("User - Bass - My 808");
    REQUIRE (idx >= 0);

    // Save writes over the selected user preset; factory presets refuse.
    setParam (*p, ids::glideTime, 400.0f);
    REQUIRE (pm.saveOver (idx).isEmpty());
    REQUIRE (pm.saveOver (0).isNotEmpty());
    setParam (*p, ids::glideTime, 50.0f);
    REQUIRE (pm.load (pm.indexOfDisplayName ("User - Bass - My 808")).isEmpty());
    REQUIRE (glideTime() == 400.0f);
    REQUIRE (pm.getExportName() == "My 808");

    // Export anywhere, then import it twice: the second copy gets a number.
    const auto exported = dir.getSiblingFile (dir.getFileName() + " export").getChildFile ("Shared 808.a808preset");
    struct RemoveExport { juce::File f; ~RemoveExport() { f.getParentDirectory().deleteRecursively(); } } removeExport { exported };
    REQUIRE (pm.exportTo (exported).isEmpty());
    REQUIRE (exported.existsAsFile());

    auto first = pm.importFiles ({ exported });
    REQUIRE (first.imported == 1);
    REQUIRE (first.firstDisplayName == "User - Shared 808");
    auto second = pm.importFiles ({ exported });
    REQUIRE (second.imported == 1);
    REQUIRE (second.firstDisplayName == "User - Shared 808 (2)");
    REQUIRE (pm.indexOfDisplayName ("User - Shared 808") >= 0);
    REQUIRE (pm.indexOfDisplayName ("User - Shared 808 (2)") >= 0);

    // A file that is not an Access808 preset is skipped and named.
    const auto junk = exported.getSiblingFile ("notes.a808preset");
    REQUIRE (junk.replaceWithText ("<NotAPreset/>"));
    auto bad = pm.importFiles ({ junk });
    REQUIRE (bad.imported == 0);
    REQUIRE (bad.failed == juce::StringArray { "notes.a808preset" });

    setParam (*p, ids::glideTime, 50.0f);
    REQUIRE (pm.load (pm.indexOfDisplayName ("User - Shared 808 (2)")).isEmpty());
    REQUIRE (glideTime() == 400.0f);
}

TEST_CASE ("Every factory preset renders cleanly")
{
    const int count = (int) getFactoryPresets().size();
    for (int i = 0; i < count; ++i)
    {
        auto p = std::make_unique<Access808Processor>();
        p->setRateAndBufferSizeDetails (sr, block);
        p->setCurrentProgram (i);
        const auto r = play (*p, 0.5f, 36, false, 0);
        INFO ("preset " << getFactoryPresets()[(size_t) i].name);
        REQUIRE (r.finite());
        REQUIRE (r.peak() < 2.0f);
        REQUIRE (r.peak() > 0.01f);
    }
}

// Outside REAPER the plugin window is often the only way to reach a setting,
// so every parameter must have its own control there.
TEST_CASE ("The editor has a control for every parameter")
{
    auto p = makeProcessor();
    std::unique_ptr<juce::AudioProcessorEditor> editor (p->createEditor());
    REQUIRE (editor != nullptr);

    juce::StringArray titles;
    std::function<void (juce::Component&)> collect = [&] (juce::Component& c)
    {
        if (dynamic_cast<juce::Slider*> (&c) != nullptr || dynamic_cast<juce::ComboBox*> (&c) != nullptr)
            titles.add (c.getTitle());
        for (auto* child : c.getChildren())
            collect (*child);
    };
    collect (*editor);

    for (auto* param : p->getParameters())
    {
        const auto name = param->getName (64);
        INFO ("parameter " << name);
        REQUIRE (titles.contains (name));
    }
}

// Hidden (run it by name): saves a picture of the editor, to check the layout
// without opening a host. Writes Access808-editor.png in the temp folder.
TEST_CASE ("Editor snapshot", "[.snapshot]")
{
    auto p = makeProcessor();
    std::unique_ptr<juce::AudioProcessorEditor> editor (p->createEditor());
    REQUIRE (editor != nullptr);
    const auto image = editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f);
    const auto file = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("Access808-editor.png");
    file.deleteFile();
    juce::FileOutputStream out (file);
    REQUIRE (juce::PNGImageFormat().writeImageToStream (image, out));
    WARN ("Saved " << file.getFullPathName() << " (" << editor->getWidth() << " x " << editor->getHeight() << ")");
}

// When the host moves focus into the plugin window (REAPER's F6), a control
// must get it: a screen reader reads nothing on the scroll area.
TEST_CASE ("Focusing the plugin window focuses a control")
{
    auto p = makeProcessor();
    std::unique_ptr<juce::AudioProcessorEditor> editor (p->createEditor());
    juce::Component wrapper; // like the VST3 wrapper's content component
    wrapper.setSize (editor->getWidth(), editor->getHeight());
    wrapper.addAndMakeVisible (*editor);
    wrapper.addToDesktop (0);
    wrapper.setVisible (true);
    auto* peer = wrapper.getPeer();
    REQUIRE (peer != nullptr);

    // First time: the first control, the preset list.
    peer->handleFocusGain();
    auto* focused = juce::Component::getCurrentlyFocusedComponent();
    REQUIRE (dynamic_cast<juce::ComboBox*> (focused) != nullptr);
    REQUIRE (focused->getTitle() == "Preset");

    // Back again after the host took focus away: the control used last.
    juce::Slider* slider = nullptr;
    std::function<void (juce::Component&)> find = [&] (juce::Component& c)
    {
        if (auto* s = dynamic_cast<juce::Slider*> (&c); s != nullptr && slider == nullptr)
            slider = s;
        for (auto* child : c.getChildren())
            find (*child);
    };
    find (*editor);
    REQUIRE (slider != nullptr);
    slider->grabKeyboardFocus();
    peer->handleFocusLoss();
    peer->handleFocusGain();
    REQUIRE (juce::Component::getCurrentlyFocusedComponent() == slider);

    wrapper.removeFromDesktop();
}

#if JUCE_WINDOWS
// The real Windows calls a host makes: SetFocus on the plugin's window, or on
// any child window inside it (the hidden speech window is one), must end on a
// control.
TEST_CASE ("Win32 focus on the plugin window or any child reaches a control")
{
    auto p = makeProcessor();
    std::unique_ptr<juce::AudioProcessorEditor> editor (p->createEditor());
    juce::Component wrapper;
    wrapper.setSize (editor->getWidth(), editor->getHeight());
    wrapper.addAndMakeVisible (*editor);
    wrapper.addToDesktop (0);
    wrapper.setVisible (true);
    editor->setVisible (false); // re-show, so the editor prepares its speech window while on screen
    editor->setVisible (true);

    const auto top = static_cast<HWND> (wrapper.getWindowHandle());
    REQUIRE (top != nullptr);

    std::vector<HWND> windows { top };
    EnumChildWindows (top, [] (HWND h, LPARAM l) -> BOOL
    {
        reinterpret_cast<std::vector<HWND>*> (l)->push_back (h);
        return TRUE;
    }, reinterpret_cast<LPARAM> (&windows));
    INFO ("windows: " << windows.size());

    for (auto h : windows)
    {
        wchar_t cls[128] {};
        GetClassNameW (h, cls, 128);
        INFO ("SetFocus on " << juce::String (cls));
        SetFocus (nullptr);
        SetFocus (h);
        auto* focused = juce::Component::getCurrentlyFocusedComponent();
        REQUIRE (focused != nullptr);
        REQUIRE ((dynamic_cast<juce::ComboBox*> (focused) != nullptr || dynamic_cast<juce::Slider*> (focused) != nullptr));
        REQUIRE (GetFocus() == top);
    }
    wrapper.removeFromDesktop();
}
#endif

int main (int argc, char* argv[])
{
    juce::ScopedJuceInitialiser_GUI juce;
    return Catch::Session().run (argc, argv);
}
