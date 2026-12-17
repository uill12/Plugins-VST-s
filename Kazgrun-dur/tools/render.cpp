// Offline renderer: plays demo patches through the engine and writes WAV files,
// then reports peak level, NaN checks and CPU cost.
#include "../engine/Engine.h"
#include <cstdio>
#include <chrono>
#include <string>
#include <vector>
#include <cmath>

using namespace kz;

static void writeWav(const std::string& path, const std::vector<float>& L, const std::vector<float>& R, int sr) {
    FILE* f = std::fopen(path.c_str(), "wb"); if (!f) return;
    const uint32_t n = (uint32_t)L.size(), dataBytes = n * 4;
    auto u32 = [&](uint32_t v) { std::fwrite(&v, 4, 1, f); };
    auto u16 = [&](uint16_t v) { std::fwrite(&v, 2, 1, f); };
    std::fwrite("RIFF", 1, 4, f); u32(36 + dataBytes); std::fwrite("WAVEfmt ", 1, 8, f);
    u32(16); u16(1); u16(2); u32((uint32_t)sr); u32((uint32_t)sr * 4); u16(4); u16(16);
    std::fwrite("data", 1, 4, f); u32(dataBytes);
    for (uint32_t i = 0; i < n; ++i) {
        int16_t a = (int16_t)std::lrint(std::fmax(-1.f, std::fmin(1.f, L[i])) * 32767.f);
        int16_t b = (int16_t)std::lrint(std::fmax(-1.f, std::fmin(1.f, R[i])) * 32767.f);
        std::fwrite(&a, 2, 1, f); std::fwrite(&b, 2, 1, f);
    }
    std::fclose(f);
}

struct Ev { double t; int note; float vel; bool on; };

static void render(const char* name, Engine& e, const std::vector<Ev>& evs, double seconds, int sr, const std::string& outDir) {
    const int block = 256; const int total = (int)(seconds * sr);
    std::vector<float> L(total), R(total);
    size_t ei = 0; double ppq = 0;
    auto t0 = std::chrono::steady_clock::now();
    for (int pos = 0; pos < total; pos += block) {
        const int n = std::min(block, total - pos);
        e.setTransport(120.0, ppq, true);
        int done = 0;
        while (done < n) {
            // split the block at the next event
            int next = n;
            if (ei < evs.size()) { int at = (int)(evs[ei].t * sr) - pos; if (at < next) next = std::max(at, done); }
            if (next > done) { e.process(L.data() + pos + done, R.data() + pos + done, next - done); done = next; }
            while (ei < evs.size() && (int)(evs[ei].t * sr) - pos <= done) {
                if (evs[ei].on) e.noteOn(evs[ei].note, evs[ei].vel); else e.noteOff(evs[ei].note);
                ++ei;
            }
            if (next == n) break;
        }
        ppq += (double)n / sr * 2.0;
    }
    auto t1 = std::chrono::steady_clock::now();
    const double cpu = std::chrono::duration<double>(t1 - t0).count() / seconds * 100.0;
    float peak = 0; bool bad = false; double rms = 0;
    for (int i = 0; i < total; ++i) {
        if (!std::isfinite(L[i]) || !std::isfinite(R[i])) bad = true;
        peak = std::fmax(peak, std::fmax(std::fabs(L[i]), std::fabs(R[i])));
        rms += L[i] * L[i];
    }
    rms = std::sqrt(rms / total);
    std::printf("%-22s peak %.3f  rms %.3f  nan %s  cpu %.1f%% of one core\n", name, peak, rms, bad ? "YES" : "no", cpu);
    writeWav(outDir + "/" + name + ".wav", L, R, sr);
}

static std::vector<Ev> chord(std::initializer_list<int> notes, double on, double off, float vel = 0.8f) {
    std::vector<Ev> v; for (int n : notes) v.push_back({on, n, vel, true});
    for (int n : notes) v.push_back({off, n, 0, false}); return v;
}
static void add(std::vector<Ev>& a, const std::vector<Ev>& b) { a.insert(a.end(), b.begin(), b.end()); std::stable_sort(a.begin(), a.end(), [](const Ev& x, const Ev& y) { return x.t < y.t; }); }

