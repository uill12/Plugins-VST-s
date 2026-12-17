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

    bool active() const { return note >= 0; }
};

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
    std::atomic<uint32_t> repeatPattern { 0xffffffffu };   // which repeat hits the sequence lets through (newest note)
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
    // note repeats: each played note schedules its repeat hits on a free-running beat clock
    struct Repeat { int note = -1, src = -1; float vel = 0; double at = 0, off = 0; bool sounding = false, hold = false; };
    static constexpr int kMaxRepeats = 96;
    Repeat repeats[kMaxRepeats];
    double rptClock = 0;
    bool keyDown[128] = {};
    void scheduleRepeats(int note, float vel);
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
