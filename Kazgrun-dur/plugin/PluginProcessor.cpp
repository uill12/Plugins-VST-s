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
    static const juce::StringArray f { "Undertow", "Spire", "Filament", "Hollow", "Sprite", "Atelier", "Corona", "Signal", "Gold",
                                       "Lapis", "Carnelian", "Bloom", "Mycel", "Ether", "Tide", "Relic", "Lattice", "Pulse" };
    return f;
}

// Plain sound type shown beside each family name.
juce::String KazgrunProcessor::familyKind(const juce::String& family) {
    static const juce::StringArray k { "bass", "lead", "pluck", "wood", "bouncy", "acoustic", "metal", "bells & keys", "FM",
                                       "subtractive", "granular", "pad", "organic", "ethereal", "slow motion", "lo-fi", "pattern", "rhythmic" };
    const int i = families().indexOf(family);
    return i >= 0 ? k[i] : juce::String();
}

namespace {
using V = std::vector<std::pair<const char*, float>>;
// core weights (gold, lapis, carnelian) -> the XY mix point
V W(float g, float l, float c, V v) {
    const float s = g + l + c; g /= s; c /= s;
    v.push_back({ "mix_y", g }); v.push_back({ "mix_x", c + 0.5f * g });
    return v;
}
// a matrix destination given by parameter id (decoded in loadPreset)
float D(const char* id) {
    for (int i = 0; i < kz::NUM_PARAMS; ++i) if (juce::String(id) == kz::paramInfo(i).id) return -1000.f - (float)i;
    return 0.f;
}
constexpr float PITCH = 1.f;   // destList index of pitch
enum { BODY_WOOD = 1, BODY_STRING, BODY_TUBE, BODY_GLASS, BODY_METAL, BODY_BOX };
// body stage settings added to a preset
V B(int type, float mix, float decay, float tone, float pick, V v, float keytrack = 1.f, float tune = 0.f) {
    v.push_back({ "body_type", (float)type }); v.push_back({ "body_mix", mix }); v.push_back({ "body_decay", decay });
    v.push_back({ "body_tone", tone }); v.push_back({ "body_pick", pick }); v.push_back({ "body_keytrack", keytrack });
    v.push_back({ "body_tune", tune });
    return v;
}
float S(int src) { return (float)src; }
}

