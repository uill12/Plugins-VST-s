#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace kz;

const std::vector<int>& KazgrunProcessor::destList() {
    static const std::vector<int> list = [] {
        std::vector<int> l { -1, D_PITCH, D_PAN };
        for (int i = 0; i < NUM_PARAMS; ++i)
            if (paramInfo(i).kind == Kind::F) l.push_back(i);
        return l;
    }();
    return list;
}

static juce::String formatValue(const ParamInfo& p, float v) {
    const juce::String unit(p.unit);
    if (juce::String(p.id).endsWith("_shape") && juce::String(p.id).startsWith("lapis")) {
        static const char* names[5] = { "Sine", "Tri", "Saw", "Square", "Pulse" };
        const int i = juce::jlimit(0, 4, juce::roundToInt(v));
        return std::abs(v - (float)i) < 0.05f ? juce::String(names[i]) : juce::String(v, 2);
    }
    if (unit == "%") return juce::String(juce::roundToInt(v * 100.f)) + "%";
    if (unit == "Hz" && v >= 1000.f) return juce::String(v / 1000.f, v >= 10000.f ? 1 : 2) + " kHz";
    if (unit == "s" && v < 1.f) return juce::String(juce::roundToInt(v * 1000.f)) + " ms";
    const float a = std::abs(v);
    const int decimals = a >= 100.f || (a == std::round(a) && unit != "Hz") ? 0 : a >= 10.f ? 1 : 2;
    return juce::String(v, decimals) + (unit.isEmpty() ? "" : " " + unit);
}

juce::AudioProcessorValueTreeState::ParameterLayout KazgrunProcessor::createLayout() {
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    for (int i = 0; i < NUM_PARAMS; ++i) {
        const ParamInfo& p = paramInfo(i);
        const juce::ParameterID pid { p.id, 1 };
        switch (p.kind) {
            case Kind::F: {
                juce::NormalisableRange<float> range(p.min, p.max);
                if (p.skewCentre > 0.f && p.skewCentre > p.min && p.skewCentre < p.max) range.setSkewForCentre(p.skewCentre);
                const ParamInfo* info = &p;
                auto attrs = juce::AudioParameterFloatAttributes()
                    .withStringFromValueFunction([info](float v, int) { return formatValue(*info, v); });
                layout.add(std::make_unique<juce::AudioParameterFloat>(pid, p.name, range, p.def, attrs));
                break;
            }
            case Kind::I:
                layout.add(std::make_unique<juce::AudioParameterInt>(pid, p.name, (int)p.min, (int)p.max, (int)p.def));
                break;
            case Kind::C:
                layout.add(std::make_unique<juce::AudioParameterChoice>(pid, p.name,
                    juce::StringArray::fromTokens(p.unit, "|", ""), (int)p.def));
                break;
            case Kind::B:
                layout.add(std::make_unique<juce::AudioParameterBool>(pid, p.name, p.def > 0.5f));
                break;
        }
    }
    // Mod matrix routing: stored with the preset, not automatable.
    juce::StringArray sources, dests, curves { "Linear", "Exponential", "Logarithmic", "Stepped" };
    for (int s = 0; s < NUM_SOURCES; ++s) sources.add(sourceName(s));
    for (int d : destList()) dests.add(d < 0 ? "None" : d == D_PITCH ? "Pitch" : d == D_PAN ? "Pan" : paramInfo(d).name);
    const auto defaultsEngine = std::make_unique<Engine>();  // starter routes come from the engine
    const Engine& defaults = *defaultsEngine;
    auto destIndex = [](int d) { const auto& l = destList(); for (size_t k = 0; k < l.size(); ++k) if (l[k] == d) return (int)k; return 0; };
    auto notAuto = juce::AudioParameterChoiceAttributes().withAutomatable(false);
    for (int n = 0; n < kNumSlots; ++n) {
        const juce::String base = "mm" + juce::String(n + 1);
        const ModSlot& m = defaults.slots[n];
        layout.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID { base + "_src", 1 }, "Mod " + juce::String(n + 1) + " source", sources, m.src, notAuto));
        layout.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID { base + "_dest", 1 }, "Mod " + juce::String(n + 1) + " destination", dests, destIndex(m.dest), notAuto));
        layout.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID { base + "_via", 1 }, "Mod " + juce::String(n + 1) + " via", sources, m.via, notAuto));
        layout.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID { base + "_curve", 1 }, "Mod " + juce::String(n + 1) + " curve", curves, m.curve, notAuto));
    }
    return layout;
}

