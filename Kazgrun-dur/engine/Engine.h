// Kazgrun-dur engine: voices, the merged-core triangle, modulation, arp and
// effects. Framework-free; the plugin wrapper feeds it parameters, MIDI and
// transport, and calls process().
#pragma once
#include "Params.h"
#include "Cores.h"
#include "Wolfram.h"
#include "Fx.h"
#include "Body.h"
#include "Modulation.h"
#include <atomic>
#include <vector>

namespace kz {

constexpr int kMaxVoices = 32;
constexpr int kControlBlock = 32;
constexpr int kNumSlots = 16;
constexpr int kNumTables = 16;

struct Voice {
    int note = -1;
    float velocity = 0, relVel = 0, polyAT = 0, noteRandom = 0;
    bool gateOn = false;
    uint64_t age = 0;
    float pitch = 60, targetPitch = 60;
    float tSinceOn = 0;

    GoldCore gold;
    LapisCore lapis;
    CarnelianCore carn;
    Adsr amp, env1, env2;
    Lfo lfo[3];
    Svf vf[2][2];  // [stage][channel]
    ModalBody body;
    HarmonicSieve sieve;
    RuleTone rt;

    float gPrev = 0, lPrev = 0, cPrev = 0;
    float follow[3] = {}, accAbs[3] = {};
    float driftPitch = 0, driftCut = 1, driftPos = 0, driftIdx = 0, wander = 0;
    float ampPrev = 0, ampNow = 0;

    // control-rate results
    float dest[NUM_DESTS] = {};
    float modView[NUM_DESTS] = {};
    float edgeAmt[6] = {}; int edgeMode[6] = {};
    float wG = 0, wL = 0, wC = 0;
    int tapG = 1, tapL = 1, tapC = 1;
    int vfMode = 0; bool vf24 = true, vfLadder = false, vfBypassLapis = false;
    float vfDrive = 0, velGain = 1, panL = 1, panR = 1;
    bool lapisCutoffAudioMod = false;
    bool useCapture = false; int tableIdx = 0; bool useSample = false;

    // voice stealing
    float stealGain = 1; bool stealing = false;
    int pendingNote = -1; float pendingVel = 0;
    float pendingCut = 1, pendingPan = 0;
    // per-hit shaping from a rule lane (filter multiplier, pan offset), set at note start
    float ruleCut = 1, rulePan = 0;

    bool active() const { return note >= 0; }
};

// A rule lane: an elementary automaton (16 cells, wrapping) that steps once per hit
// of the arp or of note repeats. Neighbouring cells around the centre decide what
// each hit does, so the rule number is heard directly:
//   cell c   : the hit sounds (Rule) or rests (Rule inverse)
//   cell c+1 : accent        cell c-1 : pitch step      cell c+2 : long gate
//   cell c+3 : echo throw    cells c-2..c : pan         live cells in the row : cutoff
struct RuleLane {
    WolframUnit u;
    struct Hit { bool live = true, accent = false, pitch = false, gate = false, echo = false; float pan = 0.5f, density = 0.5f; };
    RuleLane() { u.width = 16; u.tap = 8; u.window = 4; u.seedCentre(); }
    void start(int rule, int seedMode, int note, float vel) {
        u.rule = rule & 255;
        switch (seedMode) {
            case 1: u.seedRandom(); break;
            case 2: u.seedNote(note, vel * 127.f); break;
            case 3: if ((u.cells & u.mask()) == 0) u.seedCentre(); break;   // Flow: keep evolving
            default: u.seedCentre(); break;
        }
    }
    Hit read() const {
        auto bit = [this](int off) { return ((u.cells >> ((u.tap + off + 16) % 16)) & 1ull) != 0; };
        Hit h;
        h.live = bit(0); h.accent = bit(1); h.pitch = bit(-1); h.gate = bit(2); h.echo = bit(3);
        h.pan = (float)((bit(-2) ? 4 : 0) + (bit(-1) ? 2 : 0) + (bit(0) ? 1 : 0)) / 7.f;
        uint64_t x = u.cells & u.mask(); int pc = 0; while (x) { x &= x - 1; ++pc; }
        h.density = (float)pc / 16.f;
        return h;
    }
    Hit next(int rule) {
        u.rule = rule & 255; u.step();
        if ((u.cells & u.mask()) == 0) u.seedCentre();   // a rule that dies restarts from the centre
        return read();
    }
};

// What a lane hit does to a note, from the six target amounts.
struct HitShape { int note; float vel, gateMul, pan, cutMul, echo; };

class Engine {
public:
    Engine();
    void prepare(double sampleRate, int maxBlockSize);
    void reset();

    // parameters (native units, as in Params.h)
    void setParam(int index, float value);
    float getParam(int index) const { return target[index]; }
    ModSlot slots[kNumSlots];

    // MIDI
    void noteOn(int note, float velocity);
    void noteOff(int note, float releaseVelocity = 0.5f);
    void allNotesOff();
    void pitchBend(float v) { bend = clampf(v, -1.f, 1.f); }         // -1..1
    void modWheel(float v) { wheel = clampf(v, 0.f, 1.f); }
    void channelPressure(float v) { chanAT = clampf(v, 0.f, 1.f); }
    void polyPressure(int note, float v);

