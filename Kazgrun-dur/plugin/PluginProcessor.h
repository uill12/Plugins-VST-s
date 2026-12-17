#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Engine.h"
#include <array>
#include <vector>
#include <map>
#include <atomic>

class KazgrunProcessor : public juce::AudioProcessor {
public:
    KazgrunProcessor();
    ~KazgrunProcessor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Kazgrun-dur"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 8.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return "Init"; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    // mod matrix destination list: index 0 = none, then pitch, pan, then every float parameter
    static const std::vector<int>& destList();

    juce::AudioProcessorValueTreeState apvts;
    kz::Engine engine;

    // factory presets: overrides applied on top of every default
    // name is two lower-case words; family is one of the 12 families; tags are
    // character words (dark, bright, moving, static, rhythmic) separated by spaces
    struct Preset { const char* name; const char* family; const char* tags; std::vector<std::pair<const char*, float>> values; };
    static const juce::StringArray& families();
    static juce::String familyKind(const juce::String& family);
    static const std::vector<Preset>& presets();
    // Wolfram's class of a factory preset's motion: 1 uniform, 2 periodic, 3 chaotic, 4 complex
    static int behaviourOf(const Preset&);

    // Factory presets first, then the user's. A user preset is the same sound state
    // the host saves with a project (one file per name, no copies).
    struct PresetInfo { juce::String name, category, tags; bool user = false; int behaviour = 1; };
    struct UserPreset { juce::String name, category; int behaviour = 1; juce::File file; };
    std::vector<UserPreset> userPresets;
    int numPresets() const { return (int)presets().size() + (int)userPresets.size(); }
    PresetInfo presetInfo(int index) const;
    void loadPreset(int index);
    int currentPreset = 0;
    static juce::File userPresetDir();
    void scanUserPresets();
    // Saves the current sound under name; returns an empty string, or why it was not saved.
    juce::String saveUserPreset(const juce::String& name, const juce::String& category);
    void deleteUserPreset(int index);
    // the sound alone (every parameter and the preset name), as written to a project or a preset file
    juce::ValueTree soundState();
    void applySoundState(const juce::ValueTree&);
    int behaviourOfLive();

    // editor-only state, kept with the plugin state
    std::atomic<int> midiNotesIn { 0 };   // note-ons received, for the MIDI activity lamp
    float uiScale = 1.f;          // 0.75 .. 2.0, 1.0 = 1440 x 900
    bool reduceMotion = false;
    juce::StringArray favourites; // preset names
    std::map<juce::String, juce::Point<int>> popupPos;   // per pop-up, this session

private:
    void handleMidi(const juce::MidiMessage& m);
    std::array<std::atomic<float>*, kz::NUM_PARAMS> raw {};
    struct SlotRaw { std::atomic<float>* src = nullptr; std::atomic<float>* dest = nullptr; std::atomic<float>* via = nullptr; std::atomic<float>* curve = nullptr; };
    std::array<SlotRaw, kz::kNumSlots> slotRaw {};
    juce::AudioBuffer<float> scratch;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(KazgrunProcessor)
};
