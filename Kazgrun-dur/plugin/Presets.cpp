// Factory presets: 120 in ten instrument categories, each also sorted into one of
// Wolfram's four behaviour classes (see behaviourOf). Each preset is a list of overrides
// applied on top of every parameter's default (see KazgrunProcessor::loadPreset).
#include "PluginProcessor.h"

using namespace kz;

const juce::StringArray& KazgrunProcessor::families() {
    static const juce::StringArray f { "Bass", "Lead", "Pluck", "Keys", "Acoustic", "Bell", "Pad", "Atmosphere", "Texture", "Sequence" };
    return f;
}

// What each category holds, shown beside its name.
juce::String KazgrunProcessor::familyKind(const juce::String& family) {
    static const juce::StringArray k { "low end", "solo lines", "short notes", "played chords", "wood, reed & string", "bells & metal",
                                       "sustained beds", "air & drones", "grain & noise", "patterns & arps" };
    const int i = families().indexOf(family);
    return i >= 0 ? k[i] : family == "User" ? juce::String("your presets") : juce::String();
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
float S(int src) { return (float)src; }
enum { BODY_WOOD = 1, BODY_STRING, BODY_TUBE, BODY_GLASS, BODY_METAL, BODY_BOX };
// body stage settings added to a preset
V B(int type, float mix, float decay, float tone, float pick, V v, float keytrack = 1.f, float tune = 0.f) {
    v.push_back({ "body_type", (float)type }); v.push_back({ "body_mix", mix }); v.push_back({ "body_decay", decay });
    v.push_back({ "body_tone", tone }); v.push_back({ "body_pick", pick }); v.push_back({ "body_keytrack", keytrack });
    v.push_back({ "body_tune", tune });
    return v;
}
V cat(V a, const V& b) { a.insert(a.end(), b.begin(), b.end()); return a; }
V operator+(V a, const V& b) { return cat(std::move(a), b); }
// rule tone: rule, mode (0 wave, 1 spectrum), generation every `step` cycles,
// morph, and how much of it each core plays (all three, so whichever core sounds uses it)
V rt(int rule, int mode, float step, float morph, float amount, int width = 16) {
    return { { "rt_rule", (float)rule }, { "rt_mode", (float)mode }, { "rt_step", step }, { "rt_morph", morph },
             { "rt_width", (float)width }, { "rt_gold", amount }, { "rt_lapis", amount }, { "rt_carn", amount } };
}
V amp(float a, float d, float s, float r) { return { { "env_amp_a", a }, { "env_amp_d", d }, { "env_amp_s", s }, { "env_amp_r", r } }; }
// voice filter cutoff with an Env 1 sweep
V fenv(float cutoff, float amt, float a, float d, float s) {
    return { { "vf_cutoff", cutoff }, { "vf_env_amt", amt }, { "env1_a", a }, { "env1_d", d }, { "env1_s", s } };
}
// one mod matrix slot (5..16 are free in every preset)
V mod(int slot, int src, float dest, float amt) {
    static const char* names[17][3] = {
        {}, { "mm1_src", "mm1_dest", "mm1_amt" }, { "mm2_src", "mm2_dest", "mm2_amt" }, { "mm3_src", "mm3_dest", "mm3_amt" }, { "mm4_src", "mm4_dest", "mm4_amt" },
        { "mm5_src", "mm5_dest", "mm5_amt" }, { "mm6_src", "mm6_dest", "mm6_amt" }, { "mm7_src", "mm7_dest", "mm7_amt" }, { "mm8_src", "mm8_dest", "mm8_amt" },
        { "mm9_src", "mm9_dest", "mm9_amt" }, { "mm10_src", "mm10_dest", "mm10_amt" }, { "mm11_src", "mm11_dest", "mm11_amt" }, { "mm12_src", "mm12_dest", "mm12_amt" },
        { "mm13_src", "mm13_dest", "mm13_amt" }, { "mm14_src", "mm14_dest", "mm14_amt" }, { "mm15_src", "mm15_dest", "mm15_amt" }, { "mm16_src", "mm16_dest", "mm16_amt" } };
    return { { names[slot][0], S(src) }, { names[slot][1], dest }, { names[slot][2], amt } };
}
// pitch vibrato from LFO 3
V vib(int slot, float rate, float depth, float fade) { return cat(mod(slot, S_LFO3, PITCH, depth), { { "lfo3_rate", rate }, { "lfo3_fade", fade } }); }
V arp(int mode, int rate, int octaves, float gate) { return { { "arp_on", 1 }, { "arp_mode", (float)mode }, { "arp_rate", (float)rate }, { "arp_octaves", (float)octaves }, { "arp_gate", gate } }; }
// note repeats: count, rate (choice index), fade, pitch step, sequence (0 all, 1/2 Wolfram, 3 random), gate
V rpt(int count, int rate, float fade, int pitch, int seq, float gate) {
    return { { "rpt_on", 1 }, { "rpt_count", (float)count }, { "rpt_rate", (float)rate }, { "rpt_decay", fade }, { "rpt_pitch", (float)pitch },
             { "rpt_seq", (float)seq }, { "rpt_gate", gate } };
}
constexpr float PAN = 2.f;     // destList index of pan
// several parts in one list; a later value for the same parameter wins
V all(std::initializer_list<V> parts) { V out; for (const auto& p : parts) out.insert(out.end(), p.begin(), p.end()); return out; }
V echo(int sync, float fb, float mix, float damp = 0.3f) {
    return { { "echo_on", 1 }, { "echo_sync", (float)sync }, { "echo_fb", fb }, { "echo_mix", mix }, { "echo_damp", damp } };
}
V hall(float mix, float decay = 4.f, float shimmer = 0.f, float predelay = 0.02f) {
    return { { "hall_mix", mix }, { "hall_decay", decay }, { "hall_shimmer", shimmer }, { "hall_predelay", predelay } };
}
V dry() { return { { "hall_on", 0 } }; }
V forge(float drive, float fold, float mix, float tone = 0.5f) {
    return { { "forge_on", 1 }, { "forge_drive", drive }, { "forge_fold", fold }, { "forge_mix", mix }, { "forge_tone", tone } };
}
V choir(float mix, float depth, float rate, float width = 0.8f) {
    return { { "choir_on", 1 }, { "choir_mix", mix }, { "choir_depth", depth }, { "choir_rate", rate }, { "choir_width", width } };
}
V lfo(int n, int shape, float rate, int sync = 0, bool global = false) {
    static const char* ids[4][4] = { {}, { "lfo1_shape", "lfo1_rate", "lfo1_sync", "lfo1_mode" }, { "lfo2_shape", "lfo2_rate", "lfo2_sync", "lfo2_mode" },
                                     { "lfo3_shape", "lfo3_rate", "lfo3_sync", "lfo3_mode" } };
    return { { ids[n][0], (float)shape }, { ids[n][1], rate }, { ids[n][2], (float)sync }, { ids[n][3], global ? 1.f : 0.f } };
}
V env2(float a, float d, float s, float r = 0.3f) { return { { "env2_a", a }, { "env2_d", d }, { "env2_s", s }, { "env2_r", r } }; }
V curve(int slot, int c) {
    static const char* ids[17] = { "", "mm1_curve", "mm2_curve", "mm3_curve", "mm4_curve", "mm5_curve", "mm6_curve", "mm7_curve", "mm8_curve",
                                   "mm9_curve", "mm10_curve", "mm11_curve", "mm12_curve", "mm13_curve", "mm14_curve", "mm15_curve", "mm16_curve" };
    return { { ids[slot], (float)c } };
}
// the rule lane of the arp (arpLane) or of note repeats: rule, seed (0 centre, 1 random,
// 2 note, 3 flow) and what the rule drives
V lane(bool arpLane, int rule, int seed, float accent, int pitch, float gate, float pan, float echoThrow, float cutoff) {
    if (arpLane)
        return { { "arp_rule", (float)rule }, { "arp_rule_seed", (float)seed }, { "arp_r_accent", accent }, { "arp_r_pitch", (float)pitch },
                 { "arp_r_gate", gate }, { "arp_r_pan", pan }, { "arp_r_echo", echoThrow }, { "arp_r_cutoff", cutoff } };
    return { { "rpt_rule", (float)rule }, { "rpt_rule_seed", (float)seed }, { "rpt_r_accent", accent }, { "rpt_r_pitch", (float)pitch },
             { "rpt_r_gate", gate }, { "rpt_r_pan", pan }, { "rpt_r_echo", echoThrow }, { "rpt_r_cutoff", cutoff } };
}
// arp hits: ratchets, fade, pitch step, trigger (0 always, 1 rule, 2 rule inverse, 3 random)
V hits(int n, float fade, int pitch, int trigger) {
    return { { "arp_ratchet", (float)n }, { "arp_ratchet_decay", fade }, { "arp_ratchet_pitch", (float)pitch }, { "arp_ratchet_src", (float)trigger } };
}
// a single Lapis oscillator (osc 2 silent): shape 0 sine, 1 tri, 2 saw, 3 square, 4 pulse
V osc(int shape, int oct = 0) { return { { "lapis_osc1_shape", (float)shape }, { "lapis_osc1_oct", (float)oct }, { "lapis_osc1_level", 1.f }, { "lapis_osc2_level", 0 } }; }
V osc2(int shape, int oct, int semi, float fine, float level) {
    return { { "lapis_osc2_shape", (float)shape }, { "lapis_osc2_oct", (float)oct }, { "lapis_osc2_semi", (float)semi }, { "lapis_osc2_fine", fine }, { "lapis_osc2_level", level } };
}
V mono(float glide = 0.f) { return { { "play_mode", glide > 0 ? 2.f : 1.f }, { "glide", glide } }; }
// Gold: algorithm, index, feedback and the four ratios (Free snap when any ratio is fractional)
V fm(int algo, float index, float fb, float r1, float r2, float r3, float r4, bool harmonic = true) {
    return { { "gold_algo", (float)algo }, { "gold_index", index }, { "gold_feedback", fb }, { "gold_op1_ratio", r1 }, { "gold_op2_ratio", r2 },
             { "gold_op3_ratio", r3 }, { "gold_op4_ratio", r4 }, { "gold_ratio_snap", harmonic ? 1.f : 0.f } };
}
V fmlv(float l1, float l2, float l3, float l4, float tilt = 0.f) {
    return { { "gold_op1_level", l1 }, { "gold_op2_level", l2 }, { "gold_op3_level", l3 }, { "gold_op4_level", l4 }, { "gold_tilt", tilt } };
}
// Carnelian grains: table, size ms, density /s, window, spray, scatter
V grains(int table, float size, float density, float window, float spray, float scatter) {
    return { { "carn_source", 0 }, { "carn_table", (float)table }, { "carn_size", size }, { "carn_density", density }, { "carn_window", window },
             { "carn_spray", spray }, { "carn_scatter", scatter } };
}
V vf(float cutoff, float res, int type = 0, int slope = 1, bool ladder = false, float drive = 0.f) {
    return { { "vf_cutoff", cutoff }, { "vf_res", res }, { "vf_type", (float)type }, { "vf_slope", (float)slope }, { "vf_ladder", ladder ? 1.f : 0.f }, { "vf_drive", drive } };
}
// one cross-feed edge: g2l, g2c, l2g, l2c, c2g, c2l; mode 0 feed, 1 mod, 2 ring
V edge(const char* which, float amt, int mode) {
    static const char* ids[6][3] = { { "g2l", "edge_g2l_amt", "edge_g2l_mode" }, { "g2c", "edge_g2c_amt", "edge_g2c_mode" }, { "l2g", "edge_l2g_amt", "edge_l2g_mode" },
                                     { "l2c", "edge_l2c_amt", "edge_l2c_mode" }, { "c2g", "edge_c2g_amt", "edge_c2g_mode" }, { "c2l", "edge_c2l_amt", "edge_c2l_mode" } };
    for (auto& e : ids) if (juce::String(which) == e[0]) return { { e[1], amt }, { e[2], (float)mode } };
    return {};
}
}

