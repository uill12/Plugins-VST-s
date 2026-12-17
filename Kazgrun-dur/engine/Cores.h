// The three sound cores of Kazgrun-dur: Gold (FM), Lapis (subtractive),
// Carnelian (granular). Each core runs per voice, one sample at a time, and
// exposes the inputs the triangle edges write into.
#pragma once
#include "Dsp.h"
#include "RuleTone.h"
#include <vector>
#include <array>

namespace kz {

// ---------------------------------------------------------------- Gold (FM)
struct GoldCore {
    // modMask[i] bit j set = operator j modulates operator i. carMask = carriers.
    struct Algo { uint8_t modMask[4]; uint8_t carMask; };
    static const Algo& algo(int a) {
        static const Algo t[8] = {
            {{0b0010, 0b0100, 0b1000, 0}, 0b0001},  // 1: 4>3>2>1
            {{0b0010, 0b1100, 0, 0},      0b0001},  // 2: (3+4)>2>1
            {{0b0110, 0, 0b1000, 0},      0b0001},  // 3: 4>3>1, 2>1
            {{0b0010, 0, 0b1000, 0},      0b0101},  // 4: 2>1, 4>3 (two pairs)
            {{0b1000, 0b1000, 0b1000, 0}, 0b0111},  // 5: 4 > 1,2,3
            {{0, 0b0100, 0b1000, 0},      0b0011},  // 6: 4>3>2, 1 free
            {{0b0010, 0, 0, 0},           0b1101},  // 7: 2>1, 3 and 4 free
            {{0, 0, 0, 0},                0b1111},  // 8: all parallel
        };
        return t[std::clamp(a, 0, 7)];
    }

    float ph[4] = {}, out[4] = {}, fb1 = 0, fb2 = 0;
    // set per control block
    float inc[4] = {}, level[4] = {}, opGain[4] = {1, 1, 1, 1};
    float index = 0.4f, feedback = 0;
    int algoIdx = 0;
    const RuleTone* rt = nullptr; float rtAmt = 0;   // rule tone replaces the sine

    void reset(float startPhase) { for (auto& p : ph) p = startPhase; for (auto& o : out) o = 0; fb1 = fb2 = 0; }

    // feedIn: phase offset into op 1 (cycles); indexMod: audio-rate index mod.
    float process(float feedIn, float indexMod) {
        const Algo& a = algo(algoIdx);
        const float idx = index * clampf(1.f + indexMod * 2.f, 0.f, 4.f);
        const float depth = idx * 1.5f;  // phase deviation in cycles at full level
        float carriers = 0;
        int nCar = 0;
        for (int i = 3; i >= 0; --i) {
            float pm = 0;
            const uint8_t m = a.modMask[i];
            for (int j = 0; j < 4; ++j)
                if (m & (1 << j)) pm += out[j] * depth;
            if (i == 3) pm += feedback * 0.4f * (fb1 + fb2);
            if (i == 0) pm += feedIn * 0.5f;
            float s = sinCycles(ph[i] + pm);
            if (rtAmt > 0.f) {   // modulators take the rule wave fully, carriers lightly (unless all are carriers)
                const float amt = (a.carMask & (1 << i)) && a.carMask != 0b1111 ? rtAmt * 0.35f : rtAmt;
                s += amt * (rt->read(ph[i] + pm) - s);
            }
            out[i] = s * level[i] * opGain[i];
            if (i == 3) { fb2 = fb1; fb1 = s; }
            ph[i] += inc[i];
            ph[i] -= std::floor(ph[i]);
            if (a.carMask & (1 << i)) { carriers += out[i]; ++nCar; }
        }
        return nCar ? carriers / std::sqrt((float)nCar) : 0.f;
    }
};

// -------------------------------------------------------- Lapis (subtractive)
struct LapisCore {
    static constexpr int kMaxUnison = 7;
    float ph1[kMaxUnison] = {}, ph2[kMaxUnison] = {};
    float subPh = 0;
    float inc1[kMaxUnison] = {}, inc2[kMaxUnison] = {};
    float panL[kMaxUnison] = {}, panR[kMaxUnison] = {};
    int unison = 1;
    float shape1 = 2, shape2 = 2, pw1 = 0.5f, pw2 = 0.5f;
    float lvl1 = 0.8f, lvl2 = 0.5f, sub = 0, noise = 0, noiseColor = 0;
    bool sync = false;
    float norm = 1;
    const RuleTone* rt = nullptr; float rtAmt = 0;   // rule tone blended into oscillator 1
    // filter
    Svf fL, fR;
    int fltMode = 0;
    float cutoff = 4000, res = 0.2f, drive = 0, sr = 48000;
    float pinkState = 0;
    Rng rng;

