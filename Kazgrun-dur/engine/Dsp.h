// Small DSP building blocks shared by the cores. Header-only, no allocation.
#pragma once
#include <cmath>
#include <cstdint>
#include <algorithm>

namespace kz {

constexpr float kPi = 3.14159265358979f;
constexpr float kTwoPi = 6.28318530717959f;

inline float clampf(float x, float a, float b) { return std::min(b, std::max(a, x)); }
inline float lerp(float a, float b, float t) { return a + (b - a) * t; }
inline float noteToHz(float note) { return 440.f * std::exp2((note - 69.f) / 12.f); }
inline float dbToGain(float db) { return std::pow(10.f, db / 20.f); }

// Cheap tanh, accurate enough for saturation (max error about 2% near |x|=3).
inline float fastTanh(float x) {
    x = clampf(x, -4.5f, 4.5f);
    const float x2 = x * x;
    return x * (27.f + x2) / (27.f + 9.f * x2);
}

// Soft clip used on every triangle edge so feedback loops stay bounded.
inline float edgeClip(float x) { return fastTanh(x); }

// Fast sine for a phase in cycles (any real value). Parabolic approximation
// refined once: about 0.1% error, plenty for FM operators.
inline float sinCycles(float ph) {
    ph -= std::floor(ph);
    float x = ph * 2.f - 1.f;            // -1..1, sin(pi*x) negated
    float y = 4.f * x * (1.f - std::fabs(x));
    y = 0.225f * (y * std::fabs(y) - y) + y;
    return -y;
}

struct Rng {
    uint32_t s = 0x9E3779B9u;
    void seed(uint32_t v) { s = v ? v : 0x9E3779B9u; }
    uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    float uni() { return (next() >> 8) * (1.f / 16777216.f); }   // 0..1
    float bi() { return uni() * 2.f - 1.f; }                      // -1..1
};

// PolyBLEP residual for band-limited discontinuities.
inline float polyBlep(float t, float dt) {
    if (t < dt) { t /= dt; return t + t - t * t - 1.f; }
    if (t > 1.f - dt) { t = (t - 1.f) / dt; return t * t + t + t + 1.f; }
    return 0.f;
}

// Harmonic sieve: 16 band-pass filters on the harmonics of the note. Each band's
// gain follows one cell of a Wolfram row, so the automaton decides which partials sound.
struct HarmonicSieve {
    static constexpr int N = 16;
    float a1[N] = {}, a2[N] = {}, a3[N] = {}, k = 0.1f;
    float gain[N] = {}, target[N] = {};
    float ic1[N][2] = {}, ic2[N][2] = {};
    int active = 0;
    void reset() { for (int n = 0; n < N; ++n) { ic1[n][0] = ic1[n][1] = ic2[n][0] = ic2[n][1] = 0; gain[n] = target[n]; } }
    void set(float f0, float res01, float sr) {
        const float q = 3.f + 40.f * res01 * res01;
        k = 1.f / q;
        active = 0;
        for (int n = 0; n < N; ++n) {
            const float fc = f0 * (float)(n + 1);
            if (fc > sr * 0.45f) break;
            const float g = std::tan(3.14159265f * std::max(fc, 10.f) / sr);
            a1[n] = 1.f / (1.f + g * (g + k)); a2[n] = g * a1[n]; a3[n] = g * a2[n];
            active = n + 1;
        }
    }
    void glide(float coef) { for (int n = 0; n < N; ++n) gain[n] += coef * (target[n] - gain[n]); }
    void process(float& l, float& r, float mix) {
        float sl = 0, sr_ = 0;
        for (int n = 0; n < active; ++n) {
            float* c1 = ic1[n]; float* c2 = ic2[n];
            const float x[2] = { l, r };
            float y[2];
            for (int ch = 0; ch < 2; ++ch) {
                const float v3 = x[ch] - c2[ch];
                const float v1 = a1[n] * c1[ch] + a2[n] * v3;
                const float v2 = c2[ch] + a2[n] * c1[ch] + a3[n] * v3;
                c1[ch] = 2.f * v1 - c1[ch]; c2[ch] = 2.f * v2 - c2[ch];
                y[ch] = v1;
            }
            if (gain[n] < 1e-4f) continue;
            sl += gain[n] * y[0]; sr_ += gain[n] * y[1];
        }
        // k * v1 is unity gain at each band centre; a little make-up for the narrow bands
        const float mk = k * 1.4f;
        l += mix * (sl * mk - l); r += mix * (sr_ * mk - r);
    }
};

// Topology-preserving-transform state variable filter (Zavalishin).
struct Svf {
    float ic1 = 0, ic2 = 0;
    float g = 0, k = 1, a1 = 0, a2 = 0, a3 = 0;
    void reset() { ic1 = ic2 = 0; }
    void set(float cutoffHz, float res01, float sr) {
        cutoffHz = clampf(cutoffHz, 10.f, sr * 0.45f);
        g = std::tan(kPi * cutoffHz / sr);
        k = 2.f - 1.96f * clampf(res01, 0.f, 1.f);   // res 1 -> near self-oscillation
        a1 = 1.f / (1.f + g * (g + k));
        a2 = g * a1;
        a3 = g * a2;
    }
    // mode 0 LP, 1 BP, 2 HP, 3 notch
    float process(float v0, int mode) {
        const float v3 = v0 - ic2;
        const float v1 = a1 * ic1 + a2 * v3;
        const float v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.f * v1 - ic1;
        ic2 = 2.f * v2 - ic2;
        switch (mode) {
            case 0: return v2;
            case 1: return v1;
            case 2: return v0 - k * v1 - v2;
            default: return v0 - k * v1;
        }
    }
};

// ADSR with an optional delay stage, loop mode and curve.
// curve -1..1: negative = snappier (exponential), positive = slower start.
struct Adsr {
    enum Stage { Idle, Delay, Attack, Decay, Sustain, Release };
    Stage stage = Idle;
    float value = 0, lin = 0;  // lin = position within current stage 0..1
    float startLevel = 0;
    float delay = 0, a = 0.005f, d = 0.3f, s = 0.8f, r = 0.4f, curve = 0;
    bool loop = false;

