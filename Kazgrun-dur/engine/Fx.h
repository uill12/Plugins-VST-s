// Global effects: Forge, Choir, Echo, Hall, Tilt, Seal. Stereo, in place.
#pragma once
#include "Dsp.h"
#include <vector>

namespace kz {

struct DelayLine {
    std::vector<float> buf; int w = 0;
    void allocate(int n) { buf.assign((size_t)std::max(n, 4), 0.f); w = 0; }
    void clear() { std::fill(buf.begin(), buf.end(), 0.f); }
    void push(float x) { buf[(size_t)w] = x; if (++w >= (int)buf.size()) w = 0; }
    // read d samples behind the most recent write (fractional)
    float read(float d) const {
        const int n = (int)buf.size();
        d = clampf(d, 1.f, (float)(n - 2));
        float rp = (float)w - d; while (rp < 0) rp += n;
        const int i0 = (int)rp; const int i1 = (i0 + 1) % n; const float f = rp - i0;
        return buf[(size_t)i0] + (buf[(size_t)i1] - buf[(size_t)i0]) * f;
    }
};

struct Forge {
    float drive = 0.3f, fold = 0, tone = 0.5f, mix = 1;
    float lpL = 0, lpR = 0, sr = 48000;
    float shape(float x) const {
        const float g = 1.f + drive * 20.f;
        const float sat = fastTanh(x * g);
        const float fo = std::sin(x * g * (1.f + fold * 4.f) * 1.5707963f);
        return lerp(sat, fo, fold) / std::sqrt(1.f + drive * 3.f);
    }
    void process(float& l, float& r) {
        float yl = shape(l), yr = shape(r);
        const float c = std::exp(-kTwoPi * (800.f + tone * tone * 16000.f) / sr);
        lpL = yl + c * (lpL - yl); lpR = yr + c * (lpR - yr);
        yl = lpL; yr = lpR;
        l = lerp(l, yl, mix); r = lerp(r, yr, mix);
    }
};

struct Choir {
    DelayLine dl, dr;
    float ph = 0, rate = 0.5f, depth = 0.5f, width = 0.7f, mix = 0.5f, sr = 48000;
    int voices = 3;
    void allocate(float rate_) { sr = rate_; dl.allocate((int)(0.05f * sr)); dr.allocate((int)(0.05f * sr)); }
    void process(float& l, float& r) {
        dl.push(l); dr.push(r);
        ph += rate / sr; ph -= std::floor(ph);
        float wl = 0, wr = 0;
        for (int v = 0; v < voices; ++v) {
            const float off = (float)v / voices;
            const float m = sinCycles(ph + off);
            const float d = (0.012f + 0.006f * depth * (1.f + m)) * sr;
            const float m2 = sinCycles(ph + off + 0.25f * width);
            const float d2 = (0.012f + 0.006f * depth * (1.f + m2)) * sr;
            wl += dl.read(d); wr += dr.read(d2);
        }
        wl /= voices; wr /= voices;
        const float mid = 0.5f * (wl + wr), side = 0.5f * (wl - wr) * (0.5f + width);
        l = lerp(l, mid + side, mix); r = lerp(r, mid - side, mix);
    }
};

struct Echo {
    DelayLine dl, dr;
    float timeSamples = 18000, fb = 0.35f, damp = 0.3f, mix = 0.25f, gate = 1, sr = 48000;
    bool pingpong = true;
    float lpL = 0, lpR = 0, smoothTime = 18000;
    void allocate(float rate_) { sr = rate_; dl.allocate((int)(2.6f * sr)); dr.allocate((int)(2.6f * sr)); smoothTime = timeSamples; }
    void process(float& l, float& r) {
        smoothTime += 0.0005f * (timeSamples - smoothTime);
        const float el = dl.read(smoothTime), er = dr.read(smoothTime);
        const float c = damp * 0.9f;
        lpL = el + c * (lpL - el); lpR = er + c * (lpR - er);
        const float inL = l * gate, inR = r * gate;
        if (pingpong) {
            dl.push(0.5f * (inL + inR) + lpR * fb);
            dr.push(lpL * fb);
        } else {
            dl.push(inL + lpL * fb);
            dr.push(inR + lpR * fb);
        }
        l += el * mix; r += er * mix;
    }
};

struct Hall {
    static constexpr int N = 8;
    DelayLine pre, lines[N], ap[4], shimmer;
    float base[N] = {1557, 1617, 1491, 1422, 1277, 1356, 1188, 1116};
    float apLen[4] = {142, 107, 379, 277};
    float len[N] = {}, gain[N] = {}, lp[N] = {};
    float size = 0.7f, decay = 4, damp = 0.4f, shim = 0, predelay = 0.02f, mix = 0.25f, sr = 48000;
    float shPh = 0;
    float lastSize = -1, lastDecay = -1;

