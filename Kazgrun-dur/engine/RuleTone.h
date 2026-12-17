// Rule tone: an elementary cellular automaton that is the sound itself.
// Each voice runs its own automaton; every row is turned into one cycle of a
// band-limited wave. In Wave mode the row is the waveform (live cell = high,
// dead cell = low, left to right across the cycle); in Spectrum mode cell k
// switches harmonic k+1 on or off. The automaton advances one generation every
// Step note cycles, so evolution is locked to pitch, and Morph crossfades from
// the previous row into the next. Behaviour follows Wolfram's classes: class 1
// rules settle into a fixed tone, class 2 cycle, class 3 (rule 30) churn, class 4
// (rule 110) keep producing structures.
#pragma once
#include "Dsp.h"
#include <cstdint>
#include <cmath>

namespace kz {

struct RuleTone {
    static constexpr int N = 256;          // table length (one cycle)
    static constexpr int kMaxH = 48;       // harmonics at most
    float tab[2][N] = {};                  // [0] previous row, [1] current row
    float xf = 1.f;                        // crossfade 0 = previous, 1 = current
    uint32_t cells = 0;
    int width = 16, rule = 30, mode = 0;
    float tilt = 0.5f;
    double timer = 0;                      // generations owed
    float sinceBuild = 1e9f;               // seconds since the last table build
    uint32_t rows[16] = {};                // history for the GUI (newest at [0])
    Rng rng;

    uint32_t mask() const { return width >= 32 ? 0xffffffffu : ((1u << width) - 1u); }

    void seed(int seedMode, int note, float vel) {
        switch (seedMode) {
            case 1: cells = rng.next() & mask(); break;
            case 2: {
                uint64_t h = 1469598103934665603ull ^ (uint64_t)(note * 131 + (int)(vel * 7.f));
                h *= 1099511628211ull; h ^= h >> 29; h *= 0xBF58476D1CE4E5B9ull; h ^= h >> 32;
                cells = (uint32_t)h & mask(); break;
            }
            default: cells = 1u << (width / 2); break;
        }
        if (!cells) cells = 1u << (width / 2);
        for (auto& r : rows) r = 0;
        rows[0] = cells;
        timer = 0; xf = 1.f;
    }

    void step() {
        const uint32_t m = mask(), c = cells & m;
        const uint32_t left = ((c << 1) | (c >> (width - 1))) & m;    // neighbour i-1
        const uint32_t right = ((c >> 1) | (c << (width - 1))) & m;   // neighbour i+1
        uint32_t next = 0;
        for (int p = 0; p < 8; ++p) {
            if (!(rule & (1 << p))) continue;
            next |= ((p & 4) ? left : ~left) & ((p & 2) ? c : ~c) & ((p & 1) ? right : ~right);
        }
        next &= m;
        if (!next) next = 1u << (width / 2);   // a dead row restarts from one cell
        cells = next;
        for (int i = 15; i > 0; --i) rows[i] = rows[i - 1];
        rows[0] = cells;
    }

    static const float* sinTable() {
        static float t[N];
        static bool init = [] { for (int i = 0; i < N; ++i) t[i] = std::sin(2.0 * kPi * i / N); return true; }();
        (void)init;
        return t;
    }

