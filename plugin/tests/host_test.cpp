// SPDX-License-Identifier: GPL-3.0-only
// The built VST3 as a host sees it: loaded, played with breath, saved and reopened, its window drawn.
//   host_test EVI.vst3
#include <cstdio>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

static int fails;
static void check(bool ok, const char* what, double got) { std::printf("%s %s (%.4g)\n", ok ? "ok  " : "FAIL", what, got); fails += !ok; }

static float play(juce::AudioPluginInstance& p, int blocks, bool start, int breath) {
    juce::AudioBuffer<float> b(2, 256);
    float level = 0;
    for (int i = 0; i < blocks; ++i) {
        juce::MidiBuffer m;
        if (i == 0) {
            m.addEvent(juce::MidiMessage::controllerEvent(1, 2, breath), 0);
            if (start) m.addEvent(juce::MidiMessage::noteOn(1, 69, juce::uint8(100)), 0);
        }
        b.clear();
        p.processBlock(b, m);
        level = b.getRMSLevel(0, 0, 256);
    }
    return level;
}

int main(int argc, char** argv) {
    juce::ScopedJuceInitialiser_GUI init;
    if (argc < 2) return 2;
    juce::AudioPluginFormatManager fm;
    juce::addDefaultFormatsToManager(fm);
    juce::OwnedArray<juce::PluginDescription> found;
    for (auto* f : fm.getFormats()) f->findAllTypesForFile(found, argv[1]);
    if (found.isEmpty()) { std::printf("FAIL no plugin in %s\n", argv[1]); return 1; }
    juce::String err;
    auto a = fm.createPluginInstance(*found[0], 48000.0, 256, err), b = fm.createPluginInstance(*found[0], 48000.0, 256, err);
    if (!a || !b) { std::printf("FAIL %s\n", err.toRawUTF8()); return 1; }
    std::printf("     %s %s, delay reported %d samples\n", a->getName().toRawUTF8(), found[0]->version.toRawUTF8(), a->getLatencySamples());
    for (auto* p : {a.get(), b.get()}) p->prepareToPlay(48000.0, 256);
    check(play(*a, 100, true, 0) < 1e-4f, "a note with no breath is silent", 0);
    const float loud = play(*a, 200, false, 100), soft = play(*a, 200, false, 10);
    check(loud > 0.01f, "breath (CC2) sounds it", loud);
    check(soft < 0.7f * loud, "less breath is quieter", soft);
    juce::MemoryBlock state;
    a->getStateInformation(state);
    b->setStateInformation(state.getData(), int(state.getSize()));
    const float again = play(*b, 200, true, 100);
    check(std::abs(again / loud - 1.0f) < 0.25f, "a reopened project plays as loud", again);
    {
        std::unique_ptr<juce::AudioProcessorEditor> ed(a->createEditorAndMakeActive());
        check(ed != nullptr, "it has a window", ed ? ed->getWidth() : 0);
        if (ed) {
            juce::DocumentWindow w("host_test", juce::Colours::black, 0);
            w.setContentNonOwned(ed.get(), true);
            w.setVisible(true);
            for (int i = 0; i < 25; ++i) { play(*a, 20, i == 0, 90); juce::MessageManager::getInstance()->runDispatchLoopUntil(100); }
            w.clearContentComponent();
            a->editorBeingDeleted(ed.get());
        }
    }
    a.reset();
    b.reset();
    std::printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
