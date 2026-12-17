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
        { "low vault", 3.9f },
        { "tar spiral", -11.1f },
        { "cinder reese", 4.3f },
        { "silt walker", 11.7f },
        { "anchor seed", 5.1f },
        { "kelp knot", 3.4f },
        { "crushed honey", -6.6f },
        { "granite tongue", 12.0f },
        { "basalt hum", 7.3f },
        { "grove anchor", 7.1f },
        { "falcon thread", 3.8f },
        { "glint runner", 7.1f },
        { "ember herald", -11.5f },
        { "solar arc", 7.3f },
        { "molten edge", -6.0f },
        { "crystal vane", 0.1f },
        { "moth hymn", 10.5f },
        { "lone comet", 3.3f },
        { "high meridian", -3.6f },
        { "static saint", 4.7f },
        { "silk ladder", 4.8f },
        { "river loom", 6.8f },
        { "copper rain", 7.0f },
        { "skipping stone", 5.2f },
        { "quick thorns", 12.0f },
        { "moss spring", 2.7f },
        { "needle rain", 10.0f },
        { "sugar static", 9.3f },
        { "wet pebble", 4.3f },
        { "rule garden", 4.3f },
        { "oak heart", 4.9f },
        { "chalk steps", 4.6f },
        { "ochre reed", 2.4f },
        { "porch evening", 9.7f },
        { "cedar bellows", 6.5f },
        { "saffron drone", 4.5f },
        { "velvet hour", 4.9f },
        { "rain lantern", 4.5f },
        { "lamp parlour", 5.1f },
        { "clay pulse", 0.6f },
        { "tower dusk", -3.0f },
        { "temple rain", 2.8f },
        { "cove shell", 10.8f },
        { "bronze moon", 8.9f },
        { "attic tune", 7.1f },
        { "neon pool", 6.1f },
        { "white corona", 11.7f },
        { "iron choir", 9.9f },
        { "steel hail", 3.5f },
        { "copper orbit", 3.2f },
        { "solar wind", 5.3f },
        { "orbit hum", 5.4f },
        { "gilded throat", 3.1f },
        { "halo chant", 6.0f },
        { "crown hall", -0.1f },
        { "dawn foil", 5.6f },
        { "lightning loom", 7.1f },
        { "glyph dance", 5.0f },
        { "gold strata", -1.2f },
        { "sunken clav", 7.8f },
        { "silk tapestry", 0.8f },
        { "blue vowel", 4.1f },
        { "thin sky", 10.4f },
        { "blue chapel", -2.9f },
        { "slate wind", 12.0f },
        { "lazuli spark", 3.9f },
        { "glass harbor", -13.3f },
        { "sable keys", 1.5f },
        { "night tiles", 11.6f },
        { "ion field", 5.1f },
        { "still ember", 8.6f },
        { "backward river", 6.8f },
        { "fire moths", 11.5f },
        { "rust echo", 4.0f },
        { "seed rattle", 12.0f },
        { "moss engine", 4.0f },
        { "root choir", 9.9f },
        { "pollen swarm", 8.9f },
        { "bark breath", 11.8f },
        { "mineral clock", 10.2f },
        { "wool dusk", -16.0f },
        { "orchard haze", 1.8f },
        { "abyss lull", 0.1f },
        { "rose horizon", -2.9f },
        { "glacier breath", 10.0f },
        { "cloister warmth", 10.2f },
        { "copper bloom", -3.7f },
        { "deep current", -3.8f },
        { "slow tide", -0.8f },
        { "moss bloom", 0.5f },
        { "pale aurora", 0.3f },
        { "whisper halo", 12.0f },
        { "far beacon", -4.3f },
        { "dream tide", 7.2f },
        { "silver ascent", 5.8f },
        { "veil wind", 12.0f },
        { "cloud harp", -3.4f },
        { "quiet nebula", -2.2f },
        { "dew spindle", 8.0f },
        { "angel static", 4.6f },
        { "worn reel", -0.9f },
        { "rust radio", -1.1f },
        { "old cartridge", 0.4f },
        { "chapel dust", -3.5f },
        { "sunken nave", 1.8f },
        { "attic hymn", 3.4f },
        { "cracked lullaby", 11.8f },
        { "ash signal", -7.6f },
        { "faded letter", 5.9f },
        { "bent signal", -4.7f },
        { "split horizon", 7.5f },
        { "night cipher", 4.4f },
        { "clockwork lanes", 5.0f },
        { "stone dice", 7.6f },
        { "engine heart", 11.8f },
        { "swing lanterns", 6.9f },
        { "cellular choir", 10.8f },
        { "gate bloom", 10.2f },
        { "pixel rain", 12.0f },
        { "tide engine", 0.9f },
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
