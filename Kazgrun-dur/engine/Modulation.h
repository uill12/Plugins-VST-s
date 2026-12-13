// Modulation sources, matrix slots and LFOs.
#pragma once
#include "Dsp.h"

namespace kz {

enum ModSource : int {
    S_NONE = 0,
    S_AMP_ENV, S_ENV1, S_ENV2,
    S_LFO1, S_LFO2, S_LFO3,
    S_CA1_DENSITY, S_CA1_BITS, S_CA1_TAP, S_CA1_BIRTH,
    S_CA2_DENSITY, S_CA2_BITS, S_CA2_TAP, S_CA2_BIRTH,
    S_VELOCITY, S_KEY, S_REL_VEL, S_POLY_AT, S_NOTE_RANDOM,
    S_MOD_WHEEL, S_PITCH_BEND, S_CHAN_AT,
    S_MACRO1, S_MACRO2, S_MACRO3, S_MACRO4,
    S_FOLLOW_GOLD, S_FOLLOW_LAPIS, S_FOLLOW_CARN,
    NUM_SOURCES
};

inline const char* sourceName(int s) {
    static const char* names[NUM_SOURCES] = {
        "None", "Amp env", "Env 1", "Env 2", "LFO 1", "LFO 2", "LFO 3",
        "Wolfram 1 density", "Wolfram 1 bits", "Wolfram 1 tap", "Wolfram 1 birth",
        "Wolfram 2 density", "Wolfram 2 bits", "Wolfram 2 tap", "Wolfram 2 birth",
        "Velocity", "Key", "Release velocity", "Poly aftertouch", "Random per note",
        "Mod wheel", "Pitch bend", "Channel aftertouch",
        "Macro 1", "Macro 2", "Macro 3", "Macro 4",
        "Gold follower", "Lapis follower", "Carnelian follower"};
    return (s >= 0 && s < NUM_SOURCES) ? names[s] : "?";
}

enum Curve : int { CURVE_LINEAR = 0, CURVE_EXP, CURVE_LOG, CURVE_STEPPED, NUM_CURVES };

struct ModSlot {
    int src = S_NONE;
    int dest = -1;     // a Param index, or D_PITCH / D_PAN
    int via = S_NONE;  // optional second source that scales the amount
    int curve = CURVE_LINEAR;
};

inline float applyCurve(float x, int curve) {
    const float a = std::fabs(x), s = x < 0 ? -1.f : 1.f;
    switch (curve) {
        case CURVE_EXP: return s * a * a;
        case CURVE_LOG: return s * std::sqrt(a);
        case CURVE_STEPPED: return s * std::floor(a * 8.f + 1e-4f) / 8.f;
        default: return x;
    }
}

struct Lfo {
    float ph = 0, held = 0, prevRnd = 0, nextRnd = 0, fadeT = 0, value = 0;
    Rng rng;
    void retrigger() { ph = 0; fadeT = 0; }
    // inc = cycles per control block; dt = seconds per control block
    float tick(float inc, int shape, float phaseOffset, float fade, float dt) {
        float p = ph + phaseOffset; p -= std::floor(p);
        float v;
        switch (shape) {
            case 0: v = sinCycles(p); break;
            case 1: v = 1.f - 4.f * std::fabs(p - 0.5f); break;
            case 2: v = 2.f * p - 1.f; break;
            case 3: v = p < 0.5f ? 1.f : -1.f; break;
            case 4: v = held; break;
            default: { const float t = p * p * (3.f - 2.f * p); v = lerp(prevRnd, nextRnd, t); }
        }
        ph += inc;
        if (ph >= 1.f) { ph -= std::floor(ph); held = rng.bi(); prevRnd = nextRnd; nextRnd = rng.bi(); }
        fadeT += dt;
        const float f = fade > 0 ? std::min(1.f, fadeT / fade) : 1.f;
        value = v * f;
        return value;
    }
};

} // namespace kz
