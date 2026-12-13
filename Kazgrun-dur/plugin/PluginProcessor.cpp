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
    if (m.isNoteOn()) engine.noteOn(m.getNoteNumber(), m.getFloatVelocity());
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
            apvts.replaceState(t);
        }
}

const juce::StringArray& KazgrunProcessor::families() {
    static const juce::StringArray f { "Bloom", "Mycel", "Lattice", "Signal", "Relic", "Tide", "Pulse", "Ether" };
    return f;
}

const std::vector<KazgrunProcessor::Preset>& KazgrunProcessor::presets() {
    static const std::vector<Preset> list {
        { "first light", "Ether", "static", {} },
        { "copper bloom", "Bloom", "moving", { { "edge_g2l_amt", 0.5f }, { "edge_g2l_mode", 0 }, { "edge_l2c_amt", 0.8f }, { "edge_l2c_mode", 0 },
                             { "edge_c2g_amt", 0.4f }, { "carn_source", 2 }, { "carn_size", 120 }, { "carn_density", 40 },
                             { "carn_pitch_spread", 0.1f }, { "carn_spray", 0.4f }, { "lapis_flt_cutoff", 1800 }, { "lapis_flt_res", 0.5f },
                             { "lapis_unison", 3 }, { "env_amp_a", 0.4f }, { "env_amp_r", 2.f }, { "hall_mix", 0.35f } } },
        { "rule thirty", "Lattice", "rhythmic bright", { { "arp_on", 1 }, { "arp_mode", 5 }, { "arp_octaves", 2 }, { "arp_ratchet", 3 }, { "arp_ratchet_src", 1 },
                              { "arp_ratchet_pitch", 12 }, { "ca1_clock", 6 }, { "ca1_seed", 0 }, { "mix_y", 0.8f }, { "gold_algo", 4 },
                              { "gold_index", 0.5f }, { "gold_tilt", 0.8f }, { "env_amp_d", 0.25f }, { "env_amp_s", 0.2f }, { "env_amp_r", 0.2f },
                              { "echo_on", 1 }, { "echo_mix", 0.3f } } },
        { "glass veil", "Ether", "moving bright", { { "mix_x", 0.9f }, { "mix_y", 0.1f }, { "carn_table", 3 }, { "carn_size", 200 }, { "carn_density", 25 },
                              { "carn_spray", 0.3f }, { "carn_reverse", 0.3f }, { "carn_scatter", 0.9f }, { "edge_g2c_amt", 0.3f },
                              { "edge_g2c_mode", 2 }, { "env_amp_a", 1.f }, { "env_amp_r", 3.f }, { "hall_mix", 0.5f }, { "hall_shimmer", 0.4f },
                              { "hall_decay", 8.f }, { "lfo1_rate", 0.2f }, { "mm1_dest", -2 }, { "mm1_amt", 0.3f } } },
        { "bronze lung", "Relic", "dark static", { { "mix_x", 0.2f }, { "mix_y", 0.2f }, { "lapis_unison", 5 }, { "lapis_detune", 0.35f }, { "lapis_osc2_semi", 12 },
                            { "lapis_flt_cutoff", 2500 }, { "carn_table", 5 }, { "edge_l2g_amt", 0.25f }, { "choir_on", 1 },
                            { "env_amp_a", 0.6f }, { "env_amp_r", 1.5f }, { "hall_mix", 0.4f }, { "tilt_tilt", -0.2f } } },
        { "ore bell", "Signal", "bright static", { { "mix_x", 0.5f }, { "mix_y", 1.f }, { "gold_algo", 2 }, { "gold_index", 0.55f }, { "gold_feedback", 0.2f },
                            { "gold_tilt", 0.7f }, { "env_amp_a", 0.002f }, { "env_amp_d", 1.2f }, { "env_amp_s", 0.f }, { "env_amp_r", 1.5f },
                            { "hall_mix", 0.25f } } },
        { "root choir", "Mycel", "dark moving", { { "mix_x", 0.3f }, { "mix_y", 0.2f }, { "lapis_unison", 7 }, { "lapis_detune", 0.25f }, { "carn_density", 60 },
                            { "edge_l2c_amt", 0.5f }, { "choir_on", 1 }, { "lfo1_rate", 0.3f }, { "env_amp_a", 0.8f }, { "env_amp_r", 2.5f } } },
        { "slow tide", "Tide", "moving dark", { { "mix_x", 0.5f }, { "mix_y", 0.4f }, { "lfo1_rate", 0.08f }, { "vf_cutoff", 1200 }, { "env_amp_a", 2.f },
                            { "env_amp_r", 4.f }, { "hall_mix", 0.45f }, { "hall_decay", 10.f }, { "mm1_amt", 0.25f } } },
        { "cell rain", "Lattice", "rhythmic", { { "arp_on", 1 }, { "arp_mode", 5 }, { "arp_rate", 4 }, { "ca1_rule", 90 }, { "mix_x", 0.8f }, { "mix_y", 0.2f },
                            { "carn_size", 40 }, { "env_amp_d", 0.2f }, { "env_amp_s", 0.f }, { "echo_on", 1 }, { "echo_mix", 0.35f } } },
        { "iron pulse", "Pulse", "rhythmic dark", { { "arp_on", 1 }, { "arp_mode", 0 }, { "arp_rate", 3 }, { "arp_ratchet", 2 }, { "mix_y", 0.5f },
                            { "vf_cutoff", 900 }, { "vf_env_amt", 0.6f }, { "env1_a", 0.001f }, { "env1_d", 0.2f }, { "env1_s", 0.f },
                            { "forge_on", 1 }, { "forge_drive", 0.5f } } },
    };
    return list;
}

void KazgrunProcessor::loadPreset(int index) {
    const auto& list = presets();
    index = (index % (int)list.size() + (int)list.size()) % (int)list.size();
    currentPreset = index;
    for (auto* p : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*>(p)) rp->setValueNotifyingHost(rp->getDefaultValue());
    for (const auto& [id, v] : list[(size_t)index].values) {
        auto* rp = apvts.getParameter(id);
        if (rp == nullptr) continue;
        float plain = v;
        if (juce::String(id).endsWith("_dest") && v < 0) {   // -2 means "carn_position"
            for (size_t k = 0; k < destList().size(); ++k) if (destList()[k] == P_CARN_POSITION) plain = (float)k;
        }
        rp->setValueNotifyingHost(rp->convertTo0to1(plain));
    }
}

juce::AudioProcessorEditor* KazgrunProcessor::createEditor() { return new KazgrunEditor(*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new KazgrunProcessor(); }
