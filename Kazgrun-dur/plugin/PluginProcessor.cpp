#include "PluginProcessor.h"
#include "../engine/RuleInfo.h"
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
    scanUserPresets();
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

juce::ValueTree KazgrunProcessor::soundState() {
    auto state = apvts.copyState();
    state.setProperty("engineVersion", 1, nullptr);
    const auto info = presetInfo(currentPreset);
    state.setProperty("preset", currentPreset, nullptr);
    state.setProperty("presetName", info.name, nullptr);
    state.setProperty("presetUser", info.user, nullptr);
    return state;
}

void KazgrunProcessor::applySoundState(const juce::ValueTree& t) {
    // presets are found by name, so a saved project survives a reordered list
    const auto name = t.getProperty("presetName").toString();
    const bool user = (bool)t.getProperty("presetUser", false);
    currentPreset = juce::jlimit(0, juce::jmax(0, numPresets() - 1), (int)t.getProperty("preset", 0));
    for (int i = 0; i < numPresets(); ++i) { const auto in = presetInfo(i); if (in.name == name && in.user == user) currentPreset = i; }
    auto copy = t.createCopy();
    for (auto* prop : { "uiScale", "reduceMotion", "favourites" }) copy.removeProperty(prop, nullptr);
    // keep the editor-only properties of the live state
    for (auto* prop : { "uiScale", "reduceMotion", "favourites" })
        if (apvts.state.hasProperty(prop)) copy.setProperty(prop, apvts.state.getProperty(prop), nullptr);
    apvts.replaceState(copy);
}

void KazgrunProcessor::getStateInformation(juce::MemoryBlock& destData) {
    auto state = soundState();
    state.setProperty("uiScale", uiScale, nullptr);
    state.setProperty("reduceMotion", reduceMotion, nullptr);
    state.setProperty("favourites", favourites.joinIntoString("|"), nullptr);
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
            applySoundState(t);
        }
}

// ---------------------------------------------------------------- preset list
KazgrunProcessor::PresetInfo KazgrunProcessor::presetInfo(int index) const {
    PresetInfo in;
    const int nf = (int)presets().size();
    if (index >= 0 && index < nf) {
        const auto& p = presets()[(size_t)index];
        static std::vector<int> cls;
        if (cls.empty()) for (auto& q : presets()) cls.push_back(behaviourOf(q));
        in.name = p.name; in.category = p.family; in.tags = p.tags; in.behaviour = cls[(size_t)index];
    } else if (index >= nf && index < numPresets()) {
        const auto& u = userPresets[(size_t)(index - nf)];
        in.name = u.name; in.category = u.category; in.user = true; in.behaviour = u.behaviour; in.tags = "user";
    }
    return in;
}

int KazgrunProcessor::behaviourOf(const Preset& p) {
    auto has = [&](const char* id) { for (auto& [k, v] : p.values) if (juce::String(k) == id) return true; return false; };
    auto val = [&](const char* id) {
        for (auto& [k, v] : p.values) if (juce::String(k) == id) return v;
        for (int i = 0; i < kz::NUM_PARAMS; ++i) if (juce::String(id) == kz::paramInfo(i).id) return kz::paramInfo(i).def;
        return 0.f;
    };
    auto caRule = [&](int unit) { return (int)val(unit == 0 ? "ca1_rule" : "ca2_rule"); };
    if (val("rt_gold") + val("rt_lapis") + val("rt_carn") > 0.001f) return kz::ruleClass((int)val("rt_rule"));
    if (val("ca_sieve") > 0.001f) return kz::ruleClass(caRule((int)val("ca_sieve_unit")));
    if (val("ca_gate") > 0.001f) return kz::ruleClass(caRule((int)val("ca_gate_unit")));
    if (val("rpt_on") > 0.5f && (has("rpt_rule") || (int)val("rpt_seq") == 1 || (int)val("rpt_seq") == 2)) return kz::ruleClass((int)val("rpt_rule"));
    if (val("arp_on") > 0.5f && has("arp_rule")) return kz::ruleClass((int)val("arp_rule"));
    for (int s = 1; s <= kz::kNumSlots; ++s) {
        const juce::String b = "mm" + juce::String(s);
        const int src = (int)val((b + "_src").toRawUTF8());
        if (val((b + "_amt").toRawUTF8()) == 0.f) continue;
        if (src >= kz::S_CA1_DENSITY && src <= kz::S_CA1_BIRTH) return kz::ruleClass(caRule(0));
        if (src >= kz::S_CA2_DENSITY && src <= kz::S_CA2_BIRTH) return kz::ruleClass(caRule(1));
    }
    const juce::String t(p.tags);
    if (t.contains("glitch")) return 3;
    if (t.contains("moving") || t.contains("rhythmic") || val("arp_on") > 0.5f || val("rpt_on") > 0.5f) return 2;
    return 1;
}