int main(int argc, char** argv) {
    const std::string out = argc > 1 ? argv[1] : ".";
    const int sr = 48000;
    auto fresh = [&] { Engine* e = new Engine(); e->prepare(sr, 512); return e; };

    { // 1: init patch, a chord progression
        Engine* e = fresh();
        std::vector<Ev> ev; add(ev, chord({48, 55, 60, 64}, 0.0, 2.0)); add(ev, chord({45, 52, 57, 60}, 2.2, 4.2));
        render("01_init", *e, ev, 6.0, sr, out); delete e;
    }
    { // 2: fused triangle: Gold feeds Lapis filter, Lapis is captured by Carnelian, grains drive Gold index
        Engine* e = fresh();
        e->setParam(P_EDGE_G2L_AMT, 0.5f); e->setParam(P_EDGE_G2L_MODE, 0);
        e->setParam(P_EDGE_L2C_AMT, 0.8f); e->setParam(P_EDGE_L2C_MODE, 0);
        e->setParam(P_EDGE_C2G_AMT, 0.4f); e->setParam(P_EDGE_C2G_MODE, 1);
        e->setParam(P_CARN_SOURCE, 2); e->setParam(P_CARN_SIZE, 120); e->setParam(P_CARN_DENSITY, 40);
        e->setParam(P_CARN_PITCH_SPREAD, 0.1f); e->setParam(P_CARN_SPRAY, 0.4f);
        e->setParam(P_LAPIS_FLT_CUTOFF, 1800); e->setParam(P_LAPIS_FLT_RES, 0.5f); e->setParam(P_LAPIS_UNISON, 3);
        e->setParam(P_ENV_AMP_A, 0.4f); e->setParam(P_ENV_AMP_R, 2.f); e->setParam(P_HALL_MIX, 0.35f);
        std::vector<Ev> ev; add(ev, chord({41, 48, 56, 63}, 0.0, 4.0));
        render("02_fused_triangle", *e, ev, 7.0, sr, out); delete e;
    }
    { // 3: Wolfram arp: Rule mode, Wolfram-gated repeats, echo
        Engine* e = fresh();
        e->setParam(P_ARP_ON, 1); e->setParam(P_ARP_MODE, 5); e->setParam(P_ARP_OCTAVES, 2); e->setParam(P_ARP_RATE, 3);
        e->setParam(P_ARP_RATCHET, 3); e->setParam(P_ARP_RATCHET_SRC, 1); e->setParam(P_ARP_RATCHET_PITCH, 12);
        e->setParam(P_CA1_CLOCK, 6); e->setParam(P_CA1_SEED, 0);
        e->setParam(P_MIX_X, 0.5f); e->setParam(P_MIX_Y, 0.8f);
        e->setParam(P_GOLD_ALGO, 4); e->setParam(P_GOLD_INDEX, 0.5f); e->setParam(P_GOLD_TILT, 0.8f);
        e->setParam(P_ENV_AMP_D, 0.25f); e->setParam(P_ENV_AMP_S, 0.2f); e->setParam(P_ENV_AMP_R, 0.2f);
        e->setParam(P_ECHO_ON, 1); e->setParam(P_ECHO_MIX, 0.3f);
        e->slots[4] = {S_CA1_DENSITY, P_VF_CUTOFF, S_NONE, CURVE_LINEAR}; e->setParam(P_MM5_AMT, -0.5f);
        std::vector<Ev> ev; add(ev, chord({50, 53, 57, 60}, 0.0, 6.0));
        render("03_wolfram_arp", *e, ev, 7.5, sr, out); delete e;
    }
    { // 4: granular pad from built-in tables with shimmer hall and LFO on position
        Engine* e = fresh();
        e->setParam(P_MIX_X, 0.9f); e->setParam(P_MIX_Y, 0.1f);
        e->setParam(P_CARN_TABLE, 3); e->setParam(P_CARN_SIZE, 200); e->setParam(P_CARN_DENSITY, 25);
        e->setParam(P_CARN_SPRAY, 0.3f); e->setParam(P_CARN_REVERSE, 0.3f); e->setParam(P_CARN_SCATTER, 0.9f);
        e->setParam(P_EDGE_G2C_AMT, 0.3f); e->setParam(P_EDGE_G2C_MODE, 2);
        e->setParam(P_ENV_AMP_A, 1.0f); e->setParam(P_ENV_AMP_R, 3.f);
        e->setParam(P_HALL_MIX, 0.5f); e->setParam(P_HALL_SHIMMER, 0.4f); e->setParam(P_HALL_DECAY, 8.f);
        e->setParam(P_LFO1_RATE, 0.2f); e->slots[5] = {S_LFO1, P_CARN_POSITION, S_NONE, CURVE_LINEAR}; e->setParam(P_MM6_AMT, 0.3f);
        std::vector<Ev> ev; add(ev, chord({45, 52, 59, 64}, 0.0, 5.0, 0.7f));
        render("04_grain_shimmer_pad", *e, ev, 9.0, sr, out); delete e;
    }
    { // 5: stress test, 16 voices, all edges on, unison 7, all effects
        Engine* e = fresh();
        for (int k = 0; k < 6; ++k) { e->setParam(P_EDGE_G2L_AMT + k, 0.6f); e->setParam(P_EDGE_G2L_MODE + k, k % 3); }
        e->setParam(P_HEART, 1.f); e->setParam(P_LAPIS_UNISON, 7); e->setParam(P_CARN_DENSITY, 200); e->setParam(P_CARN_SIZE, 150);
        e->setParam(P_CARN_SOURCE, 2);
        e->setParam(P_FORGE_ON, 1); e->setParam(P_CHOIR_ON, 1); e->setParam(P_ECHO_ON, 1); e->setParam(P_HALL_SHIMMER, 0.5f);
        e->setParam(P_GOLD_FEEDBACK, 1.f); e->setParam(P_LAPIS_FLT_RES, 1.f); e->setParam(P_VF_RES, 1.f); e->setParam(P_VF_LADDER, 1);
        e->setParam(P_BODY_TYPE, 5); e->setParam(P_BODY_MIX, 1.f); e->setParam(P_BODY_DECAY, 10.f); e->setParam(P_BODY_TONE, 1.f); e->setParam(P_BODY_PICK, 1.f);
        std::vector<Ev> ev; add(ev, chord({36, 40, 43, 47, 48, 52, 55, 59, 60, 64, 67, 71, 72, 76, 79, 83}, 0.0, 8.0));
        render("05_stress_16_voices_body", *e, ev, 9.0, sr, out); delete e;
    }
    { // 6: every body type at extreme settings across the whole keyboard
        for (int type = 1; type <= 6; ++type) {
            Engine* e = fresh();
            e->setParam(P_BODY_TYPE, (float)type); e->setParam(P_BODY_MIX, 1.f); e->setParam(P_BODY_DECAY, 10.f);
            e->setParam(P_BODY_TONE, type % 2 ? 1.f : 0.f); e->setParam(P_BODY_PICK, 1.f); e->setParam(P_BODY_TUNE, type % 2 ? 24.f : -24.f);
            e->setParam(P_LAPIS_NOISE, 1.f); e->setParam(P_VF_CUTOFF, 20000.f); e->setParam(P_ENV_AMP_D, 2.f);
            std::vector<Ev> ev;
            for (int n = 0; n < 128; n += 9) add(ev, chord({ n }, n / 128.0 * 4.0, n / 128.0 * 4.0 + 0.4, 1.f));
            render(("06_body_extreme_" + std::to_string(type)).c_str(), *e, ev, 6.0, sr, out); delete e;
        }
    }
    { // 7: note repeats: a 16-note chord, 16 hits each at 1/32 climbing an octave per hit,
      // Random and Wolfram sequences, fast re-presses; must end silent (no stuck notes)
        for (int seq = 1; seq <= 3; seq += 2) {
            Engine* e = fresh();
            e->setParam(P_RPT_ON, 1); e->setParam(P_RPT_COUNT, 16); e->setParam(P_RPT_RATE, 5); e->setParam(P_RPT_PITCH, 12);
            e->setParam(P_RPT_SEQ, (float)seq); e->setParam(P_RPT_GATE, 1.f); e->setParam(P_RPT_SWING, 0.5f); e->setParam(P_ENV_AMP_R, 0.3f);
            std::vector<Ev> ev; add(ev, chord({36, 40, 43, 47, 48, 52, 55, 59, 60, 64, 67, 71, 72, 76, 79, 83}, 0.0, 3.0));
            for (int k = 0; k < 12; ++k) add(ev, chord({ 60 + k }, 3.2 + k * 0.05, 3.22 + k * 0.05));
            render(("07_repeats_" + std::to_string(seq)).c_str(), *e, ev, 7.0, sr, out); delete e;
        }
    }
    { // 8: rule lanes: the same phrase through rules 30, 90 and 110 with every target on;
      // arp (with echo throw while echo is off) and note repeats
        for (int rule : { 30, 90, 110 }) {
            Engine* e = fresh();
            e->setParam(P_ARP_ON, 1); e->setParam(P_ARP_MODE, 5); e->setParam(P_ARP_OCTAVES, 2); e->setParam(P_ARP_RATE, 3);
            e->setParam(P_ARP_RULE, (float)rule); e->setParam(P_ARP_RATCHET, 3); e->setParam(P_ARP_RATCHET_SRC, 1);
            e->setParam(P_ARP_R_ACCENT, 1); e->setParam(P_ARP_R_PITCH, 7); e->setParam(P_ARP_R_GATE, 1); e->setParam(P_ARP_R_PAN, 1);
            e->setParam(P_ARP_R_ECHO, 1); e->setParam(P_ARP_R_CUTOFF, 1);
            e->setParam(P_ENV_AMP_D, 0.2f); e->setParam(P_ENV_AMP_S, 0.2f); e->setParam(P_ENV_AMP_R, 0.15f);
            std::vector<Ev> ev; add(ev, chord({50, 53, 57, 60}, 0.0, 4.0));
            render(("08_arp_rule_" + std::to_string(rule)).c_str(), *e, ev, 6.0, sr, out); delete e;
            e = fresh();
            e->setParam(P_RPT_ON, 1); e->setParam(P_RPT_COUNT, 16); e->setParam(P_RPT_RATE, 3); e->setParam(P_RPT_SEQ, 1);
            e->setParam(P_RPT_RULE, (float)rule); e->setParam(P_RPT_RULE_SEED, 2);
            e->setParam(P_RPT_R_ACCENT, 1); e->setParam(P_RPT_R_PITCH, 12); e->setParam(P_RPT_R_GATE, 1); e->setParam(P_RPT_R_PAN, 1);
            e->setParam(P_RPT_R_ECHO, 0.7f); e->setParam(P_RPT_R_CUTOFF, -1); e->setParam(P_ECHO_ON, 1);
            std::vector<Ev> ev2; add(ev2, chord({48}, 0.0, 2.2)); add(ev2, chord({55}, 2.5, 4.5));
            render(("08_rpt_rule_" + std::to_string(rule)).c_str(), *e, ev2, 6.0, sr, out); delete e;
        }
    }
    { // 9: Wolfram acting on the sound: a held saw chord through the harmonic sieve (rule 90,
      // 16 voices with unison for CPU) and the cell gate (rule 30, stereo)
        Engine* e = fresh();
        e->setParam(P_MIX_X, 0.f); e->setParam(P_MIX_Y, 0.f); e->setParam(P_LAPIS_UNISON, 3);
        e->setParam(P_CA_SIEVE, 1.f); e->setParam(P_CA1_RULE, 90); e->setParam(P_CA1_CLOCK, 2); e->setParam(P_CA1_SEED, 0);
        e->setParam(P_CA_SIEVE_RES, 0.6f);
        std::vector<Ev> ev; add(ev, chord({36, 40, 43, 47, 48, 52, 55, 59, 60, 64, 67, 71, 72, 76, 79, 83}, 0.0, 5.0));
        render("09_sieve_16_voices", *e, ev, 6.0, sr, out); delete e;
        e = fresh();
        e->setParam(P_MIX_X, 0.f); e->setParam(P_MIX_Y, 0.f);
        e->setParam(P_CA_GATE, 1.f); e->setParam(P_CA2_RULE, 30); e->setParam(P_CA2_CLOCK, 2); e->setParam(P_CA_GATE_FILTER, 0.7f);
        std::vector<Ev> ev2; add(ev2, chord({48, 55, 60}, 0.0, 4.0));
        render("09_cell_gate", *e, ev2, 5.0, sr, out); delete e;
    }
    { // 10: rule tone: each core played by the voice's own automaton; 16 voices for CPU
        static const int rules[4] = { 30, 90, 110, 4 };
        for (int k = 0; k < 4; ++k) {
            for (int core = 0; core < 3; ++core) {
                Engine* e = fresh();
                // corners of the triangle: gold top, lapis left, carnelian right
                e->setParam(P_MIX_Y, core == 0 ? 1.f : 0.f); e->setParam(P_MIX_X, core == 2 ? 1.f : core == 0 ? 0.5f : 0.f);
                e->setParam(P_RT_RULE, (float)rules[k]); e->setParam(P_RT_STEP, 24.f); e->setParam(P_RT_MODE, (float)(k & 1));
                e->setParam(core == 0 ? P_RT_GOLD : core == 1 ? P_RT_LAPIS : P_RT_CARN, 1.f);
                std::vector<Ev> ev; add(ev, chord({45}, 0.0, 1.8)); add(ev, chord({52, 57}, 2.0, 3.8));
                render(("10_tone_r" + std::to_string(rules[k]) + "_core" + std::to_string(core)).c_str(), *e, ev, 4.5, sr, out); delete e;
            }
        }
        Engine* e = fresh();
        e->setParam(P_MIX_X, 0.33f); e->setParam(P_MIX_Y, 0.33f); e->setParam(P_LAPIS_UNISON, 3);
        e->setParam(P_RT_RULE, 110); e->setParam(P_RT_STEP, 2.f); e->setParam(P_RT_GOLD, 1); e->setParam(P_RT_LAPIS, 1); e->setParam(P_RT_CARN, 1);
        std::vector<Ev> ev; add(ev, chord({36, 40, 43, 47, 48, 52, 55, 59, 60, 64, 67, 71, 72, 76, 79, 83}, 0.0, 5.0));
        render("10_tone_16_voices", *e, ev, 6.0, sr, out); delete e;
    }
    return 0;
}