    void reset(Rng& r) {
        for (int k = 0; k < kMaxUnison; ++k) { ph1[k] = r.uni(); ph2[k] = r.uni(); }
        subPh = 0; fL.reset(); fR.reset(); pinkState = 0; rng.seed(r.next());
    }

    static float wave(float ph, float dt, float shape, float pw) {
        // shape 0 sine, 1 triangle, 2 saw, 3 square (pw), 4 narrow pulse
        auto saw = [&] { return 2.f * ph - 1.f - polyBlep(ph, dt); };
        auto pulse = [&](float w) {
            float v = ph < w ? 1.f : -1.f;
            v += polyBlep(ph, dt);
            float t2 = ph - w; if (t2 < 0) t2 += 1.f;
            v -= polyBlep(t2, dt);
            return v;
        };
        if (shape < 1.f) {
            const float s = sinCycles(ph);
            const float tri = 1.f - 4.f * std::fabs(ph - 0.5f);
            return lerp(s, tri, shape);
        }
        if (shape < 2.f) {
            const float tri = 1.f - 4.f * std::fabs(ph - 0.5f);
            return lerp(tri, saw(), shape - 1.f);
        }
        if (shape < 3.f) return lerp(saw(), pulse(pw), shape - 2.f);
        return pulse(lerp(pw, 0.04f, shape - 3.f));
    }

    void updateFilter(float cutoffMul) { fL.set(cutoff * cutoffMul, res, sr); fR.set(cutoff * cutoffMul, res, sr); }

    // pmIn: phase modulation (cycles); feedIn: audio added before the filter.
    void process(float pmIn, float feedIn, float& outL, float& outR) {
        float l = 0, r = 0;
        for (int k = 0; k < unison; ++k) {
            const float dt1 = inc1[k], dt2 = inc2[k];
            float p1 = ph1[k] + pmIn * 0.5f; p1 -= std::floor(p1);
            float p2 = ph2[k] + pmIn * 0.5f; p2 -= std::floor(p2);
            float w1 = wave(p1, dt1, shape1, pw1);
            if (rtAmt > 0.f) w1 += rtAmt * (rt->read(p1) - w1);
            const float o = w1 * lvl1 + wave(p2, dt2, shape2, pw2) * lvl2;
            l += o * panL[k]; r += o * panR[k];
            ph1[k] += dt1;
            if (ph1[k] >= 1.f) { ph1[k] -= 1.f; if (sync) ph2[k] = ph1[k] * (dt2 / dt1); }
            ph2[k] += dt2; ph2[k] -= std::floor(ph2[k]);
        }
        l *= norm; r *= norm;
        if (sub > 0) {
            const float sq = (subPh < 0.5f ? 1.f : -1.f) * sub * 0.7f;
            l += sq; r += sq;
        }
        subPh += inc1[0] * 0.5f; subPh -= std::floor(subPh);
        if (noise > 0) {
            const float w = rng.bi();
            pinkState = 0.97f * pinkState + 0.03f * w * 4.f;
            const float n = lerp(w, pinkState, noiseColor) * noise * 0.5f;
            l += n; r += n;
        }
        l += feedIn; r += feedIn;
        if (drive > 0) {
            const float g = 1.f + drive * 8.f, comp = 1.f / (1.f + drive * 2.f);
            l = fastTanh(l * g) * comp * 1.6f; r = fastTanh(r * g) * comp * 1.6f;
        }
        outL = fL.process(l, fltMode);
        outR = fR.process(r, fltMode);
    }
};

// ---------------------------------------------------- Carnelian (granular)
struct GrainSource {
    const float* data = nullptr;
    int length = 0;
    bool ring = false;   // capture ring buffer: read relative to write head
    int writePos = 0;
};

struct CarnelianCore {
    static constexpr int kMaxGrains = 32;
    struct Grain {
        bool active = false;
        double pos = 0;        // read position in source samples
        float rate = 1;        // playback increment
        int age = 0, len = 1;
        float gl = 1, gr = 1;  // pan gains
        float fade = 1, fadeStep = 0;
    };
    std::array<Grain, kMaxGrains> grains;
    std::vector<float> capture;   // per-voice capture ring buffer
    int capWrite = 0;
    float spawnAcc = 0, spawnTarget = 1;
    Rng rng;
    const float* window = nullptr;  // shared window table, kWin+1 entries
    static constexpr int kWin = 512;

    // set per control block
    float position = 0.3f, spray = 0.1f, sizeSamples = 3840, density = 30;
    float baseRate = 1, pitchSpread = 0, reverse = 0, scatter = 0.5f, sr = 48000;
    bool freeze = false;
    const RuleTone* rt = nullptr; float rtAmt = 0;   // grains placed on the row's live cells
    int rtGrain = 0;