// The live sound's class, for a preset the user saves.
int KazgrunProcessor::behaviourOfLive() {
    auto v = [&](const char* id) { return apvts.getRawParameterValue(id)->load(); };
    auto caRule = [&](int unit) { return (int)v(unit == 0 ? "ca1_rule" : "ca2_rule"); };
    if (v("rt_gold") + v("rt_lapis") + v("rt_carn") > 0.001f) return kz::ruleClass((int)v("rt_rule"));
    if (v("ca_sieve") > 0.001f) return kz::ruleClass(caRule((int)v("ca_sieve_unit")));
    if (v("ca_gate") > 0.001f) return kz::ruleClass(caRule((int)v("ca_gate_unit")));
    if (v("rpt_on") > 0.5f) return kz::ruleClass((int)v("rpt_rule"));
    if (v("arp_on") > 0.5f) return kz::ruleClass((int)v("arp_rule"));
    return 2;
}

juce::File KazgrunProcessor::userPresetDir() {
    return juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile("Kazgrun-dur").getChildFile("Presets");
}

void KazgrunProcessor::scanUserPresets() {
    userPresets.clear();
    auto dir = userPresetDir();
    if (!dir.isDirectory()) return;
    auto files = dir.findChildFiles(juce::File::findFiles, false, "*.kzpreset");
    files.sort();
    for (auto& f : files) {
        if (auto xml = juce::XmlDocument::parse(f)) {
            UserPreset u; u.file = f;
            u.name = xml->getStringAttribute("presetName", f.getFileNameWithoutExtension());
            u.category = xml->getStringAttribute("presetCategory", "Pad");
            u.behaviour = xml->getIntAttribute("presetBehaviour", 2);
            userPresets.push_back(u);
        }
    }
}

juce::String KazgrunProcessor::saveUserPreset(const juce::String& rawName, const juce::String& category) {
    const auto name = rawName.trim().removeCharacters("\\/:*?\"<>|");
    if (name.isEmpty()) return "Give the preset a name.";
    for (auto& p : presets()) if (name.equalsIgnoreCase(p.name)) return "A factory preset is already called " + name + ".";
    auto state = apvts.copyState();
    // no copies: refuse a sound identical to a user preset under another name
    auto sameSound = [&](const juce::ValueTree& a, const juce::ValueTree& b) {
        if (a.getNumChildren() != b.getNumChildren()) return false;
        for (int i = 0; i < a.getNumChildren(); ++i) {
            const auto ca = a.getChild(i);
            const auto cb = b.getChildWithProperty("id", ca.getProperty("id"));
            if (!cb.isValid() || std::abs((double)ca.getProperty("value") - (double)cb.getProperty("value")) > 1e-6) return false;
        }
        return true;
    };
    for (auto& u : userPresets) {
        if (u.name.equalsIgnoreCase(name)) continue;   // same name: overwritten below
        if (auto xml = juce::XmlDocument::parse(u.file))
            if (sameSound(juce::ValueTree::fromXml(*xml), state)) return "This sound is already saved as " + u.name + ".";
    }
    state.setProperty("engineVersion", 1, nullptr);
    state.setProperty("presetName", name, nullptr);
    state.setProperty("presetUser", true, nullptr);
    state.setProperty("presetCategory", category, nullptr);
    state.setProperty("presetBehaviour", behaviourOfLive(), nullptr);
    auto dir = userPresetDir();
    if (!dir.createDirectory()) return "Could not create " + dir.getFullPathName();
    auto file = dir.getChildFile(juce::File::createLegalFileName(name) + ".kzpreset");
    auto xml = state.createXml();
    if (!xml || !xml->writeTo(file)) return "Could not write " + file.getFullPathName();
    scanUserPresets();
    for (int i = 0; i < numPresets(); ++i) { const auto in = presetInfo(i); if (in.user && in.name == name) currentPreset = i; }
    return {};
}