    void gate(bool on) {
        if (on) { startLevel = value; lin = 0; stage = delay > 0 ? Delay : Attack; }
        else if (stage != Idle) { startLevel = value; lin = 0; stage = Release; }
    }
    void kill() { stage = Idle; value = 0; }
    bool active() const { return stage != Idle; }

    static float shape(float x, float c) {
        if (c > 0) return std::pow(x, 1.f + c * 3.f);
        if (c < 0) return 1.f - std::pow(1.f - x, 1.f - c * 3.f);
        return x;
    }
    // advance by dt seconds and return value
    float tick(float dt) {
        auto adv = [&](float len) { lin += len > 1e-5f ? dt / len : 1.f; return lin >= 1.f; };
        switch (stage) {
            case Idle: value = 0; break;
            case Delay: if (adv(delay)) { lin = 0; stage = Attack; } break;
            case Attack:
                if (adv(a)) { value = 1; lin = 0; stage = Decay; }
                else value = lerp(startLevel, 1.f, shape(lin, curve));
                break;
            case Decay:
                if (adv(d)) {
                    value = s; lin = 0;
                    if (loop) { startLevel = s; stage = Attack; } else stage = Sustain;
                } else value = lerp(1.f, s, 1.f - shape(1.f - lin, -std::fabs(curve) - 0.4f));
                break;
            case Sustain: value = s; break;
            case Release:
                if (adv(r)) { value = 0; stage = Idle; }
                else value = startLevel * shape(1.f - lin, std::fabs(curve) + 0.4f);
                break;
        }
        return value;
    }
};

// One-pole smoother / follower.
struct OnePole {
    float y = 0, c = 0;
    void setTime(float seconds, float rate) { c = seconds > 0 ? std::exp(-1.f / (seconds * rate)) : 0.f; }
    float process(float x) { y = x + c * (y - x); return y; }
};

} // namespace kz
