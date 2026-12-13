// Body: a per-voice bank of tuned two-pole resonators (modal synthesis).
// It gives a voice the ringing body of a physical object: a wooden bar, a
// plucked string, a tube, a glass bar, a metal plate or a hollow box. The
// voice signal drives the modes continuously, and a short "pick" pulse at
// note start strikes them, so plucked, struck and bowed characters come from
// the same stage. Header-only, no allocation.
#pragma once
#include "Dsp.h"

namespace kz {

struct BodyModel {
    float ratio[8];
    float amp[8];
    float damp;       // how much faster high modes decay (tone 0 end)
    float decayMul;   // decay of this model relative to the Decay knob
};

// Types match the "body_type" choices: Off|Wood|String|Tube|Glass|Metal|Box
inline const BodyModel& bodyModel(int type) {
    static const BodyModel m[6] = {
        // Wood: tuned bar (1 : 4 : 10) with a resonator-tube octave, highs die fast
        { { 1.f, 4.f, 10.f, 2.f, 6.8f, 13.6f, 18.5f, 24.5f }, { 1.f, 0.5f, 0.28f, 0.18f, 0.1f, 0.08f, 0.05f, 0.03f }, 1.5f, 0.6f },
        // String: harmonic series, brighter partials softer
        { { 1.f, 2.f, 3.f, 4.f, 5.f, 6.f, 7.f, 8.f }, { 1.f, 0.62f, 0.45f, 0.34f, 0.27f, 0.22f, 0.18f, 0.15f }, 0.7f, 1.f },
        // Tube: odd harmonics, like a closed pipe or a reed
        { { 1.f, 3.f, 5.f, 7.f, 9.f, 11.f, 13.f, 15.f }, { 1.f, 0.55f, 0.35f, 0.25f, 0.18f, 0.13f, 0.1f, 0.08f }, 0.9f, 1.f },
        // Glass: free bar partials (1 : 2.76 : 5.40 : 8.93 ...), long and clear
        { { 1.f, 2.756f, 5.404f, 8.933f, 13.34f, 18.64f, 24.81f, 31.87f }, { 1.f, 0.6f, 0.4f, 0.28f, 0.2f, 0.14f, 0.1f, 0.07f }, 0.55f, 1.4f },
        // Metal: dense plate modes, slow to fade
        { { 1.f, 1.594f, 2.136f, 2.653f, 2.918f, 3.501f, 4.231f, 5.093f }, { 1.f, 0.8f, 0.7f, 0.6f, 0.5f, 0.42f, 0.35f, 0.28f }, 0.35f, 1.8f },
        // Box: fixed body formants of a hollow wooden box (ratios to middle C)
        { { 0.375f, 0.78f, 1.11f, 1.74f, 2.48f, 4.01f, 8.4f, 13.f }, { 0.7f, 1.f, 0.8f, 0.6f, 0.45f, 0.35f, 0.2f, 0.12f }, 0.6f, 0.12f },
    };
    return m[std::clamp(type - 1, 0, 5)];
}

struct ModalBody {
    static constexpr int kModes = 8;
    float b1[kModes] = {}, b2[kModes] = {}, gIn[kModes] = {}, gPick[kModes] = {};
    float y1[2][kModes] = {}, y2[2][kModes] = {};
    float freq[kModes] = {};
    bool on = false;
    float mix = 0, dryGain = 1, wetGain = 0;
    // pick: a raised-cosine pulse (mallet or finger) plus a short noise scrape
    int pickLen = 0, pickPos = 0; float pickLevel = 0, noiseLevel = 0, noiseEnv = 0, noiseDecay = 0;
    Rng rng;

    void reset() {
        for (auto& ch : y1) for (auto& v : ch) v = 0;
        for (auto& ch : y2) for (auto& v : ch) v = 0;
        pickPos = pickLen; noiseEnv = 0;
    }