void KazgrunProcessor::deleteUserPreset(int index) {
    const int k = index - (int)presets().size();
    if (k < 0 || k >= (int)userPresets.size()) return;
    userPresets[(size_t)k].file.moveToTrash();
    scanUserPresets();
    currentPreset = juce::jlimit(0, numPresets() - 1, currentPreset >= index ? currentPreset - 1 : currentPreset);
}

static float defaultMaster() { return -6.f; }

void KazgrunProcessor::loadPreset(int index) {
    const auto& list = presets();
    const int total = numPresets();
    index = (index % total + total) % total;
    if (index >= (int)list.size()) {
        const auto& u = userPresets[(size_t)(index - (int)list.size())];
        if (auto xml = juce::XmlDocument::parse(u.file)) {
            auto t = juce::ValueTree::fromXml(*xml);
            if (t.hasType(apvts.state.getType())) {
                // parameters missing from an older file fall back to their defaults
                for (auto* p : getParameters())
                    if (auto* rp = dynamic_cast<juce::RangedAudioParameter*>(p)) rp->setValueNotifyingHost(rp->getDefaultValue());
                applySoundState(t);
            }
        }
        currentPreset = index;
        return;
    }
    currentPreset = index;
    for (auto* p : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*>(p)) rp->setValueNotifyingHost(rp->getDefaultValue());
    // loudness trim per preset (dB on top of the default master gain), measured with kz_presets
    static const std::map<juce::String, float> trims {
        { "Deep Sub", 3.9f },
        { "Grit Bass", -12.4f },
        { "Sieve Reese", 2.9f },
        { "Walking Bass", 13.1f },
        { "Punch Bass", 5.1f },
        { "Bouncy Bass", 3.4f },
        { "Crushed Bass", 0.4f },
        { "Grain Bass", 12.5f },
        { "Upright Bass", 7.3f },
        { "Thump Bass", 8.9f },
        { "Silver Lead", 3.8f },
        { "Stutter Lead", 10.7f },
        { "Dark Horn", -11.5f },
        { "Glass Whistle", 9.5f },
        { "Fuzz Lead", -6.0f },
        { "Crystal Lead", 0.1f },
        { "Vocal Lead", 13.8f },
        { "Lone Sine", 3.3f },
        { "Soaring Lead", -3.6f },
        { "Glitch Lead", 4.7f },
        { "Silk Pluck", 4.8f },
        { "Loop Pluck", 10.2f },
        { "Rain Pluck", 7.0f },
        { "Skip Pluck", 5.2f },
        { "Sharp Pluck", 13.0f },
        { "Bounce Pluck", 2.7f },
        { "Needle Pluck", 10.0f },
        { "Sugar Pluck", 14.4f },
        { "Water Drop", 4.3f },
        { "Rule Pluck", 7.0f },
        { "Low Marimba", 4.9f },
        { "Glass Marimba", 4.6f },
        { "Reed Organ", 6.3f },
        { "Soft Nylon", 9.7f },
        { "Accordion Air", 6.5f },
        { "Drone Reed", 5.7f },
        { "Felt Piano", 4.9f },
        { "Rain Kalimba", 4.5f },
        { "Tube Mallet", 3.8f },
        { "Clay Drum", 0.6f },
        { "Tower Bell", -3.0f },
        { "Temple Bells", 2.8f },
        { "Dark Gong", 10.8f },
        { "Bronze Bowl", 8.9f },
        { "Music Box", 7.1f },
        { "Glass Vibes", 14.4f },
        { "Shimmer Bell", 16.0f },
        { "Iron Choir", 9.9f },
        { "Hail Bells", 3.5f },
        { "Copper Chime", 3.6f },
        { "Solar Wind", 8.7f },
        { "Sieve Organ", 3.6f },
        { "Gold Throat", 6.4f },
        { "Chant Pad", 7.8f },
        { "Crown EP", 4.0f },
        { "Foil Pluck", 5.1f },
        { "Spark Loom", 7.1f },
        { "Glyph Dance", 6.7f },
        { "Strata Pad", 0.6f },
        { "Muted Clav", 7.8f },
        { "Silk Strings", 4.7f },
        { "Vowel Lead", 0.9f },
        { "Sky Sieve", 12.1f },
        { "Chapel Organ", -2.9f },
        { "Slate Wind", 12.6f },
        { "Spark Pluck", -5.3f },
        { "Glass Keys", -9.6f },
        { "Soft Keys", 1.5f },
        { "Night Gate", 12.8f },
        { "Ion Arp", 5.1f },
        { "Frozen Grain", 7.9f },
        { "Reverse River", 7.6f },
        { "Fire Swarm", 13.4f },
        { "Rust Echo", 4.0f },
        { "Seed Rattle", 12.8f },
        { "Moss Engine", 4.0f },
        { "Root Choir", 9.9f },
        { "Pollen Swarm", 8.9f },
        { "Bark Breath", 11.8f },
        { "Grain Clock", 10.2f },
        { "Wool Pad", -16.0f },
        { "Haze Pad", 7.4f },
        { "Abyss Pad", 0.1f },
        { "Rose Pad", 0.3f },
        { "Glacier Pad", 13.0f },
        { "Warm Choir", 10.2f },
        { "Tremor Pad", 1.1f },
        { "Current Pad", -3.8f },
        { "Tide Pad", -0.8f },
        { "Sieve Pad", 3.6f },
        { "Aurora Air", 0.3f },
        { "Whisper Halo", 12.8f },
        { "Far Beacon", -4.3f },
        { "Dream Tide", 7.2f },
        { "Rising Air", 9.9f },
        { "Veil Wind", 12.0f },
        { "Cloud Harp", -3.2f },
        { "Nebula Sieve", -5.0f },
        { "Dew Glass", 14.2f },
        { "Angel Static", 5.7f },
        { "Tape Keys", -0.9f },
        { "Rust Radio", -2.4f },
        { "Cartridge Loop", 0.4f },
        { "Dusty Organ", 1.6f },
        { "Sunken Nave", 1.8f },
        { "Attic Piano", 3.4f },
        { "Broken Lullaby", 9.3f },
        { "Ash Noise", -1.0f },
        { "Faded Tape", 5.9f },
        { "Bent Gate", -0.4f },
        { "Split Arp", 7.5f },
        { "Cipher Arp", 4.4f },
        { "Clockwork Arp", 6.5f },
        { "Stone Dice", 7.6f },
        { "Engine Pulse", 11.8f },
        { "Swing Arp", 6.9f },
        { "Cellular Choir", 15.4f },
        { "Gate Bloom", 6.4f },
        { "Pixel Rain", 12.7f },
        { "Tide Engine", 0.9f },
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
