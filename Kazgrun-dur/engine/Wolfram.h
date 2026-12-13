// Wolfram unit: an elementary cellular automaton used as a modulation and
// trigger source. Cells live in a 64-bit word; edges wrap.
#pragma once
#include "Dsp.h"
#include <cstdint>

namespace kz {

struct WolframUnit {
    uint64_t cells = 0;
    int width = 16, rule = 30, tap = 8, window = 8;
    float mutate = 0;
    float density = 0, bits = 0, tapOut = 0;  // outputs
    float densitySmooth = 0;
    int birthHold = 0;                         // control blocks left on the Birth pulse
    uint64_t history[32] = {};                 // last rows, for the GUI tablet
    int histHead = 0;
    Rng rng;

    uint64_t mask() const { return width >= 64 ? ~0ull : ((1ull << width) - 1ull); }

    void seedCentre() { cells = 1ull << (width / 2); refresh(false); }
    void seedRandom() { cells = (((uint64_t)rng.next() << 32) | rng.next()) & mask(); if (!cells) cells = 1; refresh(false); }
    // Deterministic seed from a note: the same note always starts the same pattern.
    void seedNote(int note, float velocity) {
        uint64_t h = 1469598103934665603ull ^ (uint64_t)(note * 131 + (int)(velocity * 7.f));
        h *= 1099511628211ull; h ^= h >> 29; h *= 0xBF58476D1CE4E5B9ull; h ^= h >> 32;
        cells = h & mask();
        if (!cells) cells = 1ull << (width / 2);
        refresh(false);
    }

    void step() {
        const uint64_t m = mask();
        const uint64_t c = cells & m;
        const uint64_t left = ((c << 1) | (c >> (width - 1))) & m;   // neighbour at i-1
        const uint64_t right = ((c >> 1) | (c << (width - 1))) & m;  // neighbour at i+1
        uint64_t next = 0;
        for (int pattern = 0; pattern < 8; ++pattern) {
            if (!(rule & (1 << pattern))) continue;
            const uint64_t l = (pattern & 4) ? left : ~left;
            const uint64_t ce = (pattern & 2) ? c : ~c;
            const uint64_t r = (pattern & 1) ? right : ~right;
            next |= l & ce & r;
        }
        next &= m;
        if (mutate > 0 && rng.uni() < mutate * 0.25f) next ^= 1ull << (rng.next() % (uint32_t)width);
        const bool wasOn = (c >> (tap % width)) & 1ull;
        cells = next;
        refresh(true);
        const bool isOn = (cells >> (tap % width)) & 1ull;
        if (isOn && !wasOn) birthHold = 4;
    }

    void refresh(bool push) {
        const int t = tap % width;
        tapOut = (float)((cells >> t) & 1ull);
        int w = std::min(window, width);
        uint32_t v = 0; int live = 0;
        for (int i = 0; i < w; ++i) {
            const int idx = (t + i) % width;
            const int b = (int)((cells >> idx) & 1ull);
            v = (v << 1) | (uint32_t)b; live += b;
        }
        bits = w > 0 ? (float)v / (float)((1u << w) - 1u) : 0.f;
        // density is measured over the whole row
        uint64_t x = cells & mask(); int pc = 0; while (x) { x &= x - 1; ++pc; }
        density = (float)pc / (float)width;
        (void)live;
        if (push) { history[histHead] = cells; histHead = (histHead + 1) & 31; }
    }

    float birthOut = 0;
    // Call once per control block, after any steps in that block.
    void tickBlock(float smoothCoef) {
        birthOut = birthHold > 0 ? 1.f : 0.f;
        if (birthHold > 0) --birthHold;
        densitySmooth = density + smoothCoef * (densitySmooth - density);
    }
};

} // namespace kz