    void allocate(int samples) { capture.assign((size_t)std::max(samples, 1024), 0.f); capWrite = 0; }
    void reset(Rng& r) {
        for (auto& g : grains) g.active = false;
        std::fill(capture.begin(), capture.end(), 0.f);
        capWrite = 0; spawnAcc = 1.f; spawnTarget = 1.f; rng.seed(r.next());
    }

    static float readLinear(const float* d, int len, double pos, bool wrap) {
        if (wrap) {
            while (pos < 0) pos += len;
            while (pos >= len) pos -= len;
        } else if (pos < 0 || pos >= len - 1) return 0.f;
        const int i0 = (int)pos;
        const int i1 = (i0 + 1 >= len) ? (wrap ? 0 : i0) : i0 + 1;
        const float f = (float)(pos - i0);
        return d[i0] + (d[i1] - d[i0]) * f;
    }

    void spawn(const GrainSource& src, float posMod) {
        int slot = -1, oldest = 0, oldestAge = -1;
        for (int i = 0; i < kMaxGrains; ++i) {
            if (!grains[i].active) { slot = i; break; }
            if (grains[i].age > oldestAge && grains[i].fadeStep == 0) { oldestAge = grains[i].age; oldest = i; }
        }
        if (slot < 0) {  // cap hit: fade the oldest grain out quickly, skip this one
            grains[oldest].fadeStep = 1.f / 64.f;
            return;
        }
        Grain& g = grains[slot];
        const float semis = pitchSpread * rng.bi();
        float rate = baseRate * std::exp2(semis / 12.f);
        if (rng.uni() < reverse) rate = -rate;
        const int len = std::max(16, (int)sizeSamples);
        const float span = len * std::fabs(rate);
        float p = clampf(position + posMod + spray * rng.bi() * 0.5f, 0.f, 1.f);
        if (rtAmt > 0.f) p = clampf(lerp(p, rt->cellPosition(rtGrain++), rtAmt) + spray * rng.bi() * 0.05f, 0.f, 1.f);
        if (src.ring) {
            // read behind the write head so the grain never overtakes it
            const float maxBack = (float)src.length - span - 64.f;
            const float back = span + 32.f + p * std::max(0.f, maxBack - span);
            g.pos = (double)src.writePos - back;
            if (rate < 0) g.pos += span;
        } else {
            const float usable = std::max(0.f, (float)src.length - span - 2.f);
            g.pos = p * usable;
            if (rate < 0) g.pos += span;
        }
        g.rate = rate; g.age = 0; g.len = len; g.active = true; g.fade = 1; g.fadeStep = 0;
        const float pan = 0.5f + 0.5f * scatter * rng.bi();
        g.gl = std::sqrt(1.f - pan) * 1.4142f * 0.7071f;
        g.gr = std::sqrt(pan) * 1.4142f * 0.7071f;
    }

    // feedIn: audio written into the capture buffer.
    // pitchMod: audio-rate grain pitch modulation. posMod: position offset for new grains.
    void process(const GrainSource& tableSrc, bool useCapture, float feedIn, float pitchMod,
                 float posMod, float& outL, float& outR) {
        if (!freeze && !capture.empty()) {
            capture[(size_t)capWrite] = feedIn;
            if (++capWrite >= (int)capture.size()) capWrite = 0;
        }
        GrainSource src = tableSrc;
        if (useCapture) { src.data = capture.data(); src.length = (int)capture.size(); src.ring = true; src.writePos = capWrite; }
        if (!src.data || src.length < 64) { outL = outR = 0; return; }

        spawnAcc += density / sr;
        if (spawnAcc >= spawnTarget) {
            spawnAcc -= spawnTarget;
            spawnTarget = 1.f + 0.6f * spray * rng.bi();
            spawn(src, posMod);
        }
        const float fm = pitchMod != 0.f ? std::exp2(pitchMod) : 1.f;
        float l = 0, r = 0;
        for (auto& g : grains) {
            if (!g.active) continue;
            const float x = (float)g.age / (float)g.len;
            const float wpos = x * kWin;
            const int wi = (int)wpos;
            const float w = window[wi] + (window[wi + 1] - window[wi]) * (wpos - wi);
            const float s = readLinear(src.data, src.length, g.pos, src.ring) * w * g.fade;
            l += s * g.gl; r += s * g.gr;
            g.pos += g.rate * fm;
            if (g.fadeStep > 0) { g.fade -= g.fadeStep; if (g.fade <= 0) g.active = false; }
            if (++g.age >= g.len) g.active = false;
        }
        // density-aware gain so sparse and dense clouds sit at similar loudness
        const float overlap = std::max(1.f, density * sizeSamples / sr);
        const float gain = 1.f / std::sqrt(overlap);
        outL = l * gain; outR = r * gain;
    }
};

} // namespace kz