    // host transport, once per block before process()
    void setTransport(double bpm, double ppqPosition, bool playing);

    // optional user sample for the Carnelian "Sample" source (copied)
    void setSample(const float* data, int length, double sampleRate);

    void process(float* outL, float* outR, int numSamples);

    // GUI read-outs (safe to read from another thread)
    std::atomic<float> orbLevel[3];
    std::atomic<uint64_t> wolframRows[2][16];
    // grain cloud of the newest voice: x = position in source 0..1, y = window 0..1, z = pan 0..1
    static constexpr int kGrainView = 32;
    std::atomic<float> grainX[kGrainView], grainY[kGrainView], grainPan[kGrainView];
    std::atomic<float> outputPeak { 0.f };
    std::atomic<int> arpStepView { -1 };
    std::atomic<uint32_t> repeatPattern { 0xffffffffu };
    // rows of the two rule lanes (newest last), for the GUI
    std::atomic<uint32_t> laneRows[2][16];
    // rule tone of the newest voice: its last 16 rows and one cycle of its wave
    std::atomic<uint32_t> toneRows[16];
    std::atomic<float> toneWave[64];
    std::atomic<int> toneWidth { 16 };
    std::atomic<int> laneRule[2];   // which repeat hits the sequence lets through (newest note)
    // summed matrix offset per destination of the newest voice (amount x source, about -1..1)
    std::atomic<float> modView[NUM_DESTS];
    int activeVoices() const;

private:
    void controlTick(int n);
    void updateGlobalSources(float dt);
    void stepClocks(double beatsBefore, double beatsAfter, float dt);
    void computeVoice(Voice& v, float dt);
    void renderVoice(Voice& v, float* L, float* R, int n);
    void runFx(float* L, float* R, int n);

    void internalNoteOn(int note, float vel);
    void internalNoteOff(int note);
    void startVoice(Voice& v, int note, float vel, bool retrigger);
    Voice* allocateVoice();
    void arpTick(double beatsBefore, double beatsAfter);
    void arpReleaseCurrent();
    void buildTables();
    void rebuildWindow(float w);

    double sr = 48000;
    float target[NUM_PARAMS] = {}, cur[NUM_PARAMS] = {};
    bool isExp[NUM_PARAMS] = {}; float modRange[NUM_PARAMS] = {};
    float smoothCoef = 0;

    Voice voices[kMaxVoices];
    uint64_t ageCounter = 0;
    float lastPitch = 60;
    Rng rng;

    // global modulation state
    float src[NUM_SOURCES] = {};
    Lfo globalLfo[3];
    WolframUnit ca[2];
    double caFree[2] = {};
    int lastSeedMode[2] = {-1, -1};
    float bend = 0, wheel = 0, chanAT = 0;

    // transport
    double bpm = 120, beatPos = 0, hostPpq = 0;
    bool hostPlaying = false, transportFresh = false;

    // mono / legato note stack
    int noteStack[128]; int stackSize = 0;

    // arp
    int held[128]; int heldCount = 0; int physicalDown = 0;
    bool arpWasOn = false;
    long arpStep = -1; int arpIndex = 0; bool arpUp = true;
    int arpHitsLeft = 0, arpHitNum = 0, arpBaseNote = -1;
    double arpNextHit = 0, arpHitInterval = 0, arpOffAt = -1;
    int arpSounding = -1; float arpVel = 0.8f;
    bool arpFresh = true; RuleLane::Hit arpHit; HitShape arpShape {};
    // note repeats: each played note schedules its repeat hits on a free-running beat clock
    struct Repeat { int note = -1, src = -1; float vel = 0, cut = 1, pan = 0, echo = 0; double at = 0, off = 0; bool sounding = false, hold = false; };
    static constexpr int kMaxRepeats = 96;
    Repeat repeats[kMaxRepeats];
    double rptClock = 0;
    bool keyDown[128] = {};
    void scheduleRepeats(int note, float vel);
    // rule lanes: 0 = arp, 1 = repeats
    RuleLane lanes[2];
    HitShape shapeHit(int lane, const RuleLane::Hit& h, int note, float vel) const;
    void pushLaneRow(int lane);
    void noteOnShaped(int note, float vel, float cut, float pan, float echo);
    float hitCut = 1, hitPan = 0;          // consumed by startVoice
    float throwEnv = 0, throwCoef = 0.999f; // echo throw envelope
    float cellGateL = 1, cellGateR = 1;      // Wolfram cell gate state
    Svf gateFiltL, gateFiltR;
    void repeatTick(double dBeats);

    // Carnelian sources
    std::vector<float> tables;  // kNumTables * tableLen
    int tableLen = 0;
    std::vector<float> userSample; float userSampleRate = 48000;
    std::vector<float> window; float windowParam = -1;

    // effects
    Forge forge; Choir choir; Echo echo; Hall hall; Tilt tilt; Seal seal;
    std::vector<float> voiceL, voiceR;
};

} // namespace kz
