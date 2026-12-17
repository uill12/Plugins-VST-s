#include "Engine.h"
#include <cstring>

namespace kz {

static const float kTableRootHz = 261.6256f;  // tables are recorded at middle C

Engine::Engine() {
    for (int i = 0; i < NUM_PARAMS; ++i) {
        const ParamInfo& p = paramInfo(i);
        target[i] = cur[i] = p.def;
        isExp[i] = p.kind == Kind::F && p.skewCentre > 0 && p.min > 0;
        modRange[i] = isExp[i] ? std::log2(p.max / p.min) : (p.max - p.min);
    }
    for (auto& a : orbLevel) a.store(0.f);
    for (auto& u : wolframRows) for (auto& r : u) r.store(0);
    for (auto& r : toneRows) r.store(0);
    for (auto& w : toneWave) w.store(0.f);
    for (auto& u : laneRows) for (auto& r : u) r.store(0);
    for (auto& r : laneRule) r.store(30);
    for (auto& m : modView) m.store(0.f);
    for (int i = 0; i < kGrainView; ++i) { grainX[i].store(-1.f); grainY[i].store(0.f); grainPan[i].store(0.5f); }
    // starter routes, all at zero depth: raise mm1..mm4 to hear them
    slots[0] = {S_LFO1, P_GOLD_INDEX, S_NONE, CURVE_LINEAR};
    slots[1] = {S_CA1_DENSITY, P_CARN_POSITION, S_NONE, CURVE_LINEAR};
    slots[2] = {S_MOD_WHEEL, P_HEART, S_NONE, CURVE_LINEAR};
    slots[3] = {S_VELOCITY, P_GOLD_INDEX, S_NONE, CURVE_LINEAR};
}

void Engine::prepare(double sampleRate, int maxBlockSize) {
    sr = sampleRate;
    voiceL.assign((size_t)std::max(maxBlockSize, kControlBlock), 0.f);
    voiceR.assign((size_t)std::max(maxBlockSize, kControlBlock), 0.f);
    const int capLen = (int)(4.0 * sr);
    rng.seed(0xC0FFEE);
    for (auto& v : voices) {
        v.carn.allocate(capLen);
        v.carn.sr = (float)sr; v.lapis.sr = (float)sr;
    }
    buildTables();
    windowParam = -1; rebuildWindow(cur[P_CARN_WINDOW]);
    forge.sr = (float)sr; choir.allocate((float)sr); echo.allocate((float)sr); hall.allocate((float)sr);
    tilt.sr = (float)sr; seal.sr = (float)sr;
    smoothCoef = std::exp(-1.f / (0.02f * (float)sr / kControlBlock));   // ~20 ms
    for (int i = 0; i < 2; ++i) { ca[i].rng.seed(0xA5A5 + i * 77); ca[i].width = 16; ca[i].seedCentre(); }
    for (int i = 0; i < 3; ++i) globalLfo[i].rng.seed(0x1234 + i);
    for (int i = 0; i < 2; ++i) { lanes[i].u.rng.seed(0x5EED + i * 131); lanes[i].u.seedCentre(); }
    throwCoef = std::exp(-1.f / (0.18f * (float)sr));   // echo throw lasts about a hit
    reset();
}

void Engine::reset() {
    for (auto& v : voices) { v.note = -1; v.amp.kill(); v.env1.kill(); v.env2.kill(); }
    stackSize = 0; heldCount = 0; physicalDown = 0; arpSounding = -1; arpStep = -1;
    choir.dl.clear(); choir.dr.clear(); echo.dl.clear(); echo.dr.clear();
}

void Engine::setParam(int i, float v) {
    if (i < 0 || i >= NUM_PARAMS) return;
    const ParamInfo& p = paramInfo(i);
    target[i] = clampf(v, p.min, p.max);
    if (p.kind != Kind::F) cur[i] = target[i];
}

void Engine::setTransport(double bpm_, double ppq, bool playing) {
    if (bpm_ > 1) bpm = bpm_;
    hostPlaying = playing; hostPpq = ppq; transportFresh = true;
}

void Engine::setSample(const float* data, int length, double sampleRate) {
    userSample.assign(data, data + std::max(0, length));
    userSampleRate = (float)sampleRate;
}

// ------------------------------------------------------------ tables
void Engine::buildTables() {
    tableLen = (int)sr;  // one second each
    tables.assign((size_t)kNumTables * tableLen, 0.f);
    Rng r; r.seed(777);
    const float f0 = kTableRootHz;
    auto T = [&](int t) { return tables.data() + (size_t)t * tableLen; };
    const float srf = (float)sr;
    for (int i = 0; i < tableLen; ++i) {
        const float t = i / srf, ph = f0 * t;
        const float life = (float)i / tableLen;  // 0..1 across the table
        float s;
        // 1 evolving saw: brightness falls across the table
        s = 0; for (int h = 1; h <= 40; ++h) { if (f0 * h > srf * 0.45f) break; s += sinCycles(ph * h) / h * std::exp(-h * life * 0.15f); }
        T(0)[i] = s * 0.5f;
        // 2 bell: inharmonic partials
        s = sinCycles(ph) + 0.6f * sinCycles(ph * 2.76f) * std::exp(-t * 3) + 0.4f * sinCycles(ph * 5.4f) * std::exp(-t * 5) + 0.25f * sinCycles(ph * 8.93f) * std::exp(-t * 8);
        T(1)[i] = s * 0.45f;
        // 7 organ drawbars
        s = sinCycles(ph) + 0.7f * sinCycles(ph * 2) + 0.5f * sinCycles(ph * 3) + 0.4f * sinCycles(ph * 4) + 0.25f * sinCycles(ph * 6) + 0.2f * sinCycles(ph * 8);
        T(6)[i] = s * 0.3f;
        // 9 FM bell
        T(8)[i] = sinCycles(ph + 1.8f * std::exp(-t * 2.f) * sinCycles(ph * 3.5f)) * 0.7f;
        // 10 glass: odd harmonics, high
        s = 0; for (int h = 1; h <= 15; h += 2) s += sinCycles(ph * h) * (h > 4 ? 0.5f : 0.2f) / std::sqrt((float)h);
        T(9)[i] = s * 0.4f;
        // 11 drone stack with slow beating
        s = sinCycles(ph) + 0.6f * sinCycles(ph * 1.5f * 1.002f) + 0.5f * sinCycles(ph * 2.f * 0.998f) + 0.3f * sinCycles(ph * 3.f * 1.003f);
        T(10)[i] = s * 0.35f;
        // 13 PWM square
        { const float pw = 0.5f + 0.4f * sinCycles(t * 0.7f); const float p = ph - std::floor(ph); T(12)[i] = (p < pw ? 0.4f : -0.4f); }
        // 15 sub sine + triangle
        { const float p = ph - std::floor(ph); T(14)[i] = 0.5f * sinCycles(ph * 0.5f) + 0.3f * (1.f - 4.f * std::fabs(p - 0.5f)); }
    }
    // 3, 4 vowels: pulse train through formant resonators
    auto vowel = [&](float* out, float a, float b, float c) {
        Svf f1, f2, f3; f1.set(a, 0.9f, srf); f2.set(b, 0.9f, srf); f3.set(c, 0.9f, srf);
        for (int i = 0; i < tableLen; ++i) {
            const float ph = f0 * i / srf; const float p = ph - std::floor(ph);
            const float x = 2.f * p - 1.f;
            out[i] = (f1.process(x, 1) + 0.6f * f2.process(x, 1) + 0.3f * f3.process(x, 1)) * 0.5f;
        }
    };
    vowel(T(2), 700, 1220, 2600);
    vowel(T(3), 300, 870, 2240);
    // 5 choir: detuned saws
    for (int i = 0; i < tableLen; ++i) {
        float s = 0; const float t = i / srf;
        const float det[5] = {1.f, 1.004f, 0.996f, 1.009f, 0.991f};
        for (float d : det) { float p = f0 * d * t; p -= std::floor(p); s += 2.f * p - 1.f; }
        T(4)[i] = s * 0.15f;
    }
    // 6 breath: noise through resonances at f0 and 2 f0
    { Svf a, b; a.set(f0, 0.97f, srf); b.set(f0 * 2, 0.95f, srf);
      for (int i = 0; i < tableLen; ++i) { const float n = r.bi(); T(5)[i] = (a.process(n, 1) + 0.5f * b.process(n, 1)) * 0.9f; } }
    // 7 plucked string (Karplus-Strong)
    { const int per = (int)(srf / f0); std::vector<float> ks((size_t)per); for (auto& x : ks) x = r.bi();
      for (int i = 0; i < tableLen; ++i) { const int k = i % per; const int k1 = (k + 1) % per; const float y = ks[(size_t)k]; ks[(size_t)k] = 0.4985f * (y + ks[(size_t)k1]); T(7)[i] = y * 0.6f; } }
    // 12 noise grains: short bursts
    for (int i = 0; i < tableLen; ++i) { const int burst = (i / 2400) % 3; const float env = std::exp(-(float)(i % 2400) / 300.f); T(11)[i] = burst == 0 ? r.bi() * env * 0.6f : r.bi() * env * 0.2f; }
    // 14 sweep: saw through a falling lowpass
    { Svf f; for (int i = 0; i < tableLen; ++i) { if ((i & 31) == 0) f.set(200.f + 8000.f * std::exp(-4.f * i / (float)tableLen), 0.6f, srf); float p = f0 * i / srf; p -= std::floor(p); T(13)[i] = f.process(2.f * p - 1.f, 0) * 0.6f; } }
    // 16 Rule 30 wave: each period's steps are one row of the automaton
    { WolframUnit u; u.width = 32; u.rule = 30; u.seedCentre();
      const int per = (int)(srf / f0);
      for (int i = 0; i < tableLen; ++i) {
          const int k = i % per; if (k == 0 && i > 0) u.step();
          const int cell = (k * 32) / per;
          T(15)[i] = ((u.cells >> cell) & 1ull) ? 0.35f : -0.35f;
      } }
}

void Engine::rebuildWindow(float w) {
    if (std::fabs(w - windowParam) < 0.005f) return;
    windowParam = w;
    const int n = CarnelianCore::kWin;
    window.assign((size_t)n + 2, 0.f);
    // smooth (w=0): Hann. sharp (w=1): flat top with short edges.
    const float p = 2.f * (1.f - w) + 0.08f;
    for (int i = 0; i <= n; ++i) {
        const float x = (float)i / n;
        window[(size_t)i] = std::pow(std::max(0.f, std::sin(kPi * x)), p);
    }
    window[(size_t)n + 1] = 0.f;
    for (auto& v : voices) v.carn.window = window.data();
}

// ------------------------------------------------------------ notes
int Engine::activeVoices() const { int c = 0; for (auto& v : voices) c += v.active(); return c; }

Voice* Engine::allocateVoice() {
    const int maxV = std::clamp((int)cur[P_VOICES], 1, kMaxVoices);
    for (int i = 0; i < maxV; ++i) if (!voices[i].active()) return &voices[i];
    // steal: oldest released voice first, then the quietest
    Voice* best = nullptr;
    for (int i = 0; i < maxV; ++i) { Voice& v = voices[i]; if (!v.gateOn && !v.stealing && (!best || v.age < best->age)) best = &v; }
    if (!best) for (int i = 0; i < maxV; ++i) { Voice& v = voices[i]; if (!v.stealing && (!best || v.amp.value < best->amp.value)) best = &v; }
    return best ? best : &voices[0];
}

void Engine::startVoice(Voice& v, int note, float vel, bool retrigger) {
    const bool fresh = !v.active();
    v.note = note; v.velocity = vel; v.gateOn = true; v.age = ++ageCounter;
    v.ruleCut = hitCut; v.rulePan = hitPan;
    v.targetPitch = (float)note;
    if (fresh || retrigger) {
        v.pitch = (cur[P_GLIDE] > 0.0005f) ? lastPitch : (float)note;
        v.tSinceOn = 0; v.relVel = 0; v.polyAT = 0;
        v.noteRandom = rng.uni();
        const float d = cur[P_DRIFT];
        v.driftPitch = d * rng.bi() * 0.12f;  // up to 12 cents
        v.driftCut = std::exp2(d * rng.bi() * 0.3f);
        v.driftPos = d * rng.bi() * 0.05f;
        v.driftIdx = d * rng.bi() * 0.15f;
        if (fresh) {
            v.gold.reset(0); v.lapis.reset(rng); v.carn.reset(rng);
            for (auto& st : v.vf) for (auto& f : st) f.reset();
            v.body.reset(); v.body.rng.seed(rng.next()); v.sieve.reset();
            v.gPrev = v.lPrev = v.cPrev = 0; v.ampPrev = 0;
            for (int k = 0; k < 3; ++k) v.follow[k] = 0;
        }
        v.rt.rng.seed((uint32_t)(0x9E3779B9u * (uint32_t)(ageCounter + 1) ^ (uint32_t)note));   // own seed: leaves the engine rng untouched
        v.rt.width = std::clamp((int)cur[P_RT_WIDTH], 8, 32);
        v.rt.seed((int)cur[P_RT_SEED], note, vel);
        v.rt.sinceBuild = 1e9f;
        v.amp.gate(true); v.env1.gate(true); v.env2.gate(true);
        if ((int)cur[P_BODY_TYPE] > 0) v.body.strike(cur[P_BODY_PICK] * (0.35f + 0.65f * vel), cur[P_BODY_TONE], (float)sr);
        for (int k = 0; k < 3; ++k) {
            const int base = P_LFO1_SHAPE + k * (P_LFO2_SHAPE - P_LFO1_SHAPE);
            if (cur[base + 6] > 0.5f || fresh) v.lfo[k].retrigger();   // LFOn_RETRIG
            v.lfo[k].rng.seed(rng.next());
        }
    }
    lastPitch = (float)note;
    // Wolfram units: note seeds and note clocks
    for (int u = 0; u < 2; ++u) {
        const int b = u == 0 ? P_CA1_RULE : P_CA2_RULE;
        if ((int)cur[b + 4] == 2) ca[u].seedNote(note, vel * 127.f);   // seed = Note
        if ((int)cur[b + 2] == 5) ca[u].step();                        // clock = Note
    }
}

void Engine::internalNoteOn(int note, float vel) {
    const int mode = (int)cur[P_PLAY_MODE];
    if (mode == 0) {
        Voice* v = allocateVoice();
        if (v->active() && v->amp.value > 0.001f) {
            v->stealing = true; v->pendingNote = note; v->pendingVel = vel; v->pendingCut = hitCut; v->pendingPan = hitPan;
        } else startVoice(*v, note, vel, true);
        return;
    }
    // mono / legato
    for (int i = 0; i < stackSize; ++i) if (noteStack[i] == note) { std::memmove(noteStack + i, noteStack + i + 1, sizeof(int) * (size_t)(stackSize - i - 1)); --stackSize; break; }
    if (stackSize < 128) noteStack[stackSize++] = note;
    Voice& v = voices[0];
    const bool legato = mode == 2 && v.active() && v.gateOn;
    if (!v.active()) lastPitch = (float)note;
    startVoice(v, note, vel, !legato);
    if (legato || cur[P_GLIDE] > 0.0005f) v.targetPitch = (float)note; else v.pitch = v.targetPitch = (float)note;
}

void Engine::internalNoteOff(int note) {
    const int mode = (int)cur[P_PLAY_MODE];
    if (mode == 0) {
        for (auto& v : voices) {
            if (v.stealing && v.pendingNote == note) { v.pendingNote = -1; }
            if (v.active() && v.gateOn && v.note == note) {
                v.gateOn = false; v.amp.gate(false); v.env1.gate(false); v.env2.gate(false);
            }
        }
        return;
    }
    for (int i = 0; i < stackSize; ++i) if (noteStack[i] == note) { std::memmove(noteStack + i, noteStack + i + 1, sizeof(int) * (size_t)(stackSize - i - 1)); --stackSize; break; }
    Voice& v = voices[0];
    if (!v.active() || v.note != note) return;
    if (stackSize > 0) {  // fall back to the previous held note, legato
        const int prev = noteStack[stackSize - 1];
        v.note = prev; v.targetPitch = (float)prev;
        if (cur[P_GLIDE] <= 0.0005f) v.pitch = (float)prev;
    } else {
        v.gateOn = false; v.amp.gate(false); v.env1.gate(false); v.env2.gate(false);
    }
}

void Engine::noteOn(int note, float vel) {
    if (note >= 0 && note < 128) keyDown[note] = true;
    if (cur[P_ARP_ON] > 0.5f) {
        if (physicalDown == 0 && cur[P_ARP_LATCH] > 0.5f) heldCount = 0;  // new chord replaces the latched one
        ++physicalDown;
        bool found = false;
        for (int i = 0; i < heldCount; ++i) if (held[i] == note) found = true;
        if (!found && heldCount < 128) held[heldCount++] = note;
        arpVel = vel;
        return;
    }
    if (cur[P_RPT_ON] > 0.5f) scheduleRepeats(note, vel);   // plays the note as its first hit
    else internalNoteOn(note, vel);
}

// ------------------------------------------------------------ rule lanes
HitShape Engine::shapeHit(int lane, const RuleLane::Hit& h, int note, float vel) const {
    const int b = lane == 0 ? P_ARP_R_ACCENT : P_RPT_R_ACCENT;   // accent, pitch, gate, pan, echo, cutoff in order
    const float acc = cur[b], gate = cur[b + 2], pan = cur[b + 3], echoAmt = cur[b + 4], cut = cur[b + 5];
    HitShape s;
    s.note = std::clamp(note + (h.pitch ? (int)cur[b + 1] : 0), 0, 127);
    s.vel = clampf(vel * (h.accent ? 1.f + 0.5f * acc : 1.f - 0.6f * acc), 0.02f, 1.f);
    s.gateMul = h.gate ? 1.f + gate : 1.f - 0.75f * gate;
    s.pan = (h.pan * 2.f - 1.f) * pan;
    s.cutMul = std::exp2(cut * (h.density * 2.f - 1.f) * 3.f);   // up to +-3 octaves
    s.echo = h.echo ? echoAmt : 0.f;
    return s;
}

void Engine::pushLaneRow(int lane) {
    for (int r = 15; r > 0; --r) laneRows[lane][r].store(laneRows[lane][r - 1].load(std::memory_order_relaxed), std::memory_order_relaxed);
    laneRows[lane][0].store((uint32_t)(lanes[lane].u.cells & 0xffffu), std::memory_order_relaxed);
    laneRule[lane].store(lanes[lane].u.rule, std::memory_order_relaxed);
}

void Engine::noteOnShaped(int note, float vel, float cut, float pan, float echoAmt) {
    hitCut = cut; hitPan = pan;
    internalNoteOn(note, vel);
    hitCut = 1; hitPan = 0;
    if (echoAmt > 0) throwEnv = std::max(throwEnv, echoAmt);
}

// ------------------------------------------------------------ note repeats
static const double kRateBeats[6] = {1.0, 0.5, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125};

void Engine::scheduleRepeats(int note, float vel) {
    const int count = std::clamp((int)cur[P_RPT_COUNT], 1, 16);
    const double step = kRateBeats[std::clamp((int)cur[P_RPT_RATE], 0, 5)];
    const double swing = cur[P_RPT_SWING] * 0.5 * step;
    const int seq = (int)cur[P_RPT_SEQ];
    const int rule = (int)cur[P_RPT_RULE];
    // the lane is (re)seeded by the played note, then steps once per hit
    RuleLane& lane = lanes[1];
    lane.u.tap = (int)cur[P_RPT_RULE_CELL] & 15;
    lane.start(rule, (int)cur[P_RPT_RULE_SEED], note, vel);
    RuleLane::Hit hit[16];
    hit[0] = lane.read(); pushLaneRow(1);
    for (int k = 1; k < count; ++k) { hit[k] = lane.next(rule); pushLaneRow(1); }
    uint32_t mask = 0xffffffffu;
    if (seq == 1 || seq == 2) {
        mask = 0;
        for (int k = 0; k < count; ++k) if (hit[k].live == (seq == 1)) mask |= 1u << k;
    } else if (seq == 3) {
        mask = 0;
        for (int k = 0; k < 16; ++k) if (rng.uni() < 0.6f) mask |= 1u << k;
    }
    mask |= 1u;                              // the played note always sounds
    if (count > 1) mask |= 1u << (count - 1);  // and the sequence always ends on its last step
    repeatPattern.store(mask, std::memory_order_relaxed);
    const HitShape h0 = shapeHit(1, hit[0], note, vel);
    if (count < 2) { noteOnShaped(h0.note, h0.vel, h0.cutMul, h0.pan, h0.echo); return; }
    auto freeSlot = [this]() -> Repeat* { for (auto& r : repeats) if (r.note < 0) return &r; return nullptr; };
    const float gate = cur[P_RPT_GATE];
    // the played note becomes the first hit: it is gated like the others, so the
    // repeats are heard even on sounds that sustain; the last step rings while the
    // key is held
    noteOnShaped(h0.note, h0.vel, h0.cutMul, h0.pan, h0.echo);
    if (Repeat* o = freeSlot()) {
        o->note = h0.note; o->src = note; o->vel = h0.vel; o->at = rptClock; o->sounding = true; o->hold = false;
        o->off = rptClock + step * std::min(1.f, gate * h0.gateMul);
    }
    for (int k = 1; k < count; ++k) {
        if (!((mask >> k) & 1u)) continue;
        Repeat* slot = freeSlot();
        if (slot == nullptr) return;
        const HitShape h = shapeHit(1, hit[k], note + k * (int)cur[P_RPT_PITCH], vel * std::pow(1.f - cur[P_RPT_DECAY] * 0.85f, (float)k));
        slot->note = h.note; slot->src = note; slot->vel = h.vel;
        slot->cut = h.cutMul; slot->pan = h.pan; slot->echo = h.echo;
        slot->at = rptClock + k * step + ((k & 1) ? swing : 0.0);
        slot->off = slot->at + step * std::min(1.f, gate * h.gateMul);
        slot->sounding = false;
        slot->hold = k == count - 1;
    }
}

void Engine::repeatTick(double dBeats) {
    rptClock += dBeats;
    // offs before ons, so a hit that starts as the previous one ends is not cut
    for (auto& r : repeats) {
        if (r.note < 0 || !r.sounding || rptClock < r.off) continue;
        if (r.hold && keyDown[r.src]) continue;   // the last hit rings until the key is released
        internalNoteOff(r.note);
        r.note = -1;
    }
    for (auto& r : repeats)
        if (r.note >= 0 && !r.sounding && rptClock >= r.at) { noteOnShaped(r.note, r.vel, r.cut, r.pan, r.echo); r.sounding = true; }
}

void Engine::noteOff(int note, float relVel) {
    if (note >= 0 && note < 128) keyDown[note] = false;
    for (auto& r : repeats)   // a held last hit ends with its key
        if (r.note >= 0 && r.sounding && r.hold && r.src == note && rptClock >= r.off) { internalNoteOff(r.note); r.note = -1; }
    for (auto& v : voices) if (v.note == note) v.relVel = relVel;
    if (cur[P_ARP_ON] > 0.5f || heldCount > 0) {
        physicalDown = std::max(0, physicalDown - 1);
        if (cur[P_ARP_LATCH] < 0.5f) {
            for (int i = 0; i < heldCount; ++i) if (held[i] == note) { std::memmove(held + i, held + i + 1, sizeof(int) * (size_t)(heldCount - i - 1)); --heldCount; break; }
        }
        if (cur[P_ARP_ON] > 0.5f) return;
    }
    // while this key's repeats are still playing they gate themselves
    for (auto& r : repeats) if (r.note >= 0 && r.src == note) return;
    internalNoteOff(note);
}

void Engine::allNotesOff() {
    for (auto& r : repeats) r.note = -1;
    for (auto& k : keyDown) k = false;
    heldCount = 0; physicalDown = 0; stackSize = 0; arpReleaseCurrent();
    for (auto& v : voices) if (v.active()) { v.gateOn = false; v.amp.gate(false); v.env1.gate(false); v.env2.gate(false); }
}

void Engine::polyPressure(int note, float val) { for (auto& v : voices) if (v.note == note) v.polyAT = clampf(val, 0, 1); }

// ------------------------------------------------------------ arp
void Engine::arpReleaseCurrent() {
    if (arpSounding >= 0) { internalNoteOff(arpSounding); arpSounding = -1; }
}

void Engine::arpTick(double b0, double b1) {
    const bool on = cur[P_ARP_ON] > 0.5f;
    if (!on) {
        if (arpWasOn) { arpReleaseCurrent(); heldCount = 0; physicalDown = 0; }
        arpWasOn = false; return;
    }
    arpWasOn = true;
    // note-off of the current hit
    if (arpSounding >= 0 && arpOffAt >= 0 && b1 >= arpOffAt) { arpReleaseCurrent(); arpOffAt = -1; }
    if (heldCount == 0) { arpStep = -1; arpHitsLeft = 0; arpFresh = true; return; }

    static const double rates[6] = {1.0, 0.5, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125};
    const double stepBeats = rates[std::clamp((int)cur[P_ARP_RATE], 0, 5)];
    const double swing = cur[P_ARP_SWING] * 0.5;
    // step index with swing: odd steps start late by swing * step
    auto stepAt = [&](double b) {
        const double local = b / stepBeats;
        const double pair = std::floor(local / 2.0);
        const double frac = local - pair * 2.0;
        return (long)(pair * 2.0 + (frac >= 1.0 + swing ? 1.0 : 0.0));
    };
    const long s = stepAt(b1);
    if (s != arpStep && s >= 0) {
        arpStep = s;
        // pick the note
        const int octaves = std::clamp((int)cur[P_ARP_OCTAVES], 1, 4);
        const int total = heldCount * octaves;
        int sorted[128]; std::memcpy(sorted, held, sizeof(int) * (size_t)heldCount);
        const int mode = (int)cur[P_ARP_MODE];
        if (mode != 3) std::sort(sorted, sorted + heldCount);
        // the arp's rule lane: seeded when a phrase starts, one generation per step
        const int rule = (int)cur[P_ARP_RULE];
        lanes[0].u.tap = (int)cur[P_ARP_RULE_CELL] & 15;
        if (arpFresh) { lanes[0].start(rule, (int)cur[P_ARP_RULE_SEED], sorted[0], arpVel); arpHit = lanes[0].read(); arpFresh = false; }
        else arpHit = lanes[0].next(rule);
        pushLaneRow(0);
        int idx = 0;
        switch (mode) {
            case 0: case 3: idx = arpIndex % total; arpIndex = (arpIndex + 1) % total; break;
            case 1: idx = total - 1 - (arpIndex % total); arpIndex = (arpIndex + 1) % total; break;
            case 2: {
                if (total == 1) { idx = 0; break; }
                const int period = 2 * total - 2; const int k = arpIndex % period;
                idx = k < total ? k : period - k; arpIndex = (arpIndex + 1) % period; break;
            }
            case 4: idx = (int)(rng.uni() * total) % total; break;
            default: idx = (int)(lanes[0].u.bits * (total - 1) + 0.5f) % total; break;
        }
        arpBaseNote = sorted[idx % heldCount] + 12 * (idx / heldCount);
        // Wolfram units clocked by arp steps
        for (int u = 0; u < 2; ++u) if ((int)cur[(u == 0 ? P_CA1_RULE : P_CA2_RULE) + 2] == 6) ca[u].step();
        // repeats
        int hits = std::clamp((int)cur[P_ARP_RATCHET], 1, 8);
        switch ((int)cur[P_ARP_RATCHET_SRC]) {
            case 1: if (!arpHit.live) hits = 1; break;   // Rule: live cells ratchet
            case 2: if (arpHit.live) hits = 1; break;    // Rule inverse
            case 3: if (rng.uni() < 0.5f) hits = 1; break;
            default: break;
        }
        arpShape = shapeHit(0, arpHit, arpBaseNote, arpVel);
        arpBaseNote = arpShape.note;
        arpHitsLeft = hits; arpHitNum = 0;
        arpHitInterval = stepBeats / hits;
        arpNextHit = b1;
    }
    while (arpHitsLeft > 0 && b1 >= arpNextHit) {
        arpReleaseCurrent();
        const int note = std::clamp(arpBaseNote + arpHitNum * (int)cur[P_ARP_RATCHET_PITCH], 0, 127);
        const float vel = arpShape.vel * std::pow(1.f - cur[P_ARP_RATCHET_DECAY] * 0.8f, (float)arpHitNum);
        noteOnShaped(note, vel, arpShape.cutMul, arpShape.pan, arpHitNum == 0 ? arpShape.echo : 0.f);
        arpSounding = note;
        arpOffAt = arpNextHit + arpHitInterval * std::min(1.f, cur[P_ARP_GATE] * arpShape.gateMul);
        arpNextHit += arpHitInterval; ++arpHitNum; --arpHitsLeft;
    }
    (void)b0;
}

// ------------------------------------------------------------ control rate
void Engine::stepClocks(double b0, double b1, float dt) {
    static const double div[4] = {1.0, 0.5, 0.25, 0.125};
    for (int u = 0; u < 2; ++u) {
        const int b = u == 0 ? P_CA1_RULE : P_CA2_RULE;
        WolframUnit& w = ca[u];
        w.rule = (int)cur[b]; w.width = std::clamp((int)cur[b + 1], 8, 64);
        w.mutate = cur[b + 5]; w.tap = (int)cur[b + 6]; w.window = (int)cur[b + 7];
        const int seedMode = (int)cur[b + 4];
        if (seedMode != lastSeedMode[u]) { lastSeedMode[u] = seedMode; if (seedMode == 1) w.seedRandom(); else w.seedCentre(); }
        const int clock = (int)cur[b + 2];
        if (clock < 4) {
            const double d = div[clock];
            if (std::floor(b1 / d) != std::floor(b0 / d)) w.step();
        } else if (clock == 4) {
            caFree[u] += cur[b + 3] * dt;
            while (caFree[u] >= 1.0) { caFree[u] -= 1.0; w.step(); }
        }
        if ((w.cells & w.mask()) == 0) { if (seedMode == 1) w.seedRandom(); else w.seedCentre(); }
        w.tickBlock(std::exp(-dt / 0.05f));
        for (int r = 0; r < 16; ++r) wolframRows[u][r].store(w.history[(w.histHead - 1 - r) & 31], std::memory_order_relaxed);
    }
}

void Engine::updateGlobalSources(float dt) {
    src[S_NONE] = 0;
    src[S_CA1_DENSITY] = ca[0].densitySmooth; src[S_CA1_BITS] = ca[0].bits; src[S_CA1_TAP] = ca[0].tapOut; src[S_CA1_BIRTH] = ca[0].birthOut;
    src[S_CA2_DENSITY] = ca[1].densitySmooth; src[S_CA2_BITS] = ca[1].bits; src[S_CA2_TAP] = ca[1].tapOut; src[S_CA2_BIRTH] = ca[1].birthOut;
    src[S_MOD_WHEEL] = wheel; src[S_PITCH_BEND] = bend; src[S_CHAN_AT] = chanAT;
    src[S_MACRO1] = cur[P_MACRO1]; src[S_MACRO2] = cur[P_MACRO2]; src[S_MACRO3] = cur[P_MACRO3]; src[S_MACRO4] = cur[P_MACRO4];
    static const float syncBeats[10] = {0, 16, 8, 4, 2, 1, 0.5f, 0.25f, 2.f / 3.f, 1.f / 3.f};
    for (int k = 0; k < 3; ++k) {
        const int b = P_LFO1_SHAPE + k * (P_LFO2_SHAPE - P_LFO1_SHAPE);
        const int sync = (int)cur[b + 2];
        const float hz = sync > 0 ? (float)(bpm / 60.0) / syncBeats[sync] : cur[b + 1];
        globalLfo[k].tick(hz * dt, (int)cur[b], cur[b + 3], 0.f, dt);
    }
}

void Engine::computeVoice(Voice& v, float dt) {
    // glide
    const float glide = cur[P_GLIDE];
    if (glide > 0.0005f) v.pitch += (v.targetPitch - v.pitch) * (1.f - std::exp(-dt / (glide * 0.3f)));
    else v.pitch = v.targetPitch;
    v.tSinceOn += dt;

    // envelopes (amp is ticked here and ramped across the block)
    auto setEnv = [&](Adsr& e, int d, int a, int de, int s, int r, int c, int loop) {
        e.delay = d >= 0 ? cur[d] : 0; e.a = cur[a]; e.d = cur[de]; e.s = cur[s]; e.r = cur[r]; e.curve = cur[c];
        e.loop = loop >= 0 && cur[loop] > 0.5f;
    };
    setEnv(v.amp, -1, P_ENV_AMP_A, P_ENV_AMP_D, P_ENV_AMP_S, P_ENV_AMP_R, P_ENV_AMP_CURVE, -1);
    setEnv(v.env1, P_ENV1_DELAY, P_ENV1_A, P_ENV1_D, P_ENV1_S, P_ENV1_R, P_ENV1_CURVE, P_ENV1_LOOP);
    setEnv(v.env2, P_ENV2_DELAY, P_ENV2_A, P_ENV2_D, P_ENV2_S, P_ENV2_R, P_ENV2_CURVE, P_ENV2_LOOP);
    v.ampPrev = v.ampNow;
    v.ampNow = v.amp.tick(dt);
    v.env1.tick(dt); v.env2.tick(dt);

    // per-voice sources
    float s[NUM_SOURCES];
    std::memcpy(s, src, sizeof(s));
    s[S_AMP_ENV] = v.ampNow; s[S_ENV1] = v.env1.value; s[S_ENV2] = v.env2.value;
    static const float syncBeats[10] = {0, 16, 8, 4, 2, 1, 0.5f, 0.25f, 2.f / 3.f, 1.f / 3.f};
    for (int k = 0; k < 3; ++k) {
        const int b = P_LFO1_SHAPE + k * (P_LFO2_SHAPE - P_LFO1_SHAPE);
        if ((int)cur[b + 5] == 1) { s[S_LFO1 + k] = globalLfo[k].value; continue; }
        const int sync = (int)cur[b + 2];
        const float hz = sync > 0 ? (float)(bpm / 60.0) / syncBeats[sync] : cur[b + 1];
        s[S_LFO1 + k] = v.lfo[k].tick(hz * dt, (int)cur[b], cur[b + 3], cur[b + 4], dt);
    }
    s[S_VELOCITY] = v.velocity; s[S_KEY] = clampf((v.pitch - 60.f) / 60.f, -1, 1);
    s[S_REL_VEL] = v.relVel; s[S_POLY_AT] = v.polyAT; s[S_NOTE_RANDOM] = v.noteRandom;
    for (int k = 0; k < 3; ++k) {
        v.follow[k] = v.accAbs[k] + 0.9f * (v.follow[k] - v.accAbs[k]);
        s[S_FOLLOW_GOLD + k] = clampf(v.follow[k] * 3.f, 0, 1);
        v.accAbs[k] = 0;
    }

    // matrix
    std::memcpy(v.dest, cur, sizeof(float) * NUM_PARAMS);
    v.dest[D_PITCH] = 0; v.dest[D_PAN] = 0;
    float off[NUM_DESTS]; bool touched[NUM_DESTS];
    std::memset(touched, 0, sizeof(touched));
    for (int i = 0; i < kNumSlots; ++i) {
        const ModSlot& m = slots[i];
        if (m.src <= S_NONE || m.src >= NUM_SOURCES || m.dest < 0 || m.dest >= NUM_DESTS) continue;
        const float amt = cur[P_MM1_AMT + i];
        if (amt == 0.f) continue;
        float x = applyCurve(s[m.src], m.curve);
        if (m.via > S_NONE && m.via < NUM_SOURCES) x *= s[m.via];
        if (!touched[m.dest]) { touched[m.dest] = true; off[m.dest] = 0; }
        off[m.dest] += amt * x;
    }
    for (int d = 0; d < NUM_DESTS; ++d) v.modView[d] = touched[d] ? off[d] : 0.f;
    for (int d = 0; d < NUM_DESTS; ++d) {
        if (!touched[d]) continue;
        if (d == D_PITCH) { v.dest[d] = off[d] * 48.f; continue; }
        if (d == D_PAN) { v.dest[d] = clampf(off[d], -1, 1); continue; }
        const ParamInfo& p = paramInfo(d);
        if (p.kind != Kind::F) continue;
        float val = isExp[d] ? cur[d] * std::exp2(off[d] * modRange[d]) : cur[d] + off[d] * modRange[d];
        v.dest[d] = clampf(val, p.min, p.max);
    }
    const float* P = v.dest;

    // ---- pitch
    const float key = v.pitch;
    const float notePitch = key + bend * cur[P_BEND_RANGE] + P[D_PITCH] + v.driftPitch
                          + cur[P_DRIFT] * 0.08f * v.wander;
    v.wander += 0.02f * (rng.bi() - v.wander * 0.1f);
    v.wander = clampf(v.wander, -1, 1);
    const float f0 = noteToHz(notePitch);
    const float invSr = 1.f / (float)sr;

    // ---- harmonic sieve: the chosen unit's row opens and closes harmonics 1-16
    if (cur[P_CA_SIEVE] > 0.0005f) {
        const WolframUnit& u = ca[(int)cur[P_CA_SIEVE_UNIT] & 1];
        for (int n = 0; n < HarmonicSieve::N; ++n)
            v.sieve.target[n] = (float)((u.cells >> ((u.tap + n) % u.width)) & 1ull);
        if (cur[P_CA_SIEVE_ROOT] > 0.5f) v.sieve.target[0] = 1.f;
        v.sieve.set(f0 * std::exp2(cur[P_CA_SIEVE_OCT]), cur[P_CA_SIEVE_RES], (float)sr);   // octave: match an oscillator set below the note
        v.sieve.glide(1.f - std::exp(-dt / std::max(0.001f, cur[P_CA_SIEVE_GLIDE])));
    }

    // ---- rule tone: the voice's own automaton, its row as waveform or spectrum
    {
        const float aG = clampf(P[P_RT_GOLD], 0.f, 1.f), aL = clampf(P[P_RT_LAPIS], 0.f, 1.f), aC = clampf(P[P_RT_CARN], 0.f, 1.f);
        RuleTone& rt = v.rt;
        if (aG + aL + aC > 0.0005f) {
            rt.rule = (int)cur[P_RT_RULE] & 255; rt.mode = (int)cur[P_RT_MODE]; rt.tilt = P[P_RT_TILT];
            const int w = std::clamp((int)cur[P_RT_WIDTH], 8, 32);
            if (w != rt.width) { rt.width = w; rt.cells &= rt.mask(); if (!rt.cells) rt.cells = 1u << (w / 2); }
            if (rt.sinceBuild > 1e8f) rt.build(f0, (float)sr);
            rt.tick(dt, f0, (float)sr, std::max(1.f, P[P_RT_STEP]), cur[P_RT_MORPH]);
        }
        v.gold.rt = &rt; v.gold.rtAmt = aG;
        v.lapis.rt = &rt; v.lapis.rtAmt = aL;
        v.carn.rt = &rt; v.carn.rtAmt = aC;
    }

    // ---- Gold
    {
        GoldCore& g = v.gold;
        const bool snap = (int)cur[P_GOLD_RATIO_SNAP] == 1;
        for (int i = 0; i < 4; ++i) {
            float ratio = P[P_GOLD_OP1_RATIO + i];
            if (snap) ratio = ratio < 0.75f ? (ratio < 0.375f ? 0.25f : 0.5f) : std::round(ratio);
            g.inc[i] = std::min(0.45f, f0 * ratio * std::exp2(P[P_GOLD_OP1_FINE + i] / 1200.f) * invSr);
            g.level[i] = P[P_GOLD_OP1_LEVEL + i];
            const float tilt = P[P_GOLD_TILT];
            if (i == 0) g.opGain[i] = 1;
            else if (tilt >= 0) g.opGain[i] = std::exp(-v.tSinceOn * tilt * 3.f * i);
            else g.opGain[i] = 1.f - std::exp(-v.tSinceOn * (-tilt) * 3.f * i * 0.5f);
        }
        g.algoIdx = (int)cur[P_GOLD_ALGO] - 1;
        g.index = P[P_GOLD_INDEX] * std::exp2(P[P_GOLD_KEYTRACK] * (key - 60.f) / 24.f) * (1.f + v.driftIdx);
        g.feedback = P[P_GOLD_FEEDBACK];
    }
    // ---- Lapis
    {
        LapisCore& l = v.lapis;
        const int n = std::clamp((int)cur[P_LAPIS_UNISON], 1, LapisCore::kMaxUnison);
        l.unison = n; l.norm = 1.f / std::sqrt((float)n);
        const float p1 = notePitch + 12.f * cur[P_LAPIS_OSC1_OCT] + cur[P_LAPIS_OSC1_SEMI] + P[P_LAPIS_OSC1_FINE] / 100.f;
        const float p2 = notePitch + 12.f * cur[P_LAPIS_OSC2_OCT] + cur[P_LAPIS_OSC2_SEMI] + P[P_LAPIS_OSC2_FINE] / 100.f;
        const float hz1 = noteToHz(p1), hz2 = noteToHz(p2);
        for (int k = 0; k < n; ++k) {
            const float pos = n > 1 ? (2.f * k / (n - 1) - 1.f) : 0.f;
            const float det = std::exp2(P[P_LAPIS_DETUNE] * 0.5f * pos / 12.f);
            l.inc1[k] = std::min(0.45f, hz1 * det * invSr);
            l.inc2[k] = std::min(0.45f, hz2 / det * invSr);
            const float pan = 0.5f + 0.5f * pos * P[P_LAPIS_SPREAD];
            l.panL[k] = std::sqrt(1.f - pan) * 1.4142f; l.panR[k] = std::sqrt(pan) * 1.4142f;
        }
        l.shape1 = P[P_LAPIS_OSC1_SHAPE]; l.shape2 = P[P_LAPIS_OSC2_SHAPE];
        l.pw1 = P[P_LAPIS_OSC1_PW]; l.pw2 = P[P_LAPIS_OSC2_PW];
        l.lvl1 = P[P_LAPIS_OSC1_LEVEL]; l.lvl2 = P[P_LAPIS_OSC2_LEVEL];
        l.sync = cur[P_LAPIS_SYNC] > 0.5f; l.sub = P[P_LAPIS_SUB]; l.noise = P[P_LAPIS_NOISE]; l.noiseColor = P[P_LAPIS_NOISE_COLOR];
        l.fltMode = (int)cur[P_LAPIS_FLT_TYPE];
        l.cutoff = P[P_LAPIS_FLT_CUTOFF] * std::exp2(P[P_LAPIS_FLT_KEYTRACK] * (key - 60.f) / 12.f) * v.driftCut * v.ruleCut;
        l.res = P[P_LAPIS_FLT_RES]; l.drive = P[P_LAPIS_FLT_DRIVE];
        l.updateFilter(1.f);
    }
    // ---- Carnelian
    {
        CarnelianCore& c = v.carn;
        const int source = (int)cur[P_CARN_SOURCE];
        v.useCapture = source == 2;
        v.useSample = source == 1 && !userSample.empty();
        v.tableIdx = std::clamp((int)cur[P_CARN_TABLE] - 1, 0, kNumTables - 1);
        c.position = clampf(P[P_CARN_POSITION] + v.driftPos, 0, 1);
        c.spray = P[P_CARN_SPRAY];
        c.sizeSamples = P[P_CARN_SIZE] * 0.001f * (float)sr;
        c.density = P[P_CARN_DENSITY];
        const float kt = P[P_CARN_KEYTRACK];
        if (v.useCapture) c.baseRate = std::exp2(P[P_CARN_PITCH] / 12.f);
        else {
            const float rootRatio = v.useSample ? userSampleRate / (float)sr : 1.f;
            const float tablePitchOffset = 60.f;  // tables and samples are rooted at middle C
            c.baseRate = rootRatio * std::exp2(((notePitch - tablePitchOffset) * kt + P[P_CARN_PITCH]) / 12.f);
        }
        c.pitchSpread = P[P_CARN_PITCH_SPREAD]; c.reverse = P[P_CARN_REVERSE]; c.scatter = P[P_CARN_SCATTER];
        c.freeze = cur[P_CARN_FREEZE] > 0.5f;
    }
    // ---- triangle
    {
        const float heart = P[P_HEART] * 2.f;
        for (int e = 0; e < 6; ++e) {
            v.edgeAmt[e] = P[P_EDGE_G2L_AMT + e] * heart;
            v.edgeMode[e] = (int)cur[P_EDGE_G2L_MODE + e];
        }
        // edge order: g2l, g2c, l2g, l2c, c2g, c2l ; c2l in Mod mode = audio-rate Lapis cutoff
        v.lapisCutoffAudioMod = v.edgeMode[5] == 1 && v.edgeAmt[5] > 0.f;
        // barycentric mix: Gold (0.5,1), Lapis (0,0), Carnelian (1,0)
        const float x = P[P_MIX_X], y = P[P_MIX_Y];
        float wg = clampf(y, 0, 1), wc = x - 0.5f * wg, wl = 1.f - wg - wc;
        wc = std::max(0.f, wc); wl = std::max(0.f, wl);
        const float sum = wg + wc + wl; if (sum > 0) { wg /= sum; wc /= sum; wl /= sum; }
        // The XY orb (mix_x, mix_y) is the only control of core weights; the old
        // per-core level parameters are kept for ID stability but ignored.
        v.wG = wg * 1.2f; v.wL = wl * 1.2f; v.wC = wc * 1.2f;
        v.tapG = (int)cur[P_GOLD_TAP]; v.tapL = (int)cur[P_LAPIS_TAP]; v.tapC = (int)cur[P_CARN_TAP];
    }
    // ---- voice filter
    {
        const float cut = P[P_VF_CUTOFF] * std::exp2(P[P_VF_KEYTRACK] * (key - 60.f) / 12.f)
                        * std::exp2(P[P_VF_ENV_AMT] * v.env1.value * 7.f)
                        * std::exp2(P[P_VF_VEL_AMT] * (v.velocity - 0.5f) * 4.f) * v.driftCut * v.ruleCut;
        v.vfMode = (int)cur[P_VF_TYPE]; v.vf24 = (int)cur[P_VF_SLOPE] == 1; v.vfLadder = cur[P_VF_LADDER] > 0.5f;
        v.vfBypassLapis = (int)cur[P_VF_ROUTE] == 1;
        v.vfDrive = P[P_VF_DRIVE];
        const float res = P[P_VF_RES];
        for (int st = 0; st < 2; ++st)
            for (int ch = 0; ch < 2; ++ch)
                v.vf[st][ch].set(cut, v.vf24 ? res * (st == 0 ? 0.3f : 1.f) : res, (float)sr);
    }
    // ---- body (keytracked modal resonator; Box keeps fixed formants at low keytrack)
    {
        const int type = (int)cur[P_BODY_TYPE];
        const float bodyKey = 60.f + (notePitch - 60.f) * clampf(P[P_BODY_KEYTRACK], 0, 1) + P[P_BODY_TUNE];
        v.body.set(type, noteToHz(bodyKey), P[P_BODY_DECAY], clampf(P[P_BODY_TONE], 0, 1), clampf(P[P_BODY_MIX], 0, 1), (float)sr);
        v.body.flush();
    }
    // ---- output gain and pan
    v.velGain = lerp(1.f, v.velocity, cur[P_ENV_AMP_VEL]);
    const float pan = 0.5f + 0.5f * clampf(P[D_PAN] + v.rulePan, -1.f, 1.f);
    v.panL = std::sqrt(1.f - pan) * 1.4142f; v.panR = std::sqrt(pan) * 1.4142f;
}

void Engine::controlTick(int n) {
    const float dt = (float)n / (float)sr;
    for (int i = 0; i < NUM_PARAMS; ++i)
        if (paramInfo(i).kind == Kind::F) cur[i] = target[i] + smoothCoef * (cur[i] - target[i]);
    rebuildWindow(cur[P_CARN_WINDOW]);

    // clock
    double b0 = beatPos;
    if (transportFresh && hostPlaying) { b0 = hostPpq; transportFresh = false; }
    else transportFresh = false;
    const double b1 = b0 + (double)n / sr * bpm / 60.0;
    beatPos = b1;

    stepClocks(b0, b1, dt);
    updateGlobalSources(dt);
    arpTick(b0, b1);
    repeatTick((double)n / sr * bpm / 60.0);
    for (auto& v : voices) if (v.active()) computeVoice(v, dt);
}

// ------------------------------------------------------------ audio rate
void Engine::renderVoice(Voice& v, float* L, float* R, int n) {
    GrainSource table;
    if (v.useSample) { table.data = userSample.data(); table.length = (int)userSample.size(); }
    else { table.data = tables.data() + (size_t)v.tableIdx * tableLen; table.length = tableLen; }

    const float* a = v.edgeAmt; const int* m = v.edgeMode;
    const float sieveMix = cur[P_CA_SIEVE];
    const float ampStep = (v.ampNow - v.ampPrev) / (float)n;
    float ampv = v.ampPrev;
    for (int i = 0; i < n; ++i) {
        // edges read last sample's outputs
        const float gs = edgeClip(v.gPrev * 1.5f), ls = edgeClip(v.lPrev * 1.5f), cs = edgeClip(v.cPrev * 1.5f);
        float gFeed = 0, gIdx = 0, gRingA = 0, gRingS = 0;
        float lFeed = 0, lPm = 0, lCut = 0, lRingA = 0, lRingS = 0;
        float cFeed = 0, cPitch = 0, cPos = 0, cRingA = 0, cRingS = 0;
        auto edge = [&](int e, float sig, float& feed, float& mod, float& ringA, float& ringS) {
            if (a[e] <= 0.f) return;
            const float x = sig * a[e];
            if (m[e] == 0) feed += x; else if (m[e] == 1) mod += x; else { ringA += a[e]; ringS += x; }
        };
        edge(0, gs, lFeed, lPm, lRingA, lRingS);     // Gold to Lapis
        edge(1, gs, cFeed, cPitch, cRingA, cRingS);  // Gold to Carnelian
        edge(2, ls, gFeed, gIdx, gRingA, gRingS);    // Lapis to Gold
        edge(3, ls, cFeed, cPos, cRingA, cRingS);    // Lapis to Carnelian
        edge(4, cs, gFeed, gIdx, gRingA, gRingS);    // Carnelian to Gold
        edge(5, cs, lFeed, lCut, lRingA, lRingS);    // Carnelian to Lapis

        const float gPre = v.gold.process(gFeed, gIdx);
        if (v.lapisCutoffAudioMod) v.lapis.updateFilter(std::exp2(clampf(lCut, -1.f, 1.f) * 3.f));
        float lL, lR; v.lapis.process(lPm, lFeed, lL, lR);
        float cL, cR; v.carn.process(table, v.useCapture, cFeed, cPitch, cPos * 0.25f, cL, cR);

        const float gRing = 1.f - std::min(1.f, gRingA) + gRingS;
        const float lRing = 1.f - std::min(1.f, lRingA) + lRingS;
        const float cRing = 1.f - std::min(1.f, cRingA) + cRingS;
        const float gPost = gPre * gRing;
        const float lPostL = lL * lRing, lPostR = lR * lRing;
        const float cPostL = cL * cRing, cPostR = cR * cRing;
        v.gPrev = gPost; v.lPrev = 0.5f * (lPostL + lPostR); v.cPrev = 0.5f * (cPostL + cPostR);
        v.accAbs[0] += std::fabs(gPost) / n; v.accAbs[1] += std::fabs(v.lPrev) / n; v.accAbs[2] += std::fabs(v.cPrev) / n;

        const float g = v.tapG ? gPost : gPre;
        const float l0 = v.tapL ? lPostL : lL, l1 = v.tapL ? lPostR : lR;
        const float c0 = v.tapC ? cPostL : cL, c1 = v.tapC ? cPostR : cR;
        float xl, xr, bl = 0, br = 0;
        if (v.vfBypassLapis) { xl = v.wG * g + v.wC * c0; xr = v.wG * g + v.wC * c1; bl = v.wL * l0; br = v.wL * l1; }
        else { xl = v.wG * g + v.wL * l0 + v.wC * c0; xr = v.wG * g + v.wL * l1 + v.wC * c1; }

        // voice filter
        if (v.vfDrive > 0) { const float dg = 1.f + v.vfDrive * 6.f; xl = fastTanh(xl * dg) / std::sqrt(dg); xr = fastTanh(xr * dg) / std::sqrt(dg); }
        if (v.vfLadder) { xl = fastTanh(xl * 1.3f); xr = fastTanh(xr * 1.3f); }
        xl = v.vf[0][0].process(xl, v.vfMode); xr = v.vf[0][1].process(xr, v.vfMode);
        if (v.vf24) {
            if (v.vfLadder) { xl = fastTanh(xl * 1.2f); xr = fastTanh(xr * 1.2f); }
            xl = v.vf[1][0].process(xl, v.vfMode); xr = v.vf[1][1].process(xr, v.vfMode);
        }
        if (sieveMix > 0.0005f) v.sieve.process(xl, xr, sieveMix);
        v.body.process(xl, xr);
        xl += bl; xr += br;

        ampv += ampStep;
        float gain = ampv * v.velGain;
        if (v.stealing) { v.stealGain -= 1.f / (0.003f * (float)sr); if (v.stealGain < 0) v.stealGain = 0; gain *= v.stealGain; }
        L[i] += xl * gain * v.panL;
        R[i] += xr * gain * v.panR;
    }
    if (v.stealing && v.stealGain <= 0.f) {
        v.stealing = false; v.stealGain = 1.f;
        const int pn = v.pendingNote; v.pendingNote = -1;
        v.note = -1; v.amp.kill(); v.env1.kill(); v.env2.kill(); v.ampNow = v.ampPrev = 0;
        if (pn >= 0) { hitCut = v.pendingCut; hitPan = v.pendingPan; startVoice(v, pn, v.pendingVel, true); hitCut = 1; hitPan = 0; }
    } else if (!v.amp.active() && !v.gateOn) {
        v.note = -1;
    }
}

void Engine::runFx(float* L, float* R, int n) {
    // update effect settings once per block
    forge.drive = cur[P_FORGE_DRIVE]; forge.fold = cur[P_FORGE_FOLD]; forge.tone = cur[P_FORGE_TONE]; forge.mix = cur[P_FORGE_MIX];
    choir.rate = cur[P_CHOIR_RATE]; choir.depth = cur[P_CHOIR_DEPTH]; choir.voices = (int)cur[P_CHOIR_VOICES];
    choir.width = cur[P_CHOIR_WIDTH]; choir.mix = cur[P_CHOIR_MIX];
    static const float echoBeats[7] = {0, 1.f, 0.5f, 0.75f, 0.25f, 1.5f, 1.f / 3.f};
    const int es = (int)cur[P_ECHO_SYNC];
    const float echoSec = es > 0 ? echoBeats[es] * 60.f / (float)bpm : cur[P_ECHO_TIME];
    echo.timeSamples = clampf(echoSec, 0.01f, 2.5f) * (float)sr;
    echo.fb = cur[P_ECHO_FB]; echo.pingpong = cur[P_ECHO_PINGPONG] > 0.5f; echo.damp = cur[P_ECHO_DAMP]; echo.mix = cur[P_ECHO_MIX];
    const int eg = (int)cur[P_ECHO_CA_GATE];
    float gateTarget = eg == 0 ? 1.f : ca[eg - 1].tapOut;
    // echo throw from the rule lanes: flagged hits are sent to the echo, the rest less
    // (or not at all at full amount); a throw opens the echo even when it is off
    const float throwMax = std::max(cur[P_ARP_ON] > 0.5f ? cur[P_ARP_R_ECHO] : 0.f, cur[P_RPT_ON] > 0.5f ? cur[P_RPT_R_ECHO] : 0.f);
    const bool echoOn = cur[P_ECHO_ON] > 0.5f;
    if (throwMax > 0 && !echoOn) echo.mix = std::max(echo.mix, 0.35f);
    hall.size = cur[P_HALL_SIZE]; hall.decay = cur[P_HALL_DECAY]; hall.damp = cur[P_HALL_DAMP];
    hall.shim = cur[P_HALL_SHIMMER]; hall.predelay = cur[P_HALL_PREDELAY]; hall.mix = cur[P_HALL_MIX];
    tilt.tilt = cur[P_TILT_TILT]; tilt.lowcut = cur[P_TILT_LOWCUT]; tilt.highcut = cur[P_TILT_HIGHCUT]; tilt.update();
    seal.ceiling = dbToGain(cur[P_SEAL_CEILING]); seal.release = cur[P_SEAL_RELEASE];

    int order[6]; decodeOrder((int)cur[P_FX_ORDER], order);
    const bool on[6] = {cur[P_FORGE_ON] > 0.5f, cur[P_CHOIR_ON] > 0.5f, echoOn || throwMax > 0,
                        cur[P_HALL_ON] > 0.5f, cur[P_TILT_ON] > 0.5f, cur[P_SEAL_ON] > 0.5f};
    for (int i = 0; i < n; ++i) {
        float l = L[i], r = R[i];
        float send = gateTarget;
        if (throwMax > 0) {
            const float t = throwEnv / throwMax;   // 1 on a flagged hit, then fades
            send *= (echoOn ? 1.f - throwMax : 0.f) + throwMax * 1.6f * t;
            throwEnv *= throwCoef;
        }
        echo.gate += 0.01f * (send - echo.gate);
        for (int k = 0; k < 6; ++k) {
            const int fx = order[k];
            if (!on[fx]) continue;
            switch (fx) {
                case 0: forge.process(l, r); break;
                case 1: choir.process(l, r); break;
                case 2: echo.process(l, r); break;
                case 3: hall.process(l, r); break;
                case 4: tilt.process(l, r); break;
                default: seal.process(l, r); break;
            }
        }
        L[i] = l; R[i] = r;
    }
}

void Engine::process(float* outL, float* outR, int numSamples) {
    int done = 0;
    float orb[3] = {};
    while (done < numSamples) {
        const int n = std::min(kControlBlock, numSamples - done);
        controlTick(n);
        float* L = outL + done; float* R = outR + done;
        std::fill(L, L + n, 0.f); std::fill(R, R + n, 0.f);
        for (auto& v : voices) {
            if (!v.active()) continue;
            renderVoice(v, L, R, n);
            for (int k = 0; k < 3; ++k) orb[k] = std::max(orb[k], v.follow[k]);
        }
        const float master = dbToGain(cur[P_MASTER_GAIN]) * 0.35f;
        for (int i = 0; i < n; ++i) { L[i] *= master; R[i] *= master; }
        // cell gate: the chosen unit's tap cell opens and closes the output. Stereo is
        // automatic: the right side leans halfway toward the next cell, so the chop
        // moves across the field whenever neighbouring cells differ. Filter also
        // closes a low-pass on dead cells.
        const float gd = cur[P_CA_GATE], gf = cur[P_CA_GATE_FILTER];
        if (gd > 0.0005f || gf > 0.0005f) {
            const WolframUnit& u = ca[(int)cur[P_CA_GATE_UNIT] & 1];
            const float cl = (float)((u.cells >> (u.tap % u.width)) & 1ull);
            const float cn = (float)((u.cells >> ((u.tap + 1) % u.width)) & 1ull);
            const float cr = cl + 0.5f * (cn - cl);
            const float sh = cur[P_CA_GATE_SHAPE];
            const float c = 1.f - std::exp(-1.f / ((0.0007f + sh * sh * 0.12f) * (float)sr));
            for (int i = 0; i < n; ++i) {
                cellGateL += c * (cl - cellGateL); cellGateR += c * (cr - cellGateR);
                float l = L[i], r = R[i];
                if (gf > 0.0005f) {
                    if ((i & 15) == 0) {
                        gateFiltL.set(18000.f * std::exp2(-8.f * gf * (1.f - cellGateL)), 0.35f * gf, (float)sr);
                        gateFiltR.set(18000.f * std::exp2(-8.f * gf * (1.f - cellGateR)), 0.35f * gf, (float)sr);
                    }
                    l = gateFiltL.process(l, 0); r = gateFiltR.process(r, 0);
                }
                L[i] = l * (1.f - gd * (1.f - cellGateL)); R[i] = r * (1.f - gd * (1.f - cellGateR));
            }
        } else { cellGateL = cellGateR = 1.f; gateFiltL.reset(); gateFiltR.reset(); }
        runFx(L, R, n);
        done += n;
    }
    for (int k = 0; k < 3; ++k) orbLevel[k].store(clampf(orb[k] * 3.f, 0, 1), std::memory_order_relaxed);
    float pk = 0;
    for (int i = 0; i < numSamples; ++i) pk = std::max(pk, std::max(std::fabs(outL[i]), std::fabs(outR[i])));
    outputPeak.store(std::max(pk, outputPeak.load(std::memory_order_relaxed) * 0.9f), std::memory_order_relaxed);
    // grain cloud and modulation snapshot from the newest active voice
    const Voice* newest = nullptr;
    for (auto& v : voices) if (v.active() && (!newest || v.age > newest->age)) newest = &v;
    for (int d = 0; d < NUM_DESTS; ++d) modView[d].store(newest ? newest->modView[d] : 0.f, std::memory_order_relaxed);
    if (newest) {
        for (int i = 0; i < 16; ++i) toneRows[i].store(newest->rt.rows[i], std::memory_order_relaxed);
        for (int i = 0; i < 64; ++i) toneWave[i].store(newest->rt.read(i / 64.f), std::memory_order_relaxed);
        toneWidth.store(newest->rt.width, std::memory_order_relaxed);
    }
    for (int i = 0; i < kGrainView; ++i) {
        float gx = -1.f, gy = 0.f, gp = 0.5f;
        if (newest) {
            const auto& g = newest->carn.grains[(size_t)i];
            if (g.active) {
                const int len = newest->useCapture ? (int)newest->carn.capture.size()
                              : newest->useSample ? (int)userSample.size() : tableLen;
                double p = g.pos; if (newest->useCapture) { p = (double)newest->carn.capWrite - p; p = len - p; }
                gx = len > 0 ? clampf((float)(p / len), 0.f, 1.f) : 0.f;
                const float x = (float)g.age / (float)std::max(1, g.len);
                gy = std::sin(kPi * x);
                gp = g.gr * g.gr / std::max(1e-6f, g.gl * g.gl + g.gr * g.gr);
            }
        }
        grainX[i].store(gx, std::memory_order_relaxed); grainY[i].store(gy, std::memory_order_relaxed); grainPan[i].store(gp, std::memory_order_relaxed);
    }
    arpStepView.store(cur[P_ARP_ON] > 0.5f && heldCount > 0 ? (int)(arpStep & 15) : -1, std::memory_order_relaxed);
}

} // namespace kz