    // Rebuild the current table from the row; harmonics stay under nyquist.
    void build(float f0, float sr) {
        std::copy(tab[1], tab[1] + N, tab[0]);
        float* t = tab[1];
        std::fill(t, t + N, 0.f);
        const float* S = sinTable();
        const int H = std::clamp((int)(0.45f * sr / std::max(f0, 1.f)), 1, kMaxH);
        const float slope = 1.4f - 1.2f * tilt;   // amplitude ~ k^-slope in Spectrum mode
        if (mode == 0) {
            // piecewise-constant wave: s_j = +-1 per cell, DC removed
            float s[32]; float mean = 0;
            for (int j = 0; j < width; ++j) { s[j] = ((cells >> j) & 1u) ? 1.f : -1.f; mean += s[j]; }
            mean /= (float)width;
            for (int j = 0; j < width; ++j) s[j] -= mean;
            for (int k = 1; k <= H; ++k) {
                // c_k = sum_j s_j (e^{-i2pi k j/W} - e^{-i2pi k (j+1)/W}) / (i 2 pi k)
                double re = 0, im = 0;
                for (int j = 0; j < width; ++j) {
                    if (s[j] == 0.f) continue;
                    const double a0 = -2.0 * kPi * k * j / width, a1 = -2.0 * kPi * k * (j + 1) / width;
                    re += s[j] * (std::cos(a0) - std::cos(a1));
                    im += s[j] * (std::sin(a0) - std::sin(a1));
                }
                // divide by i*2*pi*k: (re + i im) / (i x) = im/x - i re/x
                const double x = 2.0 * kPi * k;
                const double cr = im / x, ci = -re / x;
                const double amp = 2.0 * std::sqrt(cr * cr + ci * ci);
                if (amp < 1e-5) continue;
                // lanczos sigma tames the ripple; tilt darkens or brightens
                const double sig = k < H ? std::sin(kPi * k / (H + 1)) / (kPi * k / (H + 1)) : 0.5;
                const float a = (float)(amp * sig * std::pow((double)k, (tilt - 0.5) * 0.8));
                // component = amp * cos(2 pi k t + phase) = amp * sin(2 pi k t + phase + pi/2)
                const double ph = std::atan2(ci, cr) + kPi * 0.5;
                const int off = (int)std::lround(ph / (2.0 * kPi) * N) & (N - 1);
                for (int n = 0; n < N; ++n) t[n] += a * S[(k * n + off) & (N - 1)];
            }
        } else {
            for (int k = 1; k <= H; ++k) {
                if (!((cells >> ((k - 1) % width)) & 1u)) continue;
                const float a = std::pow((float)k, -slope);
                const int off = (int)((float)((k - 1) * (k - 1)) * N / (2.f * H)) & (N - 1);   // Newman phases keep the peak low
                for (int n = 0; n < N; ++n) t[n] += a * S[(k * n + off) & (N - 1)];
            }
        }
        // level: RMS of a saw (about 0.55), peak at most 1.6, so a sparse row is not quieter than the oscillator it replaces
        float pk = 0, ss = 0;
        for (int n = 0; n < N; ++n) { pk = std::max(pk, std::fabs(t[n])); ss += t[n] * t[n]; }
        const float rms = std::sqrt(ss / N);
        if (pk > 1e-6f) { const float g = std::min(1.6f / pk, 0.55f / std::max(rms, 1e-6f)); for (int n = 0; n < N; ++n) t[n] *= g; }
        xf = 0.f;
        sinceBuild = 0.f;
    }

    // Control rate: advance by dt seconds at fundamental f0.
    void tick(float dt, float f0, float sr, float stepCycles, float morph) {
        timer += (double)dt * f0 / std::max(1.f, stepCycles);
        sinceBuild += dt;
        bool changed = false;
        int guard = 64;
        while (timer >= 1.0 && guard-- > 0) { timer -= 1.0; step(); changed = true; }
        if (timer >= 1.0) timer = 0;
        // rebuild at most ~60 times a second; faster rules still step every generation
        if (changed && sinceBuild >= 1.f / 60.f) build(f0, sr);
        // crossfade over Morph of one generation (0 = switch at once)
        const float genSec = stepCycles / std::max(f0, 1.f);
        const float fadeSec = std::max(0.0015f, morph * genSec);
        xf = std::min(1.f, xf + dt / fadeSec);
    }

    // One cycle, phase in [0, 1).
    inline float read(float ph) const {
        const float p = (ph - std::floor(ph)) * N;
        const int i0 = (int)p & (N - 1), i1 = (i0 + 1) & (N - 1);
        const float f = p - std::floor(p);
        const float b = tab[1][i0] + (tab[1][i1] - tab[1][i0]) * f;
        if (xf >= 1.f) return b;
        const float a = tab[0][i0] + (tab[0][i1] - tab[0][i0]) * f;
        return a + (b - a) * xf;
    }

    // Live cell for the k-th grain: cycles through the row's live cells.
    float cellPosition(int k) const {
        int live[32]; int n = 0;
        for (int j = 0; j < width; ++j) if ((cells >> j) & 1u) live[n++] = j;
        if (!n) return 0.5f;
        return ((float)live[k % n] + 0.5f) / (float)width;
    }
};

} // namespace kz