    void allocate(float rate_) {
        sr = rate_;
        const float k = sr / 44100.f;
        pre.allocate((int)(0.3f * sr));
        for (int i = 0; i < N; ++i) lines[i].allocate((int)(base[i] * k * 2.2f) + 8);
        for (int i = 0; i < 4; ++i) ap[i].allocate((int)(apLen[i] * k) + 8);
        shimmer.allocate((int)(0.2f * sr));
    }
    void update() {
        if (size == lastSize && decay == lastDecay) return;
        lastSize = size; lastDecay = decay;
        const float k = sr / 44100.f * (0.4f + 1.6f * size);
        for (int i = 0; i < N; ++i) {
            len[i] = base[i] * k;
            gain[i] = std::pow(10.f, -3.f * len[i] / (sr * std::max(0.1f, decay)));
        }
    }
    void process(float& l, float& r) {
        update();
        pre.push(0.5f * (l + r));
        float x = pre.read(std::max(1.f, predelay * sr));
        const float k = sr / 44100.f;
        for (int i = 0; i < 4; ++i) {   // input diffusion
            const float d = ap[i].read(apLen[i] * k);
            const float v = x + 0.6f * d;
            ap[i].push(v);
            x = d - 0.6f * v;
        }
        float o[N]; float sum = 0;
        for (int i = 0; i < N; ++i) {
            o[i] = lines[i].read(len[i]);
            lp[i] = o[i] + damp * 0.7f * (lp[i] - o[i]);
            o[i] = lp[i] * gain[i];
            sum += o[i];
        }
        // shimmer: octave-up pitch shift of the tail, fed back in
        float sh = 0;
        if (shim > 0) {
            shimmer.push(sum / N);
            const float win = 0.08f * sr;
            shPh += 1.f / win; shPh -= std::floor(shPh);
            const float p2 = shPh + 0.5f - std::floor(shPh + 0.5f);
            const float d1 = (1.f - shPh) * win + 2.f, d2 = (1.f - p2) * win + 2.f;
            const float w1 = sinCycles(shPh * 0.5f), w2 = sinCycles(p2 * 0.5f);
            // loop gain stays below shim * 0.5 * line gain, so the tail cannot run away
            sh = (shimmer.read(d1) * w1 + shimmer.read(d2) * w2) * shim * 1.6f * (1.f - gain[0]);
        }
        const float h = -2.f / N * sum;   // Householder feedback matrix
        for (int i = 0; i < N; ++i) lines[i].push(o[i] + h + x * 0.35f + sh);
        const float wl = o[0] + o[2] + o[4] + o[6];
        const float wr = o[1] + o[3] + o[5] + o[7];
        l += wl * mix * 0.6f; r += wr * mix * 0.6f;
    }
};

struct Tilt {
    float tilt = 0, lowcut = 20, highcut = 20000, sr = 48000;
    float splitL = 0, splitR = 0;
    Svf hpL, hpR, lpL, lpR;
    void update() { hpL.set(lowcut, 0.3f, sr); hpR.set(lowcut, 0.3f, sr); lpL.set(highcut, 0.3f, sr); lpR.set(highcut, 0.3f, sr); }
    void process(float& l, float& r) {
        const float c = std::exp(-kTwoPi * 800.f / sr);
        splitL = l + c * (splitL - l); splitR = r + c * (splitR - r);
        const float gl = dbToGain(-6.f * tilt), gh = dbToGain(6.f * tilt);
        l = splitL * gl + (l - splitL) * gh;
        r = splitR * gl + (r - splitR) * gh;
        if (lowcut > 21.f) { l = hpL.process(l, 2); r = hpR.process(r, 2); }
        if (highcut < 19900.f) { l = lpL.process(l, 0); r = lpR.process(r, 0); }
    }
};

struct Seal {
    float ceiling = 0.966f, release = 0.1f, sr = 48000, gain = 1;
    void process(float& l, float& r) {
        const float peak = std::max(std::fabs(l), std::fabs(r));
        const float target = peak > ceiling ? ceiling / peak : 1.f;
        if (target < gain) gain = target;
        else gain += (1.f - std::exp(-1.f / (release * sr))) * (target - gain);
        l = clampf(l * gain, -ceiling, ceiling);
        r = clampf(r * gain, -ceiling, ceiling);
    }
};

// fx_order 0..719 -> permutation of the six slots (Lehmer code).
inline void decodeOrder(int code, int out[6]) {
    int items[6] = {0, 1, 2, 3, 4, 5};
    int n = 6;
    int fact[6] = {120, 24, 6, 2, 1, 1};
    code = std::clamp(code, 0, 719);
    for (int i = 0; i < 6; ++i) {
        const int f = fact[i];
        const int idx = f ? code / f : 0;
        code = f ? code % f : 0;
        out[i] = items[idx];
        for (int j = idx; j < n - 1; ++j) items[j] = items[j + 1];
        --n;
    }
}

} // namespace kz