    // Control rate. f0: fundamental of the body in Hz. decay: seconds (T60 of mode 1).
    // tone 0..1: dark (high modes short) to bright. width: R channel detune.
    void set(int type, float f0, float decay, float tone, float mixAmt, float sr) {
        on = type > 0 && mixAmt > 0.0005f;
        if (!on) return;
        const BodyModel& m = bodyModel(type);
        const float damp = m.damp * (1.f - tone) + 0.12f;
        const float nyq = 0.45f * sr;
        for (int k = 0; k < kModes; ++k) {
            const float f = f0 * m.ratio[k];
            freq[k] = f;
            if (f >= nyq || f < 15.f) { b1[k] = b2[k] = gIn[k] = gPick[k] = 0; continue; }
            const float t60 = std::max(0.004f, decay * m.decayMul / std::pow(std::max(1.f, m.ratio[k] / m.ratio[0]), damp));
            const float r = std::exp(-6.9078f / (t60 * sr));
            const float w = kTwoPi * f / sr;
            const float sw = std::sin(w);
            b1[k] = 2.f * r * std::cos(w); b2[k] = r * r;
            // bright tone lifts the upper modes a little
            const float a = m.amp[k] * (0.6f + 0.8f * tone * std::min(1.f, (float)k / 4.f));
            gIn[k] = a * (1.f - r) * 2.f * sw;  // peak gain about a for a tone at the mode
            gPick[k] = a * sw;                  // impulse response amplitude about a
        }
        mix = mixAmt;
        // equal-power-ish crossfade with a little wet boost: the body is quieter than the dry voice
        dryGain = std::cos(mixAmt * 1.5707963f);
        wetGain = std::sin(mixAmt * 1.5707963f) * 1.6f;
    }

    // Control rate: flush denormal-range states.
    void flush() {
        for (int c = 0; c < 2; ++c)
            for (int k = 0; k < kModes; ++k)
                if (std::fabs(y1[c][k]) < 1e-15f && std::fabs(y2[c][k]) < 1e-15f) y1[c][k] = y2[c][k] = 0;
    }

    // Note start: level 0..1 (pick amount times velocity), tone sets mallet hardness.
    void strike(float level, float tone, float sr) {
        pickLen = std::max(1, (int)(sr * lerp(0.004f, 0.00025f, tone)));
        pickPos = 0;
        pickLevel = level * 2.f / (float)pickLen;   // pulse area about 'level'
        noiseLevel = level * (0.05f + 0.25f * tone);
        noiseEnv = 1.f;
        noiseDecay = std::exp(-1.f / (0.004f * sr));
    }

    // In-place on one stereo sample.
    inline void process(float& l, float& r) {
        if (!on) return;
        float pick = 0, scrape = 0;
        if (pickPos < pickLen) {
            const float ph = (pickPos + 0.5f) / (float)pickLen;
            pick = pickLevel * 0.5f * (1.f - std::cos(kTwoPi * ph));
            ++pickPos;
        }
        if (noiseEnv > 1e-4f) { scrape = noiseLevel * noiseEnv * rng.bi(); noiseEnv *= noiseDecay; }
        const float exc = pick + scrape;
        float wl = 0, wr = 0;
        for (int k = 0; k < kModes; ++k) {
            const float xk = exc * gPick[k];
            const float yl = gIn[k] * l + xk + b1[k] * y1[0][k] - b2[k] * y2[0][k];
            y2[0][k] = y1[0][k]; y1[0][k] = yl;
            const float yr = gIn[k] * r + xk + b1[k] * y1[1][k] - b2[k] * y2[1][k];
            y2[1][k] = y1[1][k]; y1[1][k] = yr;
            wl += yl; wr += yr;
        }
        l = dryGain * l + wetGain * (fastTanh(wl * 0.7f) / 0.7f + scrape * 0.5f);
        r = dryGain * r + wetGain * (fastTanh(wr * 0.7f) / 0.7f + scrape * 0.5f);
    }
};

} // namespace kz