const std::vector<KazgrunProcessor::Preset>& KazgrunProcessor::presets() {
    using namespace kz;
    static const std::vector<Preset> list {
        // ---------------- Undertow (bass)
        { "low vault", "Undertow", "bass dark", W(0.1f, 0.9f, 0, { { "play_mode", 2 }, { "glide", 0.04f }, { "lapis_osc1_oct", -1 }, { "lapis_osc2_oct", -1 },
            { "lapis_osc2_shape", 3 }, { "lapis_osc2_semi", 0 }, { "lapis_osc2_level", 0.4f }, { "lapis_sub", 0.7f }, { "lapis_flt_cutoff", 700 }, { "lapis_flt_res", 0.3f },
            { "vf_cutoff", 500 }, { "vf_res", 0.25f }, { "vf_env_amt", 0.45f }, { "env1_a", 0.002f }, { "env1_d", 0.25f }, { "env1_s", 0.15f },
            { "env_amp_a", 0.002f }, { "env_amp_d", 0.5f }, { "env_amp_s", 0.85f }, { "env_amp_r", 0.15f }, { "drift", 0.05f },
            { "forge_on", 1 }, { "forge_drive", 0.25f }, { "forge_mix", 0.5f }, { "hall_mix", 0.04f } }) },
        { "basalt hum", "Undertow", "bass woody", W(0, 1, 0, B(BODY_STRING, 0.55f, 1.4f, 0.3f, 0.85f, { { "play_mode", 1 }, { "lapis_osc1_shape", 1 },
            { "lapis_osc1_oct", -1 }, { "lapis_osc2_level", 0 }, { "lapis_sub", 0.45f }, { "lapis_flt_cutoff", 1200 }, { "vf_cutoff", 1500 },
            { "vf_env_amt", 0.3f }, { "env1_a", 0.001f }, { "env1_d", 0.15f }, { "env1_s", 0 },
            { "env_amp_a", 0.001f }, { "env_amp_d", 1.2f }, { "env_amp_s", 0.3f }, { "env_amp_r", 0.2f }, { "drift", 0.1f }, { "hall_mix", 0.06f } })) },
        // ---------------- Spire (lead)
        { "high meridian", "Spire", "lead bright", W(0.05f, 0.95f, 0, { { "play_mode", 2 }, { "glide", 0.06f }, { "lapis_unison", 3 }, { "lapis_detune", 0.15f },
            { "lapis_sync", 1 }, { "lapis_osc2_oct", 1 }, { "lapis_osc2_semi", 0 }, { "lapis_osc2_level", 0.6f }, { "vf_cutoff", 3500 }, { "vf_res", 0.3f },
            { "vf_env_amt", 0.3f }, { "env1_d", 0.4f }, { "mm5_src", S(S_LFO3) }, { "mm5_dest", PITCH }, { "mm5_amt", 0.003f }, { "lfo3_rate", 5.5f },
            { "lfo3_fade", 0.5f }, { "forge_on", 1 }, { "forge_drive", 0.2f }, { "forge_mix", 0.6f }, { "echo_on", 1 }, { "echo_mix", 0.2f }, { "hall_mix", 0.15f } }) },
        { "sky wire", "Spire", "lead moving", W(0.8f, 0.2f, 0, { { "play_mode", 2 }, { "glide", 0.08f }, { "gold_index", 0.45f }, { "gold_feedback", 0.2f },
            { "gold_tilt", 0.1f }, { "lapis_osc1_shape", 3 }, { "lapis_osc2_level", 0 }, { "mm5_src", S(S_LFO3) }, { "mm5_dest", PITCH }, { "mm5_amt", 0.004f },
            { "lfo3_rate", 6.f }, { "lfo3_fade", 0.4f }, { "mm6_src", S(S_MOD_WHEEL) }, { "mm6_dest", D("gold_index") }, { "mm6_amt", 0.4f },
            { "env_amp_a", 0.02f }, { "env_amp_r", 0.3f }, { "echo_on", 1 }, { "echo_mix", 0.25f } }) },
        // ---------------- Filament (pluck, pizzicato)
        { "amber stitch", "Filament", "pluck dark", W(0, 1, 0, B(BODY_STRING, 0.75f, 0.7f, 0.4f, 0.9f, { { "lapis_osc2_semi", 0 }, { "lapis_osc2_fine", 6 },
            { "lapis_osc2_level", 0.3f }, { "vf_cutoff", 900 }, { "vf_env_amt", 0.5f }, { "env1_a", 0.001f }, { "env1_d", 0.12f }, { "env1_s", 0 },
            { "env_amp_a", 0.001f }, { "env_amp_d", 0.4f }, { "env_amp_s", 0 }, { "env_amp_r", 0.3f }, { "env_amp_curve", -0.5f },
            { "hall_size", 0.5f }, { "hall_mix", 0.3f } })) },
        { "dew spindle", "Filament", "pluck bright", W(0.8f, 0.2f, 0, B(BODY_STRING, 0.6f, 2.2f, 0.75f, 0.7f, { { "gold_algo", 2 }, { "gold_index", 0.35f },
            { "gold_op2_ratio", 2 }, { "gold_tilt", 1.f }, { "lapis_osc1_shape", 1 }, { "lapis_osc2_level", 0 },
            { "env_amp_a", 0.001f }, { "env_amp_d", 2.f }, { "env_amp_s", 0 }, { "env_amp_r", 1.5f }, { "mm4_amt", 0.35f }, { "hall_mix", 0.3f } })) },
        // ---------------- Hollow (wood)
        { "rain lantern", "Hollow", "wood bright", W(1, 0, 0, B(BODY_WOOD, 0.85f, 1.2f, 0.35f, 1.f, { { "gold_index", 0.1f }, { "gold_tilt", 0.9f },
            { "env_amp_a", 0.001f }, { "env_amp_d", 1.5f }, { "env_amp_s", 0 }, { "env_amp_r", 1.f }, { "hall_mix", 0.22f } })) },
        { "dusk gourd", "Hollow", "wood dark", W(0, 0.6f, 0.4f, B(BODY_TUBE, 0.8f, 0.5f, 0.25f, 1.f, { { "lapis_osc1_shape", 1 }, { "lapis_osc2_level", 0 },
            { "carn_table", 8 }, { "carn_size", 70 }, { "carn_density", 70 }, { "vf_cutoff", 4000 },
            { "env_amp_a", 0.001f }, { "env_amp_d", 0.8f }, { "env_amp_s", 0 }, { "env_amp_r", 0.5f }, { "hall_mix", 0.25f } })) },
        // ---------------- Sprite (bouncy)
        { "pebble dance", "Sprite", "bouncy rhythmic", W(0, 1, 0, { { "lapis_osc1_shape", 4 }, { "lapis_osc1_pw", 0.3f }, { "lapis_osc2_level", 0.2f },
            { "lapis_osc2_semi", 12 }, { "vf_cutoff", 1200 }, { "vf_keytrack", 0.8f }, { "vf_res", 0.7f }, { "vf_env_amt", 0.7f },
            { "env1_a", 0.001f }, { "env1_d", 0.09f }, { "env1_s", 0 },
            { "env_amp_a", 0.001f }, { "env_amp_d", 0.25f }, { "env_amp_s", 0.3f }, { "env_amp_r", 0.1f },
            { "arp_on", 1 }, { "arp_mode", 2 }, { "arp_rate", 3 }, { "arp_octaves", 2 }, { "arp_gate", 0.35f },
            { "echo_on", 1 }, { "echo_mix", 0.25f } }) },
        { "jade cricket", "Sprite", "bouncy bright", W(1, 0, 0, { { "gold_index", 0.3f }, { "mm5_src", S(S_ENV2) }, { "mm5_dest", D("gold_index") }, { "mm5_amt", 0.45f },
            { "mm6_src", S(S_ENV2) }, { "mm6_dest", PITCH }, { "mm6_amt", 0.12f }, { "env2_a", 0.001f }, { "env2_d", 0.12f }, { "env2_s", 0 },
            { "env_amp_a", 0.001f }, { "env_amp_d", 0.25f }, { "env_amp_s", 0 }, { "env_amp_r", 0.15f }, { "echo_on", 1 }, { "echo_mix", 0.2f }, { "hall_mix", 0.15f } }) },
        // ---------------- Atelier (acoustic instruments and their harmonics)
        { "velvet hour", "Atelier", "acoustic warm", W(0, 1, 0, B(BODY_BOX, 0.6f, 0.5f, 0.5f, 0.f, { { "lapis_unison", 3 }, { "lapis_detune", 0.08f },
            { "lapis_osc1_oct", -1 }, { "lapis_osc2_oct", -1 }, { "lapis_osc2_semi", 0 }, { "lapis_osc2_fine", 4 }, { "lapis_noise", 0.04f },
            { "vf_cutoff", 2500 }, { "mm5_src", S(S_LFO3) }, { "mm5_dest", PITCH }, { "mm5_amt", 0.003f }, { "lfo3_rate", 5.2f },
            { "lfo3_fade", 0.6f }, { "env_amp_a", 0.25f }, { "env_amp_s", 0.9f }, { "env_amp_r", 0.4f }, { "hall_mix", 0.3f } }, 0.f)) },
        { "open window", "Atelier", "acoustic airy", W(0, 1, 0, B(BODY_TUBE, 0.55f, 0.35f, 0.55f, 0.1f, { { "lapis_osc1_shape", 3 }, { "lapis_osc1_level", 0.6f },
            { "lapis_osc2_shape", 0 }, { "lapis_osc2_semi", 0 }, { "lapis_osc2_level", 0.4f }, { "lapis_noise", 0.18f }, { "lapis_noise_color", 0.6f },
            { "vf_cutoff", 3500 }, { "mm5_src", S(S_LFO3) }, { "mm5_dest", PITCH }, { "mm5_amt", 0.003f }, { "lfo3_rate", 5.f }, { "lfo3_fade", 0.5f },
            { "env_amp_a", 0.06f }, { "env_amp_s", 0.9f }, { "env_amp_r", 0.25f }, { "hall_mix", 0.3f } })) },
        // ---------------- Corona (metallic, inharmonic partials)
        { "white corona", "Corona", "metal bright", W(0.8f, 0, 0.2f, B(BODY_METAL, 0.7f, 4.f, 0.6f, 1.f, { { "gold_ratio_snap", 0 }, { "gold_op2_ratio", 3.53f },
            { "gold_op3_ratio", 7.1f }, { "gold_op4_ratio", 1.41f }, { "gold_index", 0.45f }, { "gold_tilt", 0.25f }, { "carn_table", 2 },
            { "env_amp_a", 0.001f }, { "env_amp_d", 5.f }, { "env_amp_s", 0 }, { "env_amp_r", 3.f }, { "hall_mix", 0.4f } }, 0.5f, -12.f)) },
        { "far eclipse", "Corona", "metal dark moving", W(0.3f, 0.5f, 0.2f, B(BODY_METAL, 0.9f, 6.f, 0.45f, 0.3f, { { "lapis_noise", 0.6f },
            { "lapis_noise_color", 0.3f }, { "lapis_osc2_level", 0 }, { "gold_ratio_snap", 0 }, { "gold_op2_ratio", 2.76f },
            { "mm5_src", S(S_LFO2) }, { "mm5_dest", D("body_tone") }, { "mm5_amt", 0.3f }, { "lfo2_rate", 0.12f },
            { "env_amp_a", 0.5f }, { "env_amp_s", 0.9f }, { "env_amp_r", 4.f }, { "hall_decay", 8.f }, { "hall_mix", 0.4f } })) },
        // ---------------- Signal (bells and keys)
        { "ore bell", "Signal", "bell bright", W(1, 0, 0, B(BODY_GLASS, 0.6f, 3.f, 0.6f, 0.9f, { { "gold_algo", 2 }, { "gold_index", 0.35f },
            { "gold_tilt", 0.8f }, { "mm5_src", S(S_LFO2) }, { "mm5_dest", D("body_mix") }, { "mm5_amt", 0.15f }, { "lfo2_rate", 5.f },
            { "env_amp_a", 0.001f }, { "env_amp_d", 3.f }, { "env_amp_s", 0 }, { "env_amp_r", 2.f }, { "hall_mix", 0.3f } })) },
        { "lamp parlour", "Signal", "keys warm", W(1, 0, 0, B(BODY_GLASS, 0.2f, 1.f, 0.7f, 0.6f, { { "gold_algo", 4 }, { "gold_op2_ratio", 14 },
            { "gold_op2_level", 0.2f }, { "gold_index", 0.35f }, { "gold_tilt", 0.9f }, { "mm4_amt", 0.4f },
            { "mm5_src", S(S_LFO2) }, { "mm5_dest", 2.f }, { "mm5_amt", 0.35f }, { "lfo2_rate", 3.5f }, { "lfo2_mode", 1 },
            { "env_amp_a", 0.002f }, { "env_amp_d", 2.f }, { "env_amp_s", 0.2f }, { "env_amp_r", 0.6f },
            { "choir_on", 1 }, { "choir_mix", 0.3f }, { "hall_mix", 0.2f } })) },
        // ---------------- Gold (FM character)
        { "gold strata", "Gold", "fm moving", W(1, 0, 0, { { "gold_algo", 4 }, { "gold_index", 0.85f }, { "gold_feedback", 0.4f }, { "gold_op3_ratio", 1 }, { "gold_op2_ratio", 3 },
            { "mm5_src", S(S_LFO2) }, { "mm5_dest", D("gold_index") }, { "mm5_amt", 0.25f }, { "lfo2_rate", 0.3f },
            { "gold_op4_ratio", 3 }, { "gold_tilt", -0.4f }, { "env_amp_a", 0.05f }, { "env_amp_d", 1.f }, { "env_amp_s", 0.7f }, { "env_amp_r", 0.6f },
            { "vf_cutoff", 12000 } }) },
        { "sun forge", "Gold", "fm bright", W(1, 0, 0, { { "gold_algo", 1 }, { "gold_index", 0.85f }, { "gold_feedback", 0.55f }, { "gold_tilt", 0.2f },
            { "forge_on", 1 }, { "forge_drive", 0.2f }, { "forge_mix", 0.5f }, { "env_amp_r", 0.3f } }) },
        // ---------------- Lapis (subtractive character)
        { "indigo drift", "Lapis", "subtractive moving", W(0, 1, 0, { { "lapis_unison", 5 }, { "lapis_detune", 0.3f }, { "lapis_flt_cutoff", 300 },
            { "lapis_flt_res", 0.5f }, { "mm5_src", S(S_LFO2) }, { "mm5_dest", D("lapis_flt_cutoff") }, { "mm5_amt", 0.35f }, { "lfo2_rate", 0.15f },
            { "env_amp_a", 0.3f }, { "env_amp_s", 0.9f }, { "env_amp_r", 1.2f }, { "hall_mix", 0.3f } }) },
        { "night tiles", "Lapis", "subtractive brassy", W(0, 1, 0, { { "lapis_osc2_semi", 0 }, { "lapis_osc2_fine", 8 }, { "lapis_osc2_level", 0.7f },
            { "vf_ladder", 1 }, { "vf_cutoff", 700 }, { "vf_res", 0.15f }, { "vf_drive", 0.2f }, { "vf_env_amt", 0.45f },
            { "env1_a", 0.08f }, { "env1_d", 0.6f }, { "env1_s", 0.4f }, { "env_amp_a", 0.03f }, { "env_amp_s", 0.85f }, { "env_amp_r", 0.3f } }) },
        // ---------------- Carnelian (granular character)
        { "ember dust", "Carnelian", "grainy bright", W(0, 0, 1, { { "carn_table", 4 }, { "carn_pitch", 12 }, { "carn_size", 25 }, { "carn_density", 120 }, { "carn_spray", 0.6f },
            { "carn_pitch_spread", 7 }, { "carn_scatter", 1.f }, { "env_amp_a", 0.1f }, { "env_amp_r", 1.f }, { "hall_mix", 0.35f } }) },
        { "ash cloud", "Carnelian", "grainy dark moving", W(0, 0, 1, { { "carn_table", 6 }, { "carn_size", 300 }, { "carn_density", 45 }, { "carn_window", 0.6f },
            { "carn_reverse", 0.5f }, { "mm5_src", S(S_LFO2) }, { "mm5_dest", D("carn_position") }, { "mm5_amt", 0.3f }, { "lfo2_rate", 0.1f },
            { "env_amp_a", 1.2f }, { "env_amp_r", 3.f }, { "hall_mix", 0.5f }, { "hall_decay", 9.f } }) },
        // ---------------- Bloom (evolving pads)
        { "copper bloom", "Bloom", "pad moving", { { "edge_g2l_amt", 0.5f }, { "edge_g2l_mode", 0 }, { "edge_l2c_amt", 0.8f }, { "edge_l2c_mode", 0 },
            { "edge_c2g_amt", 0.4f }, { "carn_source", 2 }, { "carn_size", 120 }, { "carn_density", 40 },
            { "carn_pitch_spread", 0.1f }, { "carn_spray", 0.4f }, { "lapis_flt_cutoff", 1800 }, { "lapis_flt_res", 0.5f },
            { "lapis_unison", 3 }, { "vf_cutoff", 600 }, { "vf_env_amt", 0.5f }, { "env1_a", 2.5f }, { "env1_s", 0.8f }, { "env1_r", 2.f },
            { "env_amp_a", 0.4f }, { "env_amp_r", 2.f }, { "hall_mix", 0.35f } } },
        { "moss bloom", "Bloom", "pad warm moving", W(0.15f, 0.65f, 0.2f, { { "edge_l2c_amt", 0.4f }, { "edge_l2c_mode", 0 }, { "edge_c2g_amt", 0.3f },
            { "edge_c2g_mode", 1 }, { "lapis_unison", 7 }, { "lapis_detune", 0.25f }, { "lapis_spread", 1.f }, { "lapis_osc2_semi", 12 }, { "lapis_osc2_level", 0.35f },
            { "carn_table", 5 }, { "carn_density", 50 }, { "vf_cutoff", 900 }, { "vf_env_amt", 0.5f }, { "env1_a", 3.f }, { "env1_d", 2.f }, { "env1_s", 0.9f }, { "env1_r", 3.f },
            { "mm5_src", S(S_LFO1) }, { "mm5_dest", D("mix_x") }, { "mm5_amt", 0.15f }, { "lfo1_rate", 0.07f },
            { "choir_on", 1 }, { "choir_mix", 0.5f }, { "env_amp_a", 1.5f }, { "env_amp_r", 3.f }, { "hall_mix", 0.45f } }) },
        // ---------------- Mycel (organic textures)
        { "root choir", "Mycel", "organic vocal moving", W(0, 0.7f, 0.3f, B(BODY_BOX, 0.9f, 0.6f, 0.6f, 0.f, { { "lapis_unison", 5 }, { "lapis_detune", 0.2f },
            { "lapis_osc2_semi", 0 }, { "carn_table", 5 }, { "carn_density", 60 }, { "edge_l2c_amt", 0.5f },
            { "mm5_src", S(S_LFO1) }, { "mm5_dest", D("body_tune") }, { "mm5_amt", 0.2f }, { "lfo1_rate", 0.35f }, { "lfo1_shape", 5 },
            { "mm6_src", S(S_LFO3) }, { "mm6_dest", PITCH }, { "mm6_amt", 0.002f }, { "lfo3_rate", 4.8f }, { "lfo3_fade", 0.8f },
            { "choir_on", 1 }, { "env_amp_a", 0.6f }, { "env_amp_r", 2.f }, { "hall_mix", 0.35f } }, 0.f, 7.f)) },
        { "spore web", "Mycel", "organic grainy moving", W(0, 0.4f, 0.6f, { { "carn_source", 2 }, { "edge_l2c_amt", 0.7f }, { "edge_l2c_mode", 0 },
            { "mm2_amt", 0.4f }, { "ca1_clock", 4 }, { "ca1_rate", 6.f }, { "carn_size", 90 }, { "carn_density", 45 },
            { "env_amp_a", 0.4f }, { "env_amp_r", 2.f }, { "hall_mix", 0.35f } }) },
        // ---------------- Ether (ethereal)
        { "first light", "Ether", "ethereal airy", W(0.35f, 0, 0.65f, { { "gold_index", 0.1f }, { "gold_tilt", 0 }, { "gold_op1_ratio", 2 }, { "tilt_lowcut", 220 }, { "carn_table", 3 }, { "carn_size", 220 },
            { "carn_density", 30 }, { "carn_spray", 0.4f }, { "carn_pitch", 12 }, { "carn_pitch_spread", 0.1f },
            { "env_amp_a", 1.2f }, { "env_amp_r", 3.f }, { "tilt_tilt", 0.2f }, { "hall_mix", 0.55f }, { "hall_shimmer", 0.5f }, { "hall_decay", 9.f } }) },
        { "glass veil", "Ether", "ethereal moving bright", { { "mix_x", 0.9f }, { "mix_y", 0.1f }, { "carn_table", 3 }, { "carn_size", 200 }, { "carn_density", 25 },
            { "carn_spray", 0.3f }, { "carn_reverse", 0.3f }, { "carn_scatter", 0.9f }, { "carn_pitch", 12 }, { "edge_g2c_amt", 0.3f },
            { "edge_g2c_mode", 0 }, { "body_type", BODY_GLASS }, { "body_mix", 0.45f }, { "body_decay", 3.f }, { "body_tone", 0.7f }, { "body_pick", 0.3f },
            { "env_amp_a", 1.f }, { "env_amp_r", 3.f }, { "hall_mix", 0.5f }, { "hall_shimmer", 0.4f },
            { "hall_decay", 8.f }, { "lfo1_rate", 0.2f }, { "mm1_dest", -2 }, { "mm1_amt", 0.3f } } },
        // ---------------- Tide (slow motion)
        { "slow tide", "Tide", "moving dark", W(0.3f, 0.4f, 0.3f, { { "lfo1_rate", 0.08f }, { "vf_cutoff", 1200 }, { "mm1_amt", 0.25f },
            { "mm5_src", S(S_LFO2) }, { "mm5_dest", D("mix_x") }, { "mm5_amt", 0.25f }, { "lfo2_rate", 0.06f }, { "lfo2_shape", 1 },
            { "mm6_src", S(S_LFO3) }, { "mm6_dest", D("vf_cutoff") }, { "mm6_amt", 0.2f }, { "lfo3_rate", 0.11f },
            { "env_amp_a", 2.f }, { "env_amp_r", 4.f }, { "hall_mix", 0.45f }, { "hall_decay", 10.f } }) },
        { "deep current", "Tide", "dark moving", W(0.2f, 0.5f, 0.3f, { { "mm5_src", S(S_LFO2) }, { "mm5_dest", D("vf_cutoff") }, { "mm5_amt", 0.3f },
            { "lfo2_rate", 0.05f }, { "vf_cutoff", 900 }, { "lapis_osc1_oct", -1 }, { "env_amp_a", 3.f }, { "env_amp_r", 6.f },
            { "hall_decay", 15.f }, { "hall_mix", 0.5f } }) },
        // ---------------- Relic (worn, lo-fi)
        { "bronze lung", "Relic", "lo-fi dusty", W(0, 1, 0, B(BODY_TUBE, 0.35f, 0.4f, 0.3f, 0.f, { { "lapis_osc1_shape", 3 }, { "lapis_osc2_shape", 2 },
            { "lapis_osc2_semi", 12 }, { "lapis_osc2_level", 0.3f }, { "lapis_noise", 0.12f }, { "lapis_noise_color", 0.2f }, { "drift", 0.6f },
            { "mm5_src", S(S_LFO2) }, { "mm5_dest", PITCH }, { "mm5_amt", 0.003f }, { "lfo2_rate", 0.5f }, { "lfo2_mode", 1 },
            { "tilt_tilt", -0.4f }, { "tilt_highcut", 2600 }, { "tilt_lowcut", 120 }, { "choir_on", 1 },
            { "mm6_src", S(S_LFO3) }, { "mm6_dest", D("vf_cutoff") }, { "mm6_amt", 0.12f }, { "lfo3_shape", 5 }, { "lfo3_rate", 0.9f }, { "vf_cutoff", 2200 },
            { "forge_on", 1 }, { "forge_drive", 0.15f }, { "forge_fold", 0.2f }, { "forge_mix", 0.4f }, { "choir_mix", 0.3f },
            { "env_amp_a", 0.08f }, { "env_amp_r", 0.5f }, { "hall_mix", 0.3f } })) },
        { "faded letter", "Relic", "lo-fi warped", W(1, 0, 0, { { "gold_algo", 4 }, { "gold_index", 0.3f }, { "gold_op2_ratio", 1 }, { "gold_tilt", 0.6f },
            { "forge_on", 1 }, { "forge_drive", 0.2f }, { "forge_fold", 0.15f }, { "forge_tone", 0.3f }, { "forge_mix", 0.6f },
            { "tilt_tilt", -0.5f }, { "tilt_highcut", 3800 }, { "lapis_noise", 0.08f }, { "drift", 0.6f },
            { "mm5_src", S(S_LFO2) }, { "mm5_dest", PITCH }, { "mm5_amt", 0.002f }, { "lfo2_rate", 0.7f }, { "lfo2_mode", 1 },
            { "env_amp_a", 0.002f }, { "env_amp_d", 2.f }, { "env_amp_s", 0.3f }, { "env_amp_r", 0.6f } }) },
        // ---------------- Lattice (Wolfram rule patterns)
        { "rule thirty", "Lattice", "rhythmic bright", { { "arp_on", 1 }, { "arp_mode", 5 }, { "arp_octaves", 2 }, { "arp_ratchet", 3 }, { "arp_ratchet_src", 1 },
            { "arp_ratchet_pitch", 12 }, { "ca1_clock", 6 }, { "ca1_seed", 0 }, { "mix_y", 0.8f }, { "gold_algo", 4 },
            { "gold_index", 0.5f }, { "gold_tilt", 0.8f }, { "env_amp_d", 0.25f }, { "env_amp_s", 0.2f }, { "env_amp_r", 0.2f },
            { "echo_on", 1 }, { "echo_mix", 0.3f } } },
        { "cell rain", "Lattice", "rhythmic", { { "arp_on", 1 }, { "arp_mode", 5 }, { "arp_rate", 4 }, { "ca1_rule", 90 }, { "mix_x", 0.8f }, { "mix_y", 0.2f },
            { "carn_size", 40 }, { "env_amp_d", 0.2f }, { "env_amp_s", 0.f }, { "echo_on", 1 }, { "echo_mix", 0.35f } } },
        // ---------------- Pulse (rhythmic drive)
        { "iron pulse", "Pulse", "rhythmic dark", { { "arp_on", 1 }, { "arp_mode", 0 }, { "arp_rate", 3 }, { "arp_ratchet", 2 }, { "mix_y", 0.5f },
            { "vf_cutoff", 900 }, { "vf_env_amt", 0.6f }, { "env1_a", 0.001f }, { "env1_d", 0.2f }, { "env1_s", 0.f },
            { "forge_on", 1 }, { "forge_drive", 0.35f } } },
        { "gate engine", "Pulse", "rhythmic gated", W(0, 1, 0, { { "lapis_unison", 5 }, { "lapis_detune", 0.25f }, { "lapis_osc2_semi", 0 }, { "lapis_osc2_level", 0.3f },
            { "vf_cutoff", 900 }, { "vf_res", 0.2f }, { "mm5_src", S(S_LFO1) }, { "mm5_dest", D("vf_cutoff") }, { "mm5_amt", 0.35f },
            { "lfo1_shape", 3 }, { "lfo1_sync", 7 }, { "mm1_amt", 0 },
            { "env_amp_a", 0.005f }, { "env_amp_s", 1.f }, { "env_amp_r", 0.2f }, { "echo_on", 1 }, { "echo_mix", 0.2f }, { "hall_mix", 0.25f } }) },
    };
    return list;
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
        { "high meridian", -1.0f },
        { "sky wire", 2.5f },
        { "amber stitch", 8.6f },
        { "dew spindle", 2.0f },
        { "rain lantern", 1.3f },
        { "dusk gourd", 10.7f },
        { "pebble dance", 2.8f },
        { "jade cricket", 8.3f },
        { "velvet hour", -3.7f },
        { "open window", -1.2f },
        { "white corona", -4.1f },
        { "far eclipse", 7.5f },
        { "ore bell", -1.2f },
        { "lamp parlour", 7.5f },
        { "gold strata", 1.2f },
        { "sun forge", -10.1f },
        { "indigo drift", -0.3f },
        { "night tiles", 2.0f },
        { "ember dust", 5.2f },
        { "ash cloud", 11.3f },
        { "copper bloom", 1.8f },
        { "moss bloom", 9.9f },
        { "root choir", 12.0f },
        { "spore web", 8.3f },
        { "first light", 7.2f },
        { "glass veil", 12.0f },
        { "slow tide", 3.1f },
        { "deep current", 3.8f },
        { "bronze lung", -5.3f },
        { "faded letter", -11.6f },
        { "rule thirty", 8.7f },
        { "cell rain", 12.0f },
        { "iron pulse", -5.4f },
        { "gate engine", 1.8f },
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
