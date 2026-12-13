// Renders the plugin editor offscreen to PNG files, after playing a few notes
// so the live views (orbs, Wolfram tablets, grain cloud) have something to show.
#include <juce_audio_utils/juce_audio_utils.h>
#include "../plugin/PluginProcessor.h"
#include "../plugin/PluginEditor.h"

int main(int argc, char** argv) {
    juce::ScopedJuceInitialiser_GUI gui;
    const juce::String outDir = argc > 1 ? argv[1] : ".";
    const int preset = argc > 2 ? juce::String(argv[2]).getIntValue() : 1;
    const bool openMatrix = argc > 3;
    KazgrunProcessor proc;
    proc.setPlayConfigDetails(0, 2, 48000.0, 512);
    proc.prepareToPlay(48000.0, 512);
    proc.loadPreset(preset);
    juce::AudioBuffer<float> buf(2, 512);
    std::unique_ptr<juce::AudioProcessorEditor> ed(proc.createEditor());
    ed->setSize(1600, 1000);
    for (int b = 0; b < 200; ++b) {
        juce::MidiBuffer midi;
        if (b == 0) for (int n : { 45, 52, 57, 60, 64 }) midi.addEvent(juce::MidiMessage::noteOn(1, n, 0.8f), 0);
        proc.processBlock(buf, midi);
        if (b % 8 == 0) { juce::MessageManager::getInstance()->runDispatchLoopUntil(5); }
    }
    const juce::String popups = openMatrix ? juce::String(argv[3]) : juce::String();
    for (auto& k : juce::StringArray::fromTokens(popups, ",", ""))
        if (auto* ke = dynamic_cast<KazgrunEditor*>(ed.get())) ke->openPopup(k);
    juce::MessageManager::getInstance()->runDispatchLoopUntil(300);
    auto img = ed->createComponentSnapshot(ed->getLocalBounds(), true, 1.0f);
    juce::File out(outDir + (openMatrix ? "/editor-" + popups.replace(",", "-") + ".png" : juce::String("/editor.png")));
    out.deleteFile();
    juce::FileOutputStream os(out);
    juce::PNGImageFormat().writeImageToStream(img, os);
    std::printf("wrote %s (%dx%d)\n", out.getFullPathName().toRawUTF8(), img.getWidth(), img.getHeight());
    return 0;
}