KazgrunProcessor::KazgrunProcessor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "KazgrunDur", createLayout()) {
    for (int i = 0; i < NUM_PARAMS; ++i) raw[(size_t)i] = apvts.getRawParameterValue(paramInfo(i).id);
    for (int n = 0; n < kNumSlots; ++n) {
        const juce::String base = "mm" + juce::String(n + 1);
        slotRaw[(size_t)n] = { apvts.getRawParameterValue(base + "_src"), apvts.getRawParameterValue(base + "_dest"),
                               apvts.getRawParameterValue(base + "_via"), apvts.getRawParameterValue(base + "_curve") };
    }
}

bool KazgrunProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const {
    const auto& out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono();
}

void KazgrunProcessor::prepareToPlay(double sampleRate, int samplesPerBlock) {
    engine.prepare(sampleRate, samplesPerBlock);
    scratch.setSize(2, samplesPerBlock);
}

void KazgrunProcessor::handleMidi(const juce::MidiMessage& m) {
    if (m.isNoteOn()) { engine.noteOn(m.getNoteNumber(), m.getFloatVelocity()); midiNotesIn.fetch_add(1, std::memory_order_relaxed); }
    else if (m.isNoteOff()) engine.noteOff(m.getNoteNumber(), m.getFloatVelocity());
    else if (m.isPitchWheel()) engine.pitchBend((m.getPitchWheelValue() - 8192) / 8192.f);
    else if (m.isControllerOfType(1)) engine.modWheel(m.getControllerValue() / 127.f);
    else if (m.isChannelPressure()) engine.channelPressure(m.getChannelPressureValue() / 127.f);
    else if (m.isAftertouch()) engine.polyPressure(m.getNoteNumber(), m.getAfterTouchValue() / 127.f);
    else if (m.isAllNotesOff() || m.isAllSoundOff()) engine.allNotesOff();
}

void KazgrunProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) {
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();

    for (int i = 0; i < NUM_PARAMS; ++i) engine.setParam(i, raw[(size_t)i]->load(std::memory_order_relaxed));
    const auto& dl = destList();
    for (int k = 0; k < kNumSlots; ++k) {
        ModSlot& s = engine.slots[k];
        s.src = (int)slotRaw[(size_t)k].src->load();
        const int di = juce::jlimit(0, (int)dl.size() - 1, (int)slotRaw[(size_t)k].dest->load());
        s.dest = dl[(size_t)di];
        s.via = (int)slotRaw[(size_t)k].via->load();
        s.curve = (int)slotRaw[(size_t)k].curve->load();
    }

    double bpm = 120.0, ppq = 0.0; bool playing = false;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition()) {
            if (auto b = pos->getBpm()) bpm = *b;
            if (auto q = pos->getPpqPosition()) ppq = *q;
            playing = pos->getIsPlaying();
        }
    engine.setTransport(bpm, ppq, playing);

    const bool stereo = buffer.getNumChannels() >= 2;
    if (scratch.getNumSamples() < n) scratch.setSize(2, n, false, false, true);
    float* L = stereo ? buffer.getWritePointer(0) : scratch.getWritePointer(0);
    float* R = stereo ? buffer.getWritePointer(1) : scratch.getWritePointer(1);

    int pos = 0;
    for (const auto meta : midi) {
        const int at = juce::jlimit(0, n, meta.samplePosition);
        if (at > pos) { engine.process(L + pos, R + pos, at - pos); pos = at; }
        handleMidi(meta.getMessage());
    }
    if (pos < n) engine.process(L + pos, R + pos, n - pos);

    if (!stereo && buffer.getNumChannels() == 1) {
        float* out = buffer.getWritePointer(0);
        for (int i = 0; i < n; ++i) out[i] = 0.5f * (L[i] + R[i]);
    }
    for (int ch = 2; ch < buffer.getNumChannels(); ++ch) buffer.clear(ch, 0, n);
}