const std::vector<KazgrunProcessor::Preset>& KazgrunProcessor::presets() {
    // Ten different archetypes per family. Moods drawn from conceptual electronica, artistic
    // techno and glitch-pop; every sound is original. Effects only where they help.
    static const std::vector<Preset> list {
        // ---------------- Undertow (bass)
        { "Deep Sub", "Bass", "bass dark static", W(0, 1, 0, all({ osc(0, -1), mono(0.03f), { { "lapis_sub", 0.35f }, { "drift", 0.02f } },
            vf(320, 0.1f), amp(0.003f, 0.4f, 0.9f, 0.12f), { { "hall_mix", 0 } } })) },
        { "Grit Bass", "Bass", "bass dark moving", W(0, 1, 0, all({ osc(2, -1), osc2(3, -1, 0, 9, 0.7f), mono(),
            vf(380, 0.55f, 0, 1, true, 0.6f), lfo(1, 1, 1, 8), mod(5, S_LFO1, D("vf_cutoff"), 0.17f), { { "mm1_amt", 0 } },
            forge(0.7f, 0.25f, 0.8f, 0.35f), amp(0.005f, 0.3f, 1.f, 0.18f), hall(0.08f, 2.f) , { { "seal_ceiling", -4.0f } }})) + rt(30, 0, 32.0f, .7f, .6f) },
        { "Sieve Reese", "Bass", "bass dark moving", W(0, 1, 0, all({ osc(2, -1), mono(), { { "lapis_unison", 5 }, { "lapis_detune", 0.35f }, { "lapis_spread", 0.6f } },
            vf(900, 0.15f), lfo(2, 0, 0.15f), mod(5, S_LFO2, D("lapis_detune"), 0.12f), mod(6, S_LFO2, D("vf_cutoff"), 0.05f),
            amp(0.01f, 0.5f, 1.f, 0.25f), hall(0.06f, 2.f) , { { "ca_sieve_oct", -1 }, { "ca_sieve", 0.7f }, { "ca_sieve_unit", 0 }, { "ca_sieve_res", 0.4f }, { "ca_sieve_glide", 0.08f }, { "ca_sieve_root", 1 }, { "ca1_rule", 54 }, { "ca1_clock", 1 }, { "ca1_seed", 0 } } })) },
        { "Walking Bass", "Bass", "bass moving repeats", W(0, 1, 0, all({ osc(2, -1), mono(0.06f), vf(260, 0.82f, 0, 0), fenv(260, 0.65f, 0.001f, 0.18f, 0),
            rpt(4, 3, 0.4f, 12, 1, 0.5f), lane(false, 90, 2, 0.6f, 0, 0.3f, 0, 0, 0.5f), { { "vf_drive", 0.3f } },
            echo(3, 0.3f, 0.15f), amp(0.001f, 0.3f, 0.7f, 0.08f), hall(0.02f) })) + rt(110, 0, 16.0f, .5f, .5f) },
        { "Punch Bass", "Bass", "bass bright", W(1, 0, 0, all({ mono(), fm(1, 0.35f, 0.25f, 1, 1, 3.5f, 1, false), fmlv(1, 0.9f, 0.35f, 0, 0.4f),
            { { "gold_keytrack", -0.4f } }, env2(0.001f, 0.25f, 0), mod(5, S_ENV2, D("gold_index"), 0.5f), { { "mm1_amt", 0 } },
            amp(0.001f, 0.6f, 0.4f, 0.1f), hall(0.04f) })) },
        { "Bouncy Bass", "Bass", "bass rhythmic bright repeats", W(0, 1, 0, all({ osc(2, -1), mono(0.08f), vf(300, 0.85f, 0, 1, true), fenv(300, 0.7f, 0.001f, 0.18f, 0),
            rpt(4, 3, 0.1f, 0, 1, 0.6f), lane(false, 184, 3, 0.8f, 12, 0.5f, 0, 0, 0.6f), forge(0.4f, 0, 0.6f, 0.6f),
            amp(0.001f, 0.25f, 0.8f, 0.08f), hall(0.03f) })) },
        { "Crushed Bass", "Bass", "bass bright rhythmic repeats", W(0.3f, 0.7f, 0, all({ osc(3, -1), fm(1, 0.3f, 0, 0.5f, 1, 1, 1, false),
            forge(0.35f, 0.6f, 0.5f, 0.7f), rpt(6, 5, 0.25f, 0, 3, 0.35f), lane(false, 30, 1, 0.5f, 0, 0.4f, 0.8f, 0, 0.5f),
            lfo(3, 4, 1, 7), mod(5, S_LFO3, PITCH, 0.02f), amp(0.001f, 0.2f, 0.7f, 0.06f), hall(0.05f) , { { "seal_ceiling", -7.0f } }})) },
        { "Grain Bass", "Bass", "bass dark moving", W(0, 0.2f, 0.8f, all({ osc(0, -2), grains(15, 300, 40, 0.8f, 0.2f, 0.3f), { { "carn_pitch", -12 } },
            lfo(1, 0, 0.1f), mod(5, S_LFO1, D("carn_position"), 0.2f), { { "mm1_amt", 0 } }, amp(0.4f, 1.f, 1.f, 1.5f), hall(0.2f, 6.f) })) },
        { "Upright Bass", "Bass", "bass woody", W(0, 1, 0, B(BODY_STRING, 0.6f, 1.2f, 0.3f, 0.9f, all({ osc(1, -1), mono(), { { "lapis_sub", 0.45f } },
            vf(1500, 0.1f), fenv(1500, 0.3f, 0.001f, 0.15f, 0), amp(0.001f, 0.9f, 0, 0.2f), hall(0.05f) }))) },
        { "Thump Bass", "Bass", "bass dark rhythmic", W(0, 1, 0, all({ osc(2, -1), osc2(2, -1, 10, 0, 0.6f), { { "lapis_sub", 0.5f } },
            vf(600, 0.3f), fenv(600, 0.5f, 0.001f, 0.12f, 0), amp(0.002f, 0.25f, 0, 0.2f), echo(3, 0.55f, 0.35f, 0.6f), hall(0.2f, 3.f) })) + rt(90, 1, 4.0f, .2f, .7f) },

        // ---------------- Spire (lead)
        { "Silver Lead", "Lead", "lead bright", W(0, 1, 0, all({ osc(2), osc2(2, 0, 0, 7, 0.8f), mono(0.05f), vf(1800, 0.55f), fenv(1800, 0.5f, 0.001f, 0.25f, 0.4f),
            vib(5, 5.5f, 0.006f, 0.8f), amp(0.01f, 0.3f, 0.9f, 0.25f), echo(1, 0.3f, 0.15f), hall(0.15f) })) },
        { "Stutter Lead", "Lead", "lead bright repeats rhythmic", W(0, 1, 0, all({ osc(2), osc2(2, 1, 5, 0, 0.7f), { { "lapis_sync", 1 } }, vf(5000, 0.2f),
            rpt(3, 3, 0.3f, 0, 0, 0.6f), lane(false, 110, 2, 0.4f, 12, 0, 0.6f, 0.5f, 0), amp(0.001f, 0.15f, 0.5f, 0.1f), hall(0.15f) })) + rt(30, 1, 2.0f, 0.0f, .8f) },
        { "Dark Horn", "Lead", "lead dark", W(0, 1, 0, all({ osc(3), mono(0.25f), { { "lapis_sub", 0.4f } }, vf(1100, 0.4f, 0, 1, true, 0.8f),
            forge(0.85f, 0.1f, 1.f, 0.3f), lfo(2, 1, 0.3f), mod(5, S_LFO2, PITCH, 0.004f), amp(0.02f, 0.4f, 1.f, 0.4f), hall(0.18f, 5.f) })) },
        { "Glass Whistle", "Lead", "lead bright static", W(1, 0, 0, all({ mono(0.03f), fm(3, 0.45f, 0.1f, 1, 3, 7, 1), fmlv(1, 0.7f, 0.5f, 0.3f, 0.5f),
            vib(5, 4.5f, 0.004f, 1.f), choir(0.3f, 0.4f, 0.4f), amp(0.005f, 1.2f, 0.6f, 0.4f), hall(0.2f) })) + rt(90, 1, 24.0f, .5f, .5f) },
        { "Fuzz Lead", "Lead", "lead bright", W(0.5f, 0.5f, 0, all({ osc(2), mono(), fm(1, 0.2f, 0, 1.41f, 1, 1, 1, false), edge("g2l", 0.9f, 2),
            vf(3000, 0.3f), forge(0.6f, 0.2f, 1.f), { { "seal_ceiling", -10 } }, amp(0.005f, 0.3f, 0.9f, 0.2f), hall(0.1f) })) },
        { "Crystal Lead", "Lead", "lead bright repeats", W(0, 1, 0, all({ osc(0, 1), osc2(1, 1, 0, 3, 0.5f), rpt(4, 4, 0.3f, 0, 1, 0.5f),
            lane(false, 150, 2, 0.5f, 7, 0.4f, 0.9f, 0, 0), forge(0.3f, 0.35f, 0.4f, 0.8f), amp(0.002f, 0.2f, 0.7f, 0.2f), hall(0.3f, 4.f, 0.3f) })) },
        { "Vocal Lead", "Lead", "lead moving", W(0, 0.7f, 0.3f, all({ osc(2), osc2(2, 0, 0, 8, 0.8f), mono(0.04f), { { "lapis_noise", 0.3f }, { "lapis_noise_color", 0.6f } }, grains(3, 120, 90, 0.9f, 0.1f, 0.2f), lfo(1, 1, 0.25f),
            mod(5, S_LFO1, D("carn_position"), 0.4f), { { "mm1_amt", 0 } }, vib(6, 4.f, 0.012f, 0.3f), choir(0.5f, 0.6f, 0.3f, 1.f),
            amp(0.15f, 0.5f, 0.9f, 0.5f), hall(0.25f) })) + rt(110, 1, 12.0f, .8f, .6f) },
        { "Lone Sine", "Lead", "lead bright", W(0, 1, 0, all({ osc(0, 1), mono(0.08f), { { "lapis_noise", 0.15f }, { "lapis_noise_color", 0.7f } },
            vib(5, 6.f, 0.008f, 1.2f), amp(0.06f, 0.3f, 0.9f, 0.6f), echo(5, 0.35f, 0.2f), hall(0.4f, 6.f, 0.2f) })) },
        { "Soaring Lead", "Lead", "lead moving", W(0, 1, 0, all({ osc(4), osc2(4, 0, 0, -6, 0.7f), mono(), lfo(2, 1, 0.8f), mod(5, S_LFO2, D("lapis_osc1_pw"), 0.3f),
            mod(6, S_LFO2, D("lapis_osc2_pw"), -0.3f), vf(4000, 0.15f), choir(0.5f, 0.6f, 0.35f), amp(0.01f, 0.3f, 0.85f, 0.3f), hall(0.15f) })) },
        { "Glitch Lead", "Lead", "lead bright rhythmic", W(0, 1, 0, all({ osc(1), mono(), { { "lapis_osc1_level", 1.f }, { "lapis_noise", 1.f }, { "lapis_noise_color", 0.4f },
            { "lapis_flt_type", 1 }, { "lapis_flt_cutoff", 1500 }, { "lapis_flt_res", 0.4f }, { "lapis_flt_keytrack", 1.f } },
            lfo(3, 4, 1, 7), mod(5, S_LFO3, D("lapis_flt_cutoff"), 0.15f), forge(0.5f, 0, 0.5f, 0.6f), echo(4, 0.3f, 0.2f), amp(0.005f, 0.2f, 0.9f, 0.15f), hall(0.1f) })) },

        // ---------------- Filament (pluck & bounce)
        { "Silk Pluck", "Pluck", "pluck bright", W(1, 0, 0, all({ fm(1, 0.3f, 0, 1, 2, 1, 1), fmlv(1, 0.8f, 0.2f, 0), env2(0.001f, 0.12f, 0),
            mod(5, S_ENV2, D("gold_index"), 0.5f), { { "mm1_amt", 0 } }, amp(0.001f, 0.5f, 0, 0.4f), echo(3, 0.45f, 0.3f), hall(0.25f) })) },
        { "Loop Pluck", "Pluck", "pluck rhythmic", W(0, 1, 0, all({ osc(1), vf(1800, 0.2f), fenv(1800, 0.4f, 0.001f, 0.15f, 0), arp(2, 3, 2, 0.35f),
            { { "arp_swing", 0.2f } }, lane(true, 90, 0, 0.7f, 0, 0, 0, 0, 0.4f), amp(0.001f, 0.25f, 0, 0.15f), hall(0.2f) })) + rt(54, 0, 6.0f, .3f, .6f) },
        { "Rain Pluck", "Pluck", "pluck bright moving repeats", W(0, 1, 0, B(BODY_GLASS, 0.3f, 0.6f, 0.7f, 0.8f, all({ osc(2), osc2(2, 1, 0, 6, 0.4f),
            vf(3500, 0.25f), fenv(3500, 0.3f, 0.001f, 0.1f, 0), rpt(5, 4, 0.35f, -5, 0, 0.4f), lane(false, 30, 1, 0, 0, 0, 0.9f, 0, 0),
            amp(0.001f, 0.2f, 0, 0.15f), echo(2, 0.3f, 0.12f), hall(0.25f) }))) },
        { "Skip Pluck", "Pluck", "pluck repeats", W(0, 1, 0, B(BODY_GLASS, 0.4f, 0.5f, 0.6f, 0.8f, all({ osc(0), rpt(8, 3, 0.45f, 0, 0, 0.4f),
            lane(false, 30, 0, 0, 0, 0, 0.4f, 0, 0), amp(0.001f, 0.12f, 0, 0.1f), echo(2, 0.2f, 0.12f), hall(0.2f) }))) },
        { "Sharp Pluck", "Pluck", "pluck bright", W(0, 0.5f, 0.5f, all({ osc(2), osc2(2, 1, 0, 0, 0.6f), grains(8, 40, 120, 0.5f, 0, 0), vf(3000, 0.3f), fenv(3000, 0.5f, 0.001f, 0.06f, 0),
            amp(0.001f, 0.28f, 0, 0.1f), { { "tilt_tilt", 0.4f } }, hall(0.05f) })) },
        { "Bounce Pluck", "Pluck", "pluck bounce", W(0, 1, 0, all({ osc(3), vf(1200, 0.6f), fenv(1200, 0.5f, 0.001f, 0.2f, 0), env2(0.001f, 0.25f, 0),
            mod(5, S_ENV2, PITCH, 0.25f), amp(0.001f, 0.35f, 0, 0.15f), hall(0.1f) })) },
        { "Needle Pluck", "Pluck", "pluck rhythmic repeats", W(1, 0, 0, all({ fm(1, 0.1f, 0, 2, 1, 1, 1), rpt(8, 5, 0.2f, 0, 1, 0.2f),
            lane(false, 30, 1, 0.6f, 12, 0, 1.f, 0.6f, 0), amp(0.001f, 0.06f, 0, 0.03f), { { "echo_sync", 4 }, { "echo_fb", 0.4f } }, hall(0.15f) })) },
        { "Sugar Pluck", "Pluck", "pluck bright", W(0, 1, 0, all({ osc(2), { { "lapis_unison", 3 }, { "lapis_detune", 0.2f } }, vf(2500, 0.2f),
            fenv(2500, 0.5f, 0.001f, 0.3f, 0.1f), choir(0.6f, 0.5f, 0.5f), amp(0.001f, 0.6f, 0.2f, 0.5f), hall(0.35f, 5.f, 0.35f) })) + rt(150, 1, 2.0f, 0.0f, .6f) },
        { "Water Drop", "Pluck", "pluck dark", W(0, 1, 0, B(BODY_BOX, 0.7f, 0.6f, 0.3f, 0.7f, all({ osc(0, -1), vf(900, 0.1f), amp(0.001f, 0.5f, 0, 0.2f), hall(0.1f) }))) },
        { "Rule Pluck", "Pluck", "pluck rhythmic moving", W(1, 0, 0, all({ fm(1, 0.35f, 0, 1, 3, 1, 1), fmlv(1, 0.6f, 0.2f, 0), arp(5, 3, 3, 0.4f),
            hits(2, 0.4f, 12, 1), lane(true, 90, 2, 0.5f, 7, 0.4f, 0.8f, 0.7f, 0.5f), { { "echo_sync", 2 }, { "echo_fb", 0.45f } },
            amp(0.001f, 0.3f, 0, 0.2f), hall(0.2f) })) + rt(110, 0, 3.0f, .2f, .8f) },

        // ---------------- Hollow (wood & acoustic)
        { "Low Marimba", "Acoustic", "wood dark", W(0, 1, 0, B(BODY_WOOD, 0.8f, 0.5f, 0.4f, 0.8f, all({ osc(0), vf(2000, 0.1f), amp(0.001f, 0.6f, 0, 0.25f), hall(0.12f) }))) },
        { "Glass Marimba", "Acoustic", "wood bright", W(0, 1, 0, B(BODY_GLASS, 0.5f, 0.8f, 0.7f, 0.9f, all({ osc(0, 1), { { "drift", 0.3f } }, amp(0.001f, 0.9f, 0, 0.3f), hall(0.15f) }))) },
        { "Reed Organ", "Acoustic", "wood static", W(0, 1, 0, B(BODY_TUBE, 0.5f, 0.8f, 0.5f, 0.2f, all({ osc(3), mono(0.03f), { { "lapis_noise", 0.15f }, { "lapis_noise_color", 0.6f } },
            vf(2400, 0.25f), vib(5, 5.5f, 0.007f, 0.4f), amp(0.06f, 0.2f, 0.9f, 0.15f), hall(0.15f) }))) + rt(110, 0, 64.0f, .9f, .4f) },
        { "Soft Nylon", "Acoustic", "wood dark", W(0, 1, 0, B(BODY_STRING, 0.7f, 1.5f, 0.3f, 0.7f, all({ osc(2, -1), vf(1000, 0.1f), amp(0.001f, 1.5f, 0, 0.5f), hall(0.15f) }))) },
        { "Accordion Air", "Acoustic", "wood moving", W(0, 1, 0, all({ osc(2), osc2(2, 1, 0, 8, 0.4f), vf(2500, 0.15f), choir(0.6f, 0.3f, 5.5f),
            amp(0.12f, 0.2f, 1.f, 0.3f), hall(0.15f) })) },
        { "Drone Reed", "Acoustic", "wood static", W(0, 1, 0, B(BODY_STRING, 0.7f, 6.f, 0.8f, 0.5f, all({ osc(2), vf(3000, 0.1f), choir(0.3f, 0.3f, 0.2f),
            amp(0.01f, 6.f, 0, 3.f), hall(0.3f, 6.f) }))) + rt(30, 1, 96.0f, .9f, .6f) },
        { "Felt Piano", "Acoustic", "wood dark", W(0.4f, 0.6f, 0, B(BODY_BOX, 0.45f, 1.6f, 0.15f, 0.8f, all({ osc(1), fm(1, 0.15f, 0, 1, 1, 1, 1),
            vf(1400, 0.1f), amp(0.002f, 2.5f, 0, 0.8f), hall(0.35f, 5.f) }))) },
        { "Rain Kalimba", "Acoustic", "wood moving", W(0, 1, 0, B(BODY_STRING, 0.6f, 2.f, 0.5f, 0, all({ osc(2), { { "lapis_noise", 0.15f } }, vib(5, 5.f, 0.005f, 1.2f),
            lfo(2, 0, 0.3f), mod(6, S_LFO2, D("vf_cutoff"), 0.05f), vf(2200, 0.1f), amp(0.35f, 0.5f, 0.9f, 0.6f), hall(0.25f) }))) },
        { "Tube Mallet", "Acoustic", "wood bright", W(1, 0, 0, B(BODY_TUBE, 0.6f, 1.4f, 0.45f, 0.4f, all({ fm(7, 0.3f, 0, 1, 2, 1, 1), fmlv(1, 0.5f, 0.3f, 0),
            amp(0.001f, 1.4f, 0, 0.9f), echo(3, 0.35f, 0.25f, 0.5f), hall(0.2f) }))) },
        { "Clay Drum", "Acoustic", "wood rhythmic repeats", W(0, 1, 0, B(BODY_BOX, 0.7f, 0.25f, 0.4f, 1.f, all({ osc(0, -1), { { "lapis_noise", 0.3f } },
            env2(0.001f, 0.06f, 0), mod(5, S_ENV2, PITCH, 0.15f), rpt(4, 3, 0.2f, 0, 1, 0.5f), lane(false, 54, 2, 0.9f, 0, 0, 0.4f, 0, 0.3f),
            amp(0.001f, 0.25f, 0, 0.1f), hall(0.08f) }))) },

        // ---------------- Corona (bells & metal)
        { "Tower Bell", "Bell", "bell dark", W(1, 0, 0, all({ fm(4, 0.5f, 0, 0.5f, 0.7f, 0.5f, 1.38f, false), fmlv(1, 0.7f, 0.8f, 0.6f), amp(0.001f, 6.f, 0, 4.f),
            hall(0.4f, 8.f) })) },
        { "Temple Bells", "Bell", "bell bright moving repeats", W(1, 0, 0, B(BODY_GLASS, 0.6f, 2.5f, 0.6f, 0.9f, all({ fm(1, 0.3f, 0, 1, 3.5f, 1, 1, false),
            rpt(3, 2, 0.4f, 0, 3, 0.5f), lane(false, 30, 1, 0.4f, 5, 0, 0.8f, 0, 0), amp(0.001f, 1.f, 0, 0.8f), hall(0.3f, 5.f) }))) },
        { "Dark Gong", "Bell", "metal dark moving", W(0, 0.3f, 0.7f, B(BODY_METAL, 0.8f, 5.f, 0.3f, 0.3f, all({ osc(0), { { "lapis_noise", 0.5f } },
            grains(12, 100, 60, 0.6f, 0.5f, 0.8f), amp(0.6f, 2.f, 0.6f, 4.f), hall(0.4f, 8.f) }))) },
        { "Bronze Bowl", "Bell", "metal bright moving", W(1, 0, 0, B(BODY_METAL, 0.35f, 2.5f, 0.6f, 0.6f, all({ fm(7, 0.15f, 0, 1, 4, 1, 1),
            fmlv(1, 0.5f, 0, 0), choir(0.5f, 0.4f, 5.f), amp(0.001f, 2.5f, 0, 1.2f), hall(0.2f) }))) },
        { "Music Box", "Bell", "bell bright", W(1, 0, 0, all({ fm(7, 0.25f, 0, 4, 5, 1, 1), fmlv(1, 0.4f, 0, 0), amp(0.001f, 0.9f, 0, 0.5f),
            { { "tilt_tilt", 0.3f } }, hall(0.3f) })) },
        { "Glass Vibes", "Bell", "metal bright", W(0.5f, 0.5f, 0, all({ osc(3), fm(1, 0.2f, 0, 2.3f, 1, 1, 1, false), edge("l2g", 0.9f, 2), vf(5000, 0.2f),
            amp(0.001f, 0.4f, 0.3f, 0.3f), echo(2, 0.3f, 0.2f), hall(0.15f) })) + rt(90, 1, 8.0f, .3f, .7f) },
        { "Shimmer Bell", "Bell", "metal moving", W(1, 0, 0, all({ fm(8, 0, 0, 1, 2.71f, 5.2f, 8.93f, false), fmlv(1, 0.6f, 0.4f, 0.25f),
            { { "gold_op2_fine", 4 }, { "gold_op3_fine", -6 } }, lfo(2, 0, 0.2f), mod(5, S_LFO2, D("gold_tilt"), 0.2f), amp(1.5f, 4.f, 0.7f, 5.f), hall(0.35f, 8.f) })) + rt(150, 1, 16.0f, .7f, .6f) },
        { "Iron Choir", "Bell", "bell moving", W(0, 0, 1, all({ grains(9, 400, 25, 0.9f, 0.3f, 0.8f), { { "carn_pitch_spread", 12 } },
            amp(1.f, 1.f, 1.f, 3.f), hall(0.5f, 9.f) })) },
        { "Hail Bells", "Bell", "metal rhythmic repeats", W(0, 1, 0, B(BODY_METAL, 0.9f, 0.3f, 0.8f, 1.f, all({ osc(0), { { "lapis_noise", 0.7f } },
            rpt(8, 5, 0.15f, 0, 1, 0.4f), lane(false, 110, 2, 0.8f, 0, 0, 0.6f, 0, 0.8f), amp(0.001f, 0.08f, 0, 0.05f), hall(0.15f) }))) },
        { "Copper Chime", "Bell", "bell", W(1, 0, 0, B(BODY_TUBE, 0.5f, 3.f, 0.6f, 0.5f, all({ fm(3, 0.4f, 0, 1, 2, 3, 1), choir(0.4f, 0.4f, 0.3f),
            amp(0.001f, 4.f, 0, 2.f), hall(0.3f, 6.f) }))) + rt(110, 1, 6.0f, .4f, .5f) },

        // ---------------- Gold (FM)
        { "Solar Wind", "Atmosphere", "fm bright moving", W(1, 0, 0, all({ fm(7, 0.35f, 0, 1, 1, 14, 1), fmlv(1, 0.8f, 0.15f, 0), env2(0.001f, 0.4f, 0),
            mod(5, S_ENV2, D("gold_index"), 0.3f), lfo(1, 0, 5.f, 0, true), mod(6, S_LFO1, PAN, 0.8f), { { "mm1_amt", 0 } }, amp(0.001f, 1.2f, 0, 0.5f), hall(0.15f) })) + rt(30, 1, 40.0f, 1.0f, .8f) },
        { "Sieve Organ", "Keys", "fm moving", W(1, 0, 0, all({ fm(8, 0, 0.35f, 1, 2, 3, 4), fmlv(0.9f, 0.5f, 0.35f, 0.25f), choir(0.5f, 0.3f, 6.f),
            amp(0.005f, 0.1f, 1.f, 0.08f), hall(0.15f) , { { "ca_sieve", 1.0f }, { "ca_sieve_unit", 0 }, { "ca_sieve_res", 0.4f }, { "ca_sieve_glide", 0.05f }, { "ca_sieve_root", 1 }, { "ca1_rule", 150 }, { "ca1_clock", 1 }, { "ca1_seed", 0 } } })) },
        { "Gold Throat", "Lead", "fm dark moving", W(1, 0, 0, all({ mono(), fm(1, 0.5f, 0.6f, 1, 1, 2, 1), lfo(2, 1, 4.f), mod(5, S_LFO2, D("gold_index"), 0.3f),
            vf(2000, 0.3f), amp(0.01f, 0.3f, 1.f, 0.2f), hall(0.1f) })) },
        { "Chant Pad", "Pad", "fm moving", W(1, 0, 0, all({ fm(5, 0.3f, 0, 1, 2.001f, 3, 1, false), lfo(1, 0, 0.1f), mod(5, S_LFO1, D("gold_index"), 0.2f),
            { { "mm1_amt", 0 } }, choir(0.5f, 0.5f, 0.3f), amp(1.2f, 1.f, 1.f, 2.5f), hall(0.4f, 6.f) })) + rt(106, 1, 32.0f, .8f, .6f) },
        { "Crown EP", "Keys", "fm bright", W(0.6f, 0.4f, 0, all({ osc(2), fm(2, 0.3f, 0.2f, 1, 1, 1, 1), env2(0.15f, 0.5f, 0.4f), mod(5, S_ENV2, D("gold_index"), 0.4f),
            vf(1500, 0.2f), fenv(1500, 0.4f, 0.15f, 0.5f, 0.4f), vib(6, 5.f, 0.004f, 0.6f), amp(0.001f, 1.2f, 0.3f, 0.8f), { { "vf_cutoff", 4000 } }, hall(0.25f) })) + rt(90, 1, 48.0f, .8f, .4f) },
        { "Foil Pluck", "Pluck", "fm bright", W(1, 0, 0, all({ fm(1, 0.5f, 0, 2, 3, 1, 1), env2(0.001f, 0.3f, 0), mod(5, S_ENV2, D("gold_index"), 0.3f),
            amp(0.001f, 0.8f, 0, 0.6f), echo(3, 0.5f, 0.35f), hall(0.2f) })) + rt(57, 0, 2.0f, 0.0f, .5f) },
        { "Spark Loom", "Sequence", "fm rhythmic bright repeats", W(1, 0, 0, all({ fm(1, 0.4f, 0.2f, 1, 2, 3, 1), arp(5, 3, 2, 0.4f), hits(3, 0.3f, 0, 1),
            lane(true, 110, 1, 0.6f, 0, 0.5f, 0.7f, 0.5f, 0.4f), { { "echo_sync", 2 }, { "echo_fb", 0.35f } }, amp(0.002f, 0.25f, 0.2f, 0.15f), hall(0.2f) })) },
        { "Glyph Dance", "Sequence", "fm rhythmic glitch", W(1, 0, 0, all({ fm(1, 0.8f, 0.9f, 1, 2, 3, 1), lfo(3, 4, 1, 7), mod(5, S_LFO3, D("gold_index"), 0.5f),
            mod(6, S_LFO3, D("gold_op2_ratio"), 0.1f), amp(0.001f, 0.15f, 0.4f, 0.1f), hall(0.1f) })) + rt(30, 1, 1.0f, 0.0f, .8f) },
        { "Strata Pad", "Pad", "fm static", W(1, 0, 0, all({ fm(6, 0.15f, 0, 1, 1.003f, 2.97f, 5.01f, false), fmlv(1, 0.6f, 0.4f, 0.3f),
            amp(2.f, 3.f, 0.8f, 4.f), hall(0.3f, 6.f) })) + rt(110, 0, 128.0f, 1.0f, .7f) },
        { "Muted Clav", "Keys", "fm bright", W(1, 0, 0, all({ fm(3, 0.6f, 0.3f, 1, 3, 1, 1), vf(1200, 0.5f), fenv(1200, 0.5f, 0.001f, 0.15f, 0),
            amp(0.001f, 0.6f, 0.3f, 0.1f), hall(0.08f) })) },

        // ---------------- Lapis (subtractive)
        { "Silk Strings", "Pad", "subtractive bright static", W(0, 1, 0, all({ osc(2), { { "lapis_unison", 7 }, { "lapis_detune", 0.3f }, { "lapis_spread", 1.f } },
            vf(6000, 0.1f), choir(0.3f, 0.3f, 0.3f), amp(1.2f, 1.f, 0.9f, 1.5f), hall(0.5f, 6.f, 0.2f) })) + rt(30, 0, 96.0f, 1.0f, .5f) },
        { "Vowel Lead", "Lead", "subtractive moving", W(0, 1, 0, all({ osc(2), mono(0.03f), { { "lapis_flt_type", 1 }, { "lapis_flt_res", 0.85f }, { "lapis_flt_cutoff", 900 } },
            lfo(1, 1, 0.35f), mod(5, S_LFO1, D("lapis_flt_cutoff"), 0.15f), { { "mm1_amt", 0 } }, amp(0.01f, 0.3f, 0.9f, 0.3f), hall(0.15f) })) },
        { "Sky Sieve", "Texture", "subtractive bright", W(0, 1, 0, all({ osc(2), { { "lapis_unison", 3 }, { "lapis_detune", 0.15f } }, vf(300, 0.2f, 2),
            choir(0.6f, 0.5f, 0.4f), amp(0.3f, 0.5f, 0.9f, 0.8f), hall(0.3f) , { { "ca_sieve", 1.0f }, { "ca_sieve_unit", 0 }, { "ca_sieve_res", 0.7f }, { "ca_sieve_glide", 0.02f }, { "ca_sieve_root", 1 }, { "ca1_rule", 90 }, { "ca1_clock", 2 }, { "ca1_seed", 0 } } })) },
        { "Chapel Organ", "Keys", "subtractive static", W(0, 1, 0, all({ osc(3), osc2(3, 1, 7, 0, 0.5f), { { "lapis_sub", 0.7f } }, vf(2200, 0.1f),
            choir(0.5f, 0.4f, 6.f), amp(0.005f, 0.1f, 1.f, 0.1f), hall(0.25f) })) },
        { "Slate Wind", "Atmosphere", "subtractive moving dark", W(0, 1, 0, all({ { { "lapis_osc1_level", 0 }, { "lapis_osc2_level", 0 }, { "lapis_noise", 1.f } },
            vf(1500, 0.6f, 0, 1, false, 0.5f), lfo(2, 5, 0.2f), mod(5, S_LFO2, D("vf_cutoff"), 0.2f), { { "vf_keytrack", 1.f } }, amp(0.8f, 1.f, 1.f, 1.5f), hall(0.3f) })) },
        { "Spark Pluck", "Pluck", "subtractive bright", W(0, 1, 0, all({ osc(2), osc2(2, 1, 7, 0, 0.9f), { { "lapis_sync", 1 } }, mono(0.02f), vf(4000, 0.3f),
            fenv(4000, 0.3f, 0.001f, 0.2f, 0), forge(0.3f, 0, 0.5f, 0.8f), amp(0.001f, 0.5f, 0.3f, 0.2f), echo(2, 0.25f, 0.12f), hall(0.1f) })) },
        { "Glass Keys", "Keys", "subtractive", W(0, 1, 0, all({ osc(4), osc2(4, 0, 0, 8, 0.7f), { { "lapis_osc1_pw", 0.3f } }, vf(900, 0.2f),
            fenv(900, 0.6f, 0.03f, 0.4f, 0.3f), amp(0.03f, 0.5f, 0.7f, 0.3f), hall(0.2f) })) + rt(150, 1, 32.0f, .6f, .6f) },
        { "Soft Keys", "Keys", "subtractive bright", W(0, 1, 0, all({ osc(3), osc2(2, 1, 0, 4, 0.3f), vf(2200, 0.2f), fenv(2200, 0.4f, 0.001f, 0.5f, 0.2f),
            choir(0.5f, 0.4f, 0.5f), amp(0.002f, 1.f, 0.4f, 0.4f), hall(0.3f) })) },
        { "Night Gate", "Sequence", "subtractive dark rhythmic", W(0, 1, 0, all({ osc(2), { { "lapis_sub", 0.5f } }, vf(900, 0.3f), fenv(900, 0.3f, 0.001f, 0.1f, 0),
            lfo(1, 0, 0.07f), mod(5, S_LFO1, D("vf_cutoff"), 0.1f), { { "mm1_amt", 0 } }, amp(0.002f, 0.45f, 0, 0.3f), echo(3, 0.6f, 0.5f, 0.7f), hall(0.3f, 5.f) , { { "ca_gate", 0.6f }, { "ca_gate_unit", 1 }, { "ca_gate_shape", 0.3f }, { "ca_gate_stereo", 1.0f }, { "ca2_rule", 90 }, { "ca2_clock", 2 }, { "ca2_seed", 1 } } })) },
        { "Ion Arp", "Sequence", "subtractive rhythmic bright repeats", W(0, 1, 0, all({ osc(2), { { "lapis_unison", 5 }, { "lapis_detune", 0.25f }, { "lapis_spread", 0.8f } },
            vf(3000, 0.2f), rpt(16, 3, 0, 0, 0, 0.45f), lane(false, 150, 0, 0.5f, 0, 0, 0.3f, 0, 0.4f), amp(0.001f, 0.2f, 0.6f, 0.1f), hall(0.25f) })) },

        // ---------------- Carnelian (granular & organic)
        { "Frozen Grain", "Texture", "granular static", W(0, 0, 1, all({ grains(11, 400, 30, 0.9f, 0.1f, 0.3f), { { "carn_freeze", 1 } }, amp(2.f, 1.f, 1.f, 3.f), hall(0.4f) })) + rt(110, 0, 16.0f, .5f, .8f) },
        { "Reverse River", "Texture", "granular moving", W(0, 0, 1, all({ grains(2, 250, 20, 0.8f, 0.3f, 0.6f), { { "carn_reverse", 1.f } }, lfo(1, 1, 0.12f),
            mod(5, S_LFO1, D("carn_position"), 0.3f), { { "mm1_amt", 0 } }, { { "carn_pitch_spread", 12 } }, amp(0.8f, 1.f, 1.f, 2.f), echo(5, 0.55f, 0.35f, 0.5f), hall(0.35f) })) },
        { "Fire Swarm", "Texture", "granular bright moving", W(0, 0.2f, 0.8f, all({ osc(1, 1), grains(10, 100, 200, 1.f, 1.f, 1.f), { { "carn_pitch_spread", 24 } },
            amp(0.05f, 0.5f, 1.f, 1.5f), echo(4, 0.3f, 0.3f), hall(0.3f) })) + rt(30, 0, 4.0f, .2f, .9f) },
        { "Rust Echo", "Texture", "granular moving", W(0.3f, 0.3f, 0.4f, all({ osc(2), { { "carn_source", 2 }, { "carn_size", 120 }, { "carn_density", 40 }, { "carn_spray", 0.5f },
            { "carn_reverse", 0.4f } }, edge("l2c", 0.5f, 0), echo(5, 0.4f, 0.3f), amp(0.02f, 0.5f, 0.9f, 1.f), hall(0.2f) })) },
        { "Seed Rattle", "Sequence", "grainy rhythmic repeats", W(0, 0, 1, all({ grains(8, 40, 320, 0.9f, 1.f, 1.f), { { "carn_keytrack", 0.3f } }, rpt(12, 4, 0.08f, 0, 3, 1.f),
            lane(false, 30, 1, 0.3f, 0, 0, 0.8f, 0, 0), echo(2, 0.35f, 0.4f), amp(0.005f, 0.3f, 1.f, 0.5f), hall(0.2f) })) },
        { "Moss Engine", "Sequence", "organic rhythmic moving", W(0, 0.2f, 0.8f, all({ grains(4, 90, 60, 0.6f, 0.2f, 0.4f), { { "ca1_clock", 2 }, { "ca1_rule", 54 } },
            mod(5, S_CA1_DENSITY, D("carn_density"), 0.4f), mod(6, S_CA1_BITS, D("carn_position"), 0.4f), amp(0.02f, 0.5f, 1.f, 0.6f), hall(0.2f) })) },
        { "Root Choir", "Pad", "granular", W(0, 0.4f, 0.6f, all({ osc(2), grains(5, 180, 60, 0.8f, 0.2f, 0.5f), { { "carn_pitch_spread", 7 } },
            choir(0.4f, 0.4f, 0.3f), amp(0.6f, 1.f, 1.f, 2.f), hall(0.3f) })) },
        { "Pollen Swarm", "Texture", "granular bright", W(0, 0, 1, all({ grains(9, 8, 200, 0.2f, 1.f, 1.f), { { "carn_pitch_spread", 12 } },
            amp(0.3f, 1.f, 1.f, 2.f), hall(0.3f) })) },
        { "Bark Breath", "Atmosphere", "granular dark moving", W(0, 0, 1, all({ grains(6, 200, 30, 0.8f, 0.3f, 0.5f), vf(1500, 0.2f), lfo(1, 0, 0.2f),
            mod(5, S_LFO1, D("carn_position"), 0.3f), { { "mm1_amt", 0 } }, amp(0.5f, 1.f, 1.f, 1.5f), hall(0.25f) })) },
        { "Grain Clock", "Sequence", "granular rhythmic moving", W(0, 0, 1, all({ grains(7, 80, 60, 0.6f, 0.1f, 0.2f), { { "ca1_clock", 1 }, { "ca1_rule", 90 } },
            mod(5, S_CA1_BITS, D("carn_pitch"), 0.25f), curve(5, 3), amp(0.01f, 0.5f, 1.f, 0.5f), echo(2, 0.3f, 0.2f), hall(0.2f) })) },

        // ---------------- Bloom (pad & slow motion)
        { "Wool Pad", "Pad", "pad warm moving", W(0, 1, 0, all({ osc(4), osc2(4, -1, 0, 6, 0.5f), { { "lapis_spread", 1.f } }, vf(700, 0.1f, 0, 0),
            lfo(2, 0, 0.18f), mod(5, S_LFO2, D("lapis_osc1_pw"), 0.35f), choir(0.6f, 0.8f, 0.2f), amp(0.9f, 0.3f, 1.f, 2.f), hall(0.45f) })) },
        { "Haze Pad", "Pad", "pad bright moving", W(0, 1, 0, all({ osc(2), { { "lapis_noise", 0.4f }, { "lapis_noise_color", 0.6f } }, vf(3000, 0.2f),
            { { "tilt_lowcut", 300 } }, lfo(1, 1, 0.09f), mod(5, S_LFO1, D("vf_cutoff"), 0.15f), { { "mm1_amt", 0 } }, amp(1.5f, 1.f, 1.f, 2.5f), hall(0.4f, 6.f) })) + rt(90, 1, 64.0f, 1.0f, .7f) },
        { "Abyss Pad", "Pad", "pad dark static", W(0, 1, 0, all({ osc(0, -2), osc2(1, -1, 0, 3, 0.5f), vf(300, 0.1f), amp(4.f, 1.f, 1.f, 6.f), hall(0.3f, 8.f) })) },
        { "Rose Pad", "Pad", "pad bright", W(0, 1, 0, all({ osc(1, 1), osc2(1, 0, 7, 4, 0.5f), vf(6000, 0.1f), amp(1.f, 1.f, 1.f, 3.f), hall(0.55f, 12.f, 0.7f) })) + rt(54, 1, 80.0f, 1.0f, .6f) },
        { "Glacier Pad", "Pad", "pad moving", W(0, 0.3f, 0.7f, all({ osc(1), grains(10, 300, 120, 1.f, 0.3f, 0.8f), vf(2400, 0.1f), choir(0.45f, 0.7f, 0.12f, 1.f), lfo(1, 0, 0.2f, 0),
            { { "lfo1_phase", 0.25f } }, mod(5, S_LFO1, D("carn_position"), 0.3f), { { "mm1_amt", 0 } }, amp(2.5f, 1.f, 1.f, 4.f), hall(0.45f, 10.f) })) },
        { "Warm Choir", "Pad", "pad warm", W(0, 0.4f, 0.6f, all({ osc(2), grains(3, 200, 50, 0.9f, 0.2f, 0.5f), choir(0.6f, 0.5f, 0.25f),
            lfo(1, 0, 0.07f), mod(5, S_LFO1, D("carn_position"), 0.15f), { { "mm1_amt", 0 } }, amp(1.5f, 1.f, 1.f, 3.f), hall(0.45f) })) },
        { "Tremor Pad", "Pad", "pad bright moving", W(1, 0, 0, all({ fm(1, 0, 0, 1, 3.5f, 1, 1, false), env2(3.f, 2.f, 0.6f, 3.f), mod(5, S_ENV2, D("gold_index"), 0.5f),
            lfo(2, 0, 0.25f, 0, true), mod(6, S_LFO2, PAN, 0.6f), { { "mm1_amt", 0 } }, amp(1.f, 1.f, 1.f, 3.f), hall(0.4f, 6.f),
            { { "ca_gate", 0.55f }, { "ca_gate_unit", 0 }, { "ca_gate_shape", 0.6f }, { "ca_gate_stereo", 0.7f }, { "ca1_rule", 90 }, { "ca1_clock", 1 }, { "ca1_seed", 0 } } })) },
        { "Current Pad", "Pad", "pad dark moving", W(0, 1, 0, all({ osc(2), osc2(2, 0, 3, 0, 0.6f), vf(700, 0.25f), lfo(2, 0, 0.05f), mod(5, S_LFO2, D("vf_cutoff"), 0.25f),
            echo(5, 0.6f, 0.35f, 0.6f), amp(1.5f, 1.f, 1.f, 4.f), hall(0.5f, 15.f) })) },
        { "Tide Pad", "Pad", "pad bright rhythmic", W(0, 1, 0, all({ osc(2), { { "lapis_unison", 5 }, { "lapis_detune", 0.2f } }, vf(2500, 0.15f), lfo(1, 2, 1, 5),
            mod(5, S_LFO1, D("vf_cutoff"), -0.3f), { { "mm1_amt", 0 } }, amp(0.3f, 1.f, 1.f, 1.5f), hall(0.3f) })) },
        { "Sieve Pad", "Pad", "pad moving", W(0.2f, 0.4f, 0.4f, all({ osc(2), grains(13, 200, 40, 0.8f, 0.2f, 0.5f), { { "ca1_clock", 4 }, { "ca1_rate", 0.5f },
            { "ca1_rule", 110 }, { "ca2_clock", 4 }, { "ca2_rate", 0.3f }, { "ca2_rule", 30 } }, mod(5, S_CA1_DENSITY, D("vf_cutoff"), 0.3f),
            mod(6, S_CA1_BITS, D("carn_position"), 0.3f), mod(7, S_CA2_BITS, PAN, 0.5f), vf(1500, 0.15f), amp(1.5f, 1.f, 1.f, 3.f), hall(0.4f) , { { "ca_sieve", 1.f }, { "ca_sieve_unit", 1 }, { "ca_sieve_res", 0.9f }, { "ca_sieve_glide", 0.06f }, { "ca_sieve_root", 0 }, { "ca2_rule", 110 }, { "ca2_clock", 4 }, { "ca2_seed", 1 }, { "ca2_rate", 3.f } } })) },

        // ---------------- Ether (ethereal)
        { "Aurora Air", "Atmosphere", "ethereal bright static", W(0, 1, 0, all({ osc(1, 1), osc2(0, 2, 0, 3, 0.3f), vf(8000, 0.1f), { { "tilt_lowcut", 400 } },
            amp(2.f, 1.f, 1.f, 4.f), hall(0.6f, 14.f, 0.8f) })) },
        { "Whisper Halo", "Atmosphere", "ethereal moving", W(0, 0.6f, 0.4f, all({ { { "lapis_osc1_level", 0 }, { "lapis_osc2_level", 0 }, { "lapis_noise", 1.f }, { "lapis_noise_color", 0.5f } },
            grains(6, 150, 60, 0.9f, 0.3f, 0.5f), vf(3500, 0.35f), lfo(1, 0, 0.3f), mod(5, S_LFO1, D("vf_cutoff"), 0.1f),
            { { "mm1_amt", 0 } }, amp(0.6f, 1.f, 1.f, 2.f), hall(0.45f, 8.f) })) },
        { "Far Beacon", "Atmosphere", "ethereal bright", W(1, 0, 0, all({ fm(1, 0.1f, 0, 1, 2, 1, 1), amp(0.001f, 1.5f, 0, 1.f), echo(5, 0.4f, 0.3f), hall(0.6f, 10.f, 0.2f, 0.2f) })) },
        { "Dream Tide", "Atmosphere", "ethereal moving", W(0, 0.5f, 0.5f, all({ osc(2), osc2(2, 0, 0, 12, 0.7f), grains(3, 160, 70, 0.9f, 0.1f, 0.3f), vib(5, 4.5f, 0.005f, 1.f),
            choir(0.6f, 0.6f, 0.3f), amp(0.25f, 1.f, 0.9f, 1.5f), hall(0.45f, 6.f, 0.3f) })) },
        { "Rising Air", "Atmosphere", "ethereal moving", W(0, 0.35f, 0.65f, all({ osc(1), grains(10, 250, 40, 0.9f, 0.2f, 0.6f), { { "carn_reverse", 0.6f } },
            env2(3.f, 1.f, 1.f, 1.f), mod(5, S_ENV2, PITCH, 0.25f), mod(6, S_ENV2, D("vf_cutoff"), 0.3f), vf(800, 0.2f), amp(0.5f, 1.f, 1.f, 2.f), hall(0.5f, 8.f, 0.4f) })) + rt(110, 1, 60.0f, 1.0f, .7f) },
        { "Veil Wind", "Atmosphere", "ethereal moving", W(0, 1, 0, all({ { { "lapis_osc1_level", 0 }, { "lapis_osc2_level", 0 }, { "lapis_noise", 1.f }, { "lapis_noise_color", 0.15f } },
            vf(2500, 0.7f), { { "vf_keytrack", 0.5f } }, lfo(1, 5, 0.35f), mod(5, S_LFO1, D("vf_cutoff"), 0.25f), lfo(2, 5, 0.2f), mod(6, S_LFO2, PAN, 0.7f),
            { { "mm1_amt", 0 } }, amp(0.3f, 1.f, 1.f, 2.5f), hall(0.45f, 8.f) })) + rt(22, 1, 12.0f, .6f, .6f) },
        { "Cloud Harp", "Pluck", "ethereal bright pluck repeats", W(1, 0, 0, B(BODY_STRING, 0.4f, 3.f, 0.8f, 0.6f, all({ fm(1, 0.15f, 0, 1, 2, 1, 1),
            rpt(3, 1, 0.45f, 12, 0, 0.8f), lane(false, 90, 0, 0, 0, 0, 0.7f, 0, 0), amp(0.001f, 1.5f, 0, 1.f), hall(0.5f, 8.f, 0.3f) }))) },
        { "Nebula Sieve", "Atmosphere", "ethereal dark static", W(0, 1, 0, all({ osc(0, -1), { { "lapis_noise", 0.2f }, { "lapis_noise_color", 0.2f } }, vf(600, 0.2f),
            { { "tilt_lowcut", 60 } }, amp(3.f, 1.f, 1.f, 6.f), hall(0.6f, 20.f, 0.2f, 0.1f) , { { "ca_sieve_oct", -1 }, { "ca_sieve", 1.0f }, { "ca_sieve_unit", 0 }, { "ca_sieve_res", 0.9f }, { "ca_sieve_glide", 0.8f }, { "ca_sieve_root", 1 }, { "ca1_rule", 30 }, { "ca1_clock", 4 }, { "ca1_seed", 1 }, { "ca1_rate", 0.3f } } })) },
        { "Dew Glass", "Atmosphere", "ethereal bright", W(0, 0.3f, 0.7f, all({ osc(0, 2), grains(10, 80, 150, 0.8f, 1.f, 1.f), { { "carn_pitch_spread", 24 }, { "carn_pitch", 12 } },
            amp(0.1f, 1.f, 1.f, 2.f), echo(3, 0.4f, 0.2f), hall(0.5f, 8.f, 0.4f) })) + rt(150, 1, 24.0f, .8f, .6f) },
        { "Angel Static", "Sequence", "ethereal glitch repeats", W(0, 0.4f, 0.6f, all({ osc(2), grains(3, 100, 80, 0.8f, 0.1f, 0.3f), forge(0.3f, 0.4f, 0.4f, 0.8f),
            rpt(6, 4, 0.2f, 0, 3, 0.3f), lane(false, 30, 1, 0.4f, 12, 0, 0.9f, 0, 0), amp(0.01f, 0.3f, 0.8f, 0.4f), hall(0.45f, 6.f, 0.3f) })) },

        // ---------------- Relic (lo-fi)
        { "Tape Keys", "Keys", "lo-fi warm moving", W(0, 1, 0, all({ osc(1), osc2(2, 0, 0, 0, 0.3f), lfo(2, 5, 0.5f), mod(5, S_LFO2, PITCH, 0.004f), vf(1800, 0.1f),
            { { "tilt_tilt", -0.3f }, { "tilt_highcut", 7000 } }, amp(0.005f, 1.f, 0.5f, 0.4f), hall(0.2f) })) },
        { "Rust Radio", "Texture", "lo-fi bright", W(0, 1, 0, all({ osc(2), { { "lapis_noise", 0.25f }, { "lapis_noise_color", 0.2f } }, vf(1200, 0.6f, 1),
            forge(0.5f, 0, 0.8f), amp(0.01f, 0.3f, 0.9f, 0.2f), hall(0.1f) })) + rt(45, 0, 8.0f, .3f, .6f) },
        { "Cartridge Loop", "Sequence", "lo-fi bright rhythmic", W(0, 1, 0, all({ osc(4), { { "lapis_osc1_pw", 0.25f }, { "drift", 0 } }, arp(0, 5, 2, 0.9f), vf(20000, 0),
            { { "tilt_tilt", 0.2f } }, amp(0.001f, 0.1f, 0.8f, 0.05f), dry() })) },
        { "Dusty Organ", "Keys", "lo-fi static", W(0, 1, 0, all({ osc(3), osc2(3, 1, 0, 3, 0.4f), { { "lapis_noise", 0.08f }, { "drift", 0.5f } }, vf(2500, 0.1f),
            { { "tilt_highcut", 5000 } }, choir(0.3f, 0.2f, 4.f), amp(0.02f, 0.2f, 1.f, 0.3f), hall(0.35f, 5.f) })) + rt(54, 0, 8.0f, 0.0f, .6f) },
        { "Sunken Nave", "Atmosphere", "lo-fi dark moving", W(0, 1, 0, all({ osc(2), { { "lapis_unison", 3 } }, vf(350, 0.3f), lfo(1, 0, 0.3f), mod(5, S_LFO1, D("vf_cutoff"), 0.06f),
            { { "mm1_amt", 0 } }, amp(0.4f, 1.f, 1.f, 2.f), hall(0.6f, 8.f) })) },
        { "Attic Piano", "Keys", "lo-fi moving", W(0, 0.3f, 0.7f, all({ osc(2), grains(4, 160, 50, 0.9f, 0.2f, 0.4f), lfo(2, 5, 0.6f), mod(5, S_LFO2, PITCH, 0.005f),
            { { "tilt_highcut", 6000 }, { "tilt_lowcut", 150 } }, amp(0.4f, 1.f, 1.f, 1.5f), hall(0.3f) })) },
        { "Broken Lullaby", "Bell", "lo-fi bright", W(1, 0, 0, all({ fm(7, 0.25f, 0, 4, 5, 1, 1), fmlv(1, 0.4f, 0, 0), mod(5, S_NOTE_RANDOM, PITCH, 0.012f), { { "drift", 1.f } },
            { { "tilt_tilt", -0.4f }, { "tilt_highcut", 6000 } }, amp(0.001f, 0.8f, 0, 0.5f), hall(0.25f) })) + rt(73, 0, 6.0f, .2f, .5f) },
        { "Ash Noise", "Texture", "lo-fi dark", W(0, 1, 0, all({ osc(2), osc2(2, -1, 0, 10, 0.6f), mono(0.1f), vf(500, 0.3f), forge(0.6f, 0.6f, 0.6f, 0.2f),
            { { "tilt_highcut", 4000 } }, amp(0.005f, 2.f, 0.2f, 0.8f), hall(0.3f) , { { "seal_ceiling", -7.0f } }})) },
        { "Faded Tape", "Pad", "lo-fi warm moving", W(1, 0, 0, all({ fm(7, 0.3f, 0, 1, 1, 14, 1), fmlv(1, 0.7f, 0.1f, 0), lfo(1, 0, 4.f, 0, true),
            mod(5, S_LFO1, PAN, 0.5f), { { "mm1_amt", 0 }, { "tilt_lowcut", 200 }, { "tilt_highcut", 5000 } }, amp(0.002f, 1.5f, 0.3f, 0.4f), hall(0.15f) })) },
        { "Bent Gate", "Sequence", "lo-fi rhythmic glitch", W(0, 1, 0, all({ osc(3), lfo(3, 4, 1, 7), mod(5, S_LFO3, PITCH, 0.1f), curve(5, 3), forge(0.6f, 0.7f, 0.9f),
            amp(0.001f, 0.15f, 0.6f, 0.05f), hall(0.1f) , { { "seal_ceiling", -4.0f } }, { { "ca_gate", 0.8f }, { "ca_gate_unit", 1 }, { "ca_gate_shape", 0.0f }, { "ca_gate_stereo", 0.0f }, { "ca2_rule", 30 }, { "ca2_clock", 3 }, { "ca2_seed", 0 } } })) },

        // ---------------- Pulse (rhythm & pattern)
        { "Split Arp", "Sequence", "rhythmic bright", W(1, 0, 0, all({ fm(1, 0.35f, 0, 1, 2, 1, 1), env2(0.001f, 0.1f, 0), mod(5, S_ENV2, D("gold_index"), 0.4f),
            arp(0, 3, 3, 0.35f), { { "arp_swing", 0.15f } }, lane(true, 30, 1, 0.6f, 0, 0.4f, 0.4f, 0, 0.5f), amp(0.001f, 0.2f, 0, 0.1f), echo(3, 0.3f, 0.2f), hall(0.2f) })) },
        { "Cipher Arp", "Sequence", "rhythmic dark repeats", W(0, 1, 0, all({ osc(0), { { "lapis_noise", 0.7f }, { "lapis_noise_color", 0.3f }, { "lapis_osc1_level", 1.f } },
            vf(300, 0.5f), rpt(16, 3, 0.15f, 0, 1, 0.75f), lane(false, 90, 1, 0.8f, 0, 0.5f, 0.6f, 0.4f, 0.5f), amp(0.002f, 0.3f, 1.f, 0.2f), hall(0.2f) })) },
        { "Clockwork Arp", "Sequence", "rhythmic bright", W(1, 0, 0, B(BODY_GLASS, 0.4f, 0.8f, 0.7f, 0.6f, all({ fm(2, 0.3f, 0, 1, 3, 2, 1), arp(0, 4, 2, 0.5f),
            hits(3, 0.4f, 0, 1), lane(true, 150, 0, 0.5f, 0, 0.3f, 0.5f, 0, 0.3f), amp(0.001f, 0.2f, 0, 0.1f), hall(0.15f) }))) + rt(184, 0, 4.0f, 0.0f, .6f) },
        { "Stone Dice", "Sequence", "rhythmic woody", W(0, 1, 0, B(BODY_WOOD, 0.8f, 0.4f, 0.5f, 0.9f, all({ osc(0), arp(4, 3, 2, 0.4f), hits(2, 0.3f, 0, 3),
            amp(0.001f, 0.3f, 0, 0.1f), hall(0.12f) }))) },
        { "Engine Pulse", "Sequence", "rhythmic dark repeats", W(0, 1, 0, all({ osc(2, -1), mono(), vf(500, 0.5f), fenv(500, 0.4f, 0.001f, 0.1f, 0), rpt(16, 3, 0, 0, 0, 0.3f),
            lane(false, 184, 3, 0.7f, 0, 0, 0, 0, 0.5f), amp(0.001f, 0.2f, 0.6f, 0.05f), hall(0.05f) })) },
        { "Swing Arp", "Sequence", "rhythmic warm", W(0, 1, 0, all({ osc(2), osc2(2, 0, 10, 0, 0.6f), vf(1200, 0.3f), fenv(1200, 0.4f, 0.001f, 0.15f, 0),
            arp(3, 1, 1, 0.3f), { { "arp_swing", 0.6f } }, lane(true, 18, 2, 0.4f, 0, 0, 0.5f, 1.f, 0), { { "echo_sync", 3 }, { "echo_fb", 0.55f } },
            amp(0.001f, 0.3f, 0, 0.2f), hall(0.25f) })) },
        { "Cellular Choir", "Sequence", "rhythmic moving", W(0, 0.5f, 0.5f, all({ osc(2), grains(3, 120, 80, 0.8f, 0.1f, 0.2f), arp(5, 3, 2, 0.6f),
            lane(true, 150, 2, 0.5f, 0, 0.5f, 0.6f, 0, 0.4f), mod(5, S_KEY, D("carn_position"), 0.5f), amp(0.005f, 0.3f, 0.6f, 0.2f), hall(0.3f) })) + rt(110, 1, 8.0f, .3f, .7f) },
        { "Gate Bloom", "Sequence", "rhythmic moving", W(0, 0.4f, 0.6f, all({ osc(2), osc2(2, 0, 0, 10, 0.6f), grains(3, 140, 80, 0.9f, 0.1f, 0.3f), vf(2200, 0.1f),
            amp(0.3f, 0.2f, 1.f, 1.5f), hall(0.4f, 5.f) , { { "ca_gate", 1.0f }, { "ca_gate_unit", 1 }, { "ca_gate_shape", 0.15f }, { "ca_gate_stereo", 0.8f }, { "ca2_rule", 30 }, { "ca2_clock", 2 }, { "ca2_seed", 1 } } })) },
        { "Pixel Rain", "Sequence", "rhythmic bright glitch repeats", W(0, 1, 0, all({ osc(0, 1), osc2(1, 1, 0, 0, 0.6f), rpt(8, 5, 0.1f, 0, 1, 0.5f), lane(false, 30, 2, 0.5f, 12, 0, 1.f, 0.5f, 0),
            { { "echo_sync", 4 }, { "echo_fb", 0.3f } }, amp(0.001f, 0.2f, 0, 0.05f), hall(0.15f) })) },
        { "Tide Engine", "Sequence", "rhythmic dark", W(0, 1, 0, all({ osc(0, -1), osc2(1, 0, 0, 5, 0.6f), vf(900, 0.3f), arp(1, 2, 3, 0.9f),
            lane(true, 105, 2, 0.3f, 0, 0.3f, 0.9f, 0, -0.6f), amp(0.02f, 0.4f, 0.7f, 0.3f), echo(3, 0.6f, 0.3f, 0.7f), hall(0.3f, 6.f) })) },
    };
    return list;
}