void KazgrunProcessor::getStateInformation(juce::MemoryBlock& destData) {
    auto state = apvts.copyState();
    state.setProperty("engineVersion", 1, nullptr);
    state.setProperty("uiScale", uiScale, nullptr);
    state.setProperty("reduceMotion", reduceMotion, nullptr);
    state.setProperty("favourites", favourites.joinIntoString("|"), nullptr);
    state.setProperty("preset", currentPreset, nullptr);
    state.setProperty("presetName", presets()[(size_t)currentPreset].name, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary(*xml, destData);
}

void KazgrunProcessor::setStateInformation(const void* data, int sizeInBytes) {
    if (auto xml = getXmlFromBinary(data, sizeInBytes))
        if (xml->hasTagName(apvts.state.getType()))
        {
            auto t = juce::ValueTree::fromXml(*xml);
            uiScale = juce::jlimit(0.75f, 2.f, (float)t.getProperty("uiScale", 1.f));
            reduceMotion = (bool)t.getProperty("reduceMotion", false);
            favourites = juce::StringArray::fromTokens(t.getProperty("favourites", "").toString(), "|", "");
            favourites.removeEmptyStrings();
            currentPreset = juce::jlimit(0, (int)presets().size() - 1, (int)t.getProperty("preset", 0));
            // presets are found by name, so a saved project survives a reordered list
            const auto name = t.getProperty("presetName").toString();
            for (size_t i = 0; i < presets().size(); ++i) if (name == presets()[i].name) currentPreset = (int)i;
            apvts.replaceState(t);
        }
}

static float defaultMaster() { return -6.f; }

void KazgrunProcessor::loadPreset(int index) {
    const auto& list = presets();
    index = (index % (int)list.size() + (int)list.size()) % (int)list.size();
    currentPreset = index;
    for (auto* p : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*>(p)) rp->setValueNotifyingHost(rp->getDefaultValue());
    // loudness trim per preset (dB on top of the default master gain), measured with kz_presets
    static const std::map<juce::String, float> trims {
        { "low vault", -3.5f },
        { "basalt hum", 7.7f },
        { "anchor seed", 4.3f },
        { "cellar reed", 7.2f },
        { "silt walker", 12.0f },
        { "tar spiral", -0.5f },
        { "kelp knot", -2.7f },
        { "cinder reese", -0.4f },
        { "grove anchor", 10.1f },
        { "granite tongue", 5.5f },
        { "high meridian", -1.0f },
        { "sky wire", 2.5f },
        { "falcon thread", 1.0f },
        { "glint runner", 6.7f },
        { "ember herald", 3.9f },
        { "solar arc", 7.1f },
        { "molten edge", -6.0f },
        { "crystal vane", 3.0f },
        { "moth hymn", 12.0f },
        { "lone comet", 1.6f },
        { "amber stitch", 8.6f },
        { "dew spindle", 2.0f },
        { "pebble dance", 1.5f },
        { "jade cricket", 8.2f },
        { "silk ladder", 0.3f },
        { "river loom", 4.8f },
        { "copper rain", 5.6f },
        { "skipping stone", 3.4f },
        { "quick thorns", 9.0f },
        { "moss spring", 12.0f },
        { "rain lantern", 1.3f },
        { "dusk gourd", 10.7f },
        { "velvet hour", 1.3f },
        { "open window", 2.5f },
        { "chalk steps", 12.0f },
        { "oak heart", 12.0f },
        { "ochre reed", 1.7f },
        { "porch evening", 12.0f },
        { "cedar bellows", -12.6f },
        { "saffron drone", -7.2f },
        { "white corona", -4.1f },
        { "far eclipse", 7.5f },
        { "ore bell", -1.2f },
        { "lamp parlour", 7.5f },
        { "tower dusk", -2.8f },
        { "temple rain", 4.1f },
        { "cove shell", 2.4f },
        { "bronze moon", -5.5f },
        { "attic tune", 1.8f },
        { "neon pool", -0.5f },
        { "gold strata", 1.2f },
        { "sun forge", -10.1f },
        { "solar wind", -5.6f },
        { "orbit hum", 0.9f },
        { "gilded throat", -2.3f },
        { "halo chant", 5.7f },
        { "crown hall", -0.1f },
        { "dawn foil", -0.9f },
        { "lightning loom", 3.3f },
        { "glyph dance", 4.1f },
        { "indigo drift", -0.3f },
        { "night tiles", 2.0f },
        { "silk tapestry", -15.4f },
        { "blue vowel", 0.8f },
        { "thin sky", 9.9f },
        { "blue chapel", -2.5f },
        { "slate wind", 7.2f },
        { "lazuli spark", 4.7f },
        { "glass harbor", -0.3f },
        { "sable keys", 7.7f },
        { "ember dust", 5.2f },
        { "ash cloud", 11.3f },
        { "root choir", 12.0f },
        { "spore web", 8.3f },
        { "still ember", 9.1f },
        { "backward river", 8.1f },
        { "fire moths", 10.1f },
        { "rust echo", -2.4f },
        { "seed rattle", 12.0f },
        { "moss engine", 4.3f },
        { "copper bloom", 1.8f },
        { "moss bloom", 9.9f },
        { "slow tide", 3.1f },
        { "deep current", 3.8f },
        { "wool dusk", -14.8f },
        { "orchard haze", 5.4f },
        { "abyss lull", -2.6f },
        { "rose horizon", 3.2f },
        { "glacier breath", 5.8f },
        { "cloister warmth", 7.5f },
        { "first light", 7.2f },
        { "glass veil", 12.0f },
        { "pale aurora", 0.5f },
        { "whisper halo", 12.0f },
        { "far beacon", -1.5f },
        { "dream tide", 6.1f },
        { "silver ascent", 9.0f },
        { "veil wind", 12.0f },
        { "cloud harp", -6.3f },
        { "quiet nebula", 10.1f },
        { "bronze lung", -5.3f },
        { "faded letter", -11.6f },
        { "worn reel", 3.2f },
        { "rust radio", 9.5f },
        { "old cartridge", -5.4f },
        { "chapel dust", 12.0f },
        { "sunken nave", 8.1f },
        { "attic hymn", 4.5f },
        { "cracked lullaby", -1.3f },
        { "ash signal", -9.1f },
        { "rule thirty", 8.7f },
        { "cell rain", 12.0f },
        { "iron pulse", -5.4f },
        { "gate engine", 1.8f },
        { "split horizon", 12.0f },
        { "night cipher", 12.0f },
        { "clockwork lanes", 2.5f },
        { "stone dice", 8.9f },
        { "engine heart", 3.8f },
        { "swing lanterns", 6.3f },
    };
    if (auto t = trims.find(list[(size_t)index].name); t != trims.end())
        if (auto* mg = apvts.getParameter("master_gain")) mg->setValueNotifyingHost(mg->convertTo0to1(defaultMaster() + t->second));
    for (const auto& [id, v] : list[(size_t)index].values) {
        auto* rp = apvts.getParameter(id);
        if (rp == nullptr) continue;
        float plain = v;
        if (juce::String(id).endsWith("_dest") && v < 0) {   // -2: carn_position, <= -1000: parameter index -(v + 1000)
            const int target = v <= -1000.f ? (int)(-v - 1000.f) : (int)P_CARN_POSITION;
            for (size_t k = 0; k < destList().size(); ++k) if (destList()[k] == target) plain = (float)k;
        }
        rp->setValueNotifyingHost(rp->convertTo0to1(plain));
    }
}

juce::AudioProcessorEditor* KazgrunProcessor::createEditor() { return new KazgrunEditor(*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new KazgrunProcessor(); }
