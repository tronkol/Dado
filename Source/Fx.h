#pragma once
#include "Defs.h"

namespace dado
{
struct FxContext { float sr = 48000.0f; double bpm = 120.0; const Scale* scale = nullptr; };

// One slot of the chain. Holds the state of every module type; only the active one runs.
struct FxSlot
{
    int type = -1;
    float sr = 48000.0f;
    Rng rng;
    std::vector<float> bufL, bufR; int bsize = 1, bw = 0;

    Svf fl[2];
    Svf rs[2][4]; float rsHz[4] {}, rsTgt[4] {}, rsTimer = 0;
    float combLp[2] {};
    Svf fo[2][3]; float foW = 0, foWT = 0;
    float drLp[2] {}, drDcX[2] {}, drDcY[2] {};
    float crHold[2] {}; float crCount = 0;
    float rgPh = 0, rgHz = 220, rgTgt = 220, rgTimer = 0, rgNoise = 1; int rgBase = 48;
    float dlTime = 0.3f, dlRand = 0, dlCycle = 0; float dlLp[2] {};
    std::vector<float> rv[8]; int rvW[8] {}; float rvLen[8] {}, rvLp[8] {}, rvMod[8] {}, rvModT[8] {}; int rvSize = 1;
    bool stOn = false; int stStart = 0, stLen = 1, stPos = 0, stLeft = 0; bool stRev = false; double stCounter = 0;
    float wbPh = 0, wbRnd = 0, wbRndT = 0, wbFl = 0, wbFlT = 0;
    double gtCounter = 0; float gtGain = 1, gtTgt = 1;
    struct SGrain { bool on = false; float start = 0, rate = 1, len = 1, t = 0, gl = 1, gr = 1, amp = 1; } sg[10];

    void prepare (float sampleRate, uint64_t seed)
    {
        sr = sampleRate; rng.seedWith (seed);
        bsize = (int) (sr * 4.0f) + 8;
        bufL.assign ((size_t) bsize, 0.0f); bufR.assign ((size_t) bsize, 0.0f);
        rvSize = (int) (sr * 0.2f) + 64;
        for (auto& v : rv) v.assign ((size_t) rvSize, 0.0f);
        type = -1;
    }

    void reset (int t)
    {
        type = t; bw = 0;
        std::fill (bufL.begin(), bufL.end(), 0.0f); std::fill (bufR.begin(), bufR.end(), 0.0f);
        for (auto& f : fl) f.reset();
        for (auto& c : rs) for (auto& f : c) f.reset();
        for (int i = 0; i < 4; ++i) rsHz[i] = rsTgt[i] = mtof (48.0f + (float) rng.between (0, 24));
        for (auto& c : fo) for (auto& f : c) f.reset();
        combLp[0] = combLp[1] = 0; drLp[0] = drLp[1] = 0; drDcX[0] = drDcX[1] = drDcY[0] = drDcY[1] = 0;
        crHold[0] = crHold[1] = 0; crCount = 0;
        rgPh = 0; dlCycle = 0; dlLp[0] = dlLp[1] = 0;
        for (int i = 0; i < 8; ++i) { std::fill (rv[i].begin(), rv[i].end(), 0.0f); rvW[i] = 0; rvLp[i] = 0; rvMod[i] = rvModT[i] = 0; }
        stOn = false; stCounter = 0; gtCounter = 0; gtGain = gtTgt = 1;
        for (auto& g : sg) g.on = false;
    }

    inline int wrap (int i) const { i %= bsize; return i < 0 ? i + bsize : i; }
    inline float readBuf (const std::vector<float>& b, float pos) const
    {
        float p = std::fmod (pos, (float) bsize); if (p < 0) p += (float) bsize;
        const int i0 = (int) p; const float f = p - (float) i0;
        const int i1 = (i0 + 1) % bsize;
        return b[(size_t) i0] + f * (b[(size_t) i1] - b[(size_t) i0]);
    }
    inline void write (float l, float r) { bufL[(size_t) bw] = l; bufR[(size_t) bw] = r; bw = (bw + 1) % bsize; }

    void process (float* L, float* R, int n, int t, float p1, float p2, float p3, float mix, const FxContext& ctx)
    {
        if (t != type) reset (t);
        p1 = juce::jlimit (0.0f, 1.0f, p1); p2 = juce::jlimit (0.0f, 1.0f, p2); p3 = juce::jlimit (0.0f, 1.0f, p3);
        mix = juce::jlimit (0.0f, 1.0f, mix);
        const Scale& sc = *ctx.scale;
        float wl[kSub], wr[kSub];

        switch (type)
        {
            case fxFilter:
            {
                const float hz = 20.0f * std::pow (1000.0f, p1), k = 2.0f - 1.96f * p2;
                fl[0].setHz (hz, k, sr); fl[1].setHz (hz, k, sr);
                for (int i = 0; i < n; ++i)
                    for (int c = 0; c < 2; ++c)
                    {
                        float lo, bp, hi; fl[c].tick (c == 0 ? L[i] : R[i], lo, bp, hi);
                        const float o = p3 < 0.5f ? lo + (bp - lo) * p3 * 2.0f : bp + (hi - bp) * (p3 - 0.5f) * 2.0f;
                        (c == 0 ? wl : wr)[i] = o;
                    }
                break;
            }
            case fxScaleReso:
            {
                const float rate = 0.1f * std::pow (160.0f, p1);
                rsTimer += rate * (float) n / sr;
                if (rsTimer >= 1.0f)
                {
                    rsTimer -= std::floor (rsTimer);
                    const int j = rng.range (4);
                    const int span = 12 + (int) (p3 * 48.0f);
                    rsTgt[j] = mtof ((float) sc.quantize (36 + rng.between (0, span)));
                }
                const float q = 4.0f + p2 * p2 * 300.0f, k = 1.0f / q, comp = std::sqrt (q) * 0.45f;
                for (int j = 0; j < 4; ++j)
                {
                    rsHz[j] += (rsTgt[j] - rsHz[j]) * 0.15f;
                    rs[0][j].setHz (rsHz[j], k, sr); rs[1][j].setHz (rsHz[j] * 1.002f, k, sr);
                }
                for (int i = 0; i < n; ++i)
                {
                    float a = 0, b = 0;
                    for (int j = 0; j < 4; ++j) { a += rs[0][j].bp (L[i]) * k; b += rs[1][j].bp (R[i]) * k; }
                    wl[i] = a * comp; wr[i] = b * comp;
                }
                break;
            }
            case fxComb:
            {
                const float hz = mtof ((float) sc.quantize (24 + (int) (p1 * 72.0f)));
                const float d0 = juce::jlimit (2.0f, (float) bsize - 4.0f, sr / hz), d1 = juce::jlimit (2.0f, (float) bsize - 4.0f, d0 * 1.003f);
                const float fb = (p2 * 2.0f - 1.0f) * 0.97f, a = 1.0f - p3 * 0.9f;
                for (int i = 0; i < n; ++i)
                {
                    const float yl = readBuf (bufL, (float) bw - d0), yr = readBuf (bufR, (float) bw - d1);
                    combLp[0] += a * (yl - combLp[0]); combLp[1] += a * (yr - combLp[1]);
                    write (flushDenorm (L[i] + combLp[0] * fb), flushDenorm (R[i] + combLp[1] * fb));
                    wl[i] = yl * 0.6f; wr[i] = yr * 0.6f;
                }
                break;
            }
            case fxFormant:
            {
                static const float F[5][3] = { { 730, 1090, 2440 }, { 530, 1840, 2480 }, { 270, 2290, 3010 }, { 570, 840, 2410 }, { 300, 870, 2240 } };
                if (rng.chance (0.02f + p3 * 0.15f)) foWT = rng.bi();
                foW += (foWT - foW) * 0.05f;
                const float pos = juce::jlimit (0.0f, 3.999f, p1 * 4.0f + foW * p3 * 2.0f);
                const int v = (int) pos; const float f = pos - (float) v;
                const float sh = std::exp2 ((p2 - 0.5f) * 2.0f);
                static const float Q[3] = { 6, 10, 12 };
                for (int j = 0; j < 3; ++j)
                {
                    const float hz = (F[v][j] + (F[v + 1][j] - F[v][j]) * f) * sh;
                    fo[0][j].setHz (hz, 1.0f / Q[j], sr); fo[1][j].setHz (hz, 1.0f / Q[j], sr);
                }
                static const float G[3] = { 1.0f, 0.6f, 0.4f };
                for (int i = 0; i < n; ++i)
                {
                    float a = 0, b = 0;
                    for (int j = 0; j < 3; ++j) { a += G[j] * fo[0][j].bp (L[i]) * fo[0][j].k; b += G[j] * fo[1][j].bp (R[i]) * fo[1][j].k; }
                    wl[i] = a * 1.6f; wr[i] = b * 1.6f;
                }
                break;
            }
            case fxDrive:
            {
                const float g = std::pow (10.0f, p1 * 48.0f / 20.0f);
                const float s = p2 * 2.999f; const int si = (int) s; const float sf = s - (float) si;
                const float a = 1.0f - std::exp (-kTwoPi * 600.0f * std::pow (33.0f, p3) / sr);
                const float comp = 1.0f / (1.0f + p1 * 1.3f);
                auto shape = [] (int k, float x)
                {
                    switch (k)
                    {
                        case 0: return std::tanh (x);
                        case 1: return juce::jlimit (-1.0f, 1.0f, x);
                        case 2: return fsin (x * 0.25f);
                        default: return std::abs (std::tanh (x)) * 2.0f - 1.0f;
                    }
                };
                for (int i = 0; i < n; ++i)
                    for (int c = 0; c < 2; ++c)
                    {
                        const float x = (c == 0 ? L[i] : R[i]) * g;
                        float y = shape (si, x) * (1.0f - sf) + shape (juce::jmin (3, si + 1), x) * sf;
                        const float d = y - drDcX[c] + 0.995f * drDcY[c]; drDcX[c] = y; drDcY[c] = d; y = d;
                        drLp[c] += a * (y - drLp[c]);
                        (c == 0 ? wl : wr)[i] = drLp[c] * comp;
                    }
                break;
            }
            case fxCrush:
            {
                const float q = std::exp2 ((16.0f - p1 * 15.0f) - 1.0f);
                const float base = 1.0f + p2 * p2 * 63.0f;
                for (int i = 0; i < n; ++i)
                {
                    crCount -= 1.0f;
                    if (crCount <= 0)
                    {
                        crHold[0] = std::round (L[i] * q) / q; crHold[1] = std::round (R[i] * q) / q;
                        crCount += juce::jmax (1.0f, base * (1.0f + p3 * 0.9f * rng.bi()));
                    }
                    wl[i] = crHold[0]; wr[i] = crHold[1];
                }
                break;
            }
            case fxRing:
            {
                rgBase = sc.quantize (24 + (int) (p1 * 84.0f));
                if (p2 < 0.01f) rgTgt = mtof ((float) rgBase);
                else
                {
                    rgTimer += p2 * p2 * 20.0f * (float) n / sr;
                    if (rgTimer >= 1.0f) { rgTimer -= std::floor (rgTimer); rgTgt = mtof ((float) sc.quantize (rgBase + rng.between (-12, 12))); }
                }
                rgHz += (rgTgt - rgHz) * 0.3f;
                const float inc = juce::jmin (0.45f, rgHz / sr);
                for (int i = 0; i < n; ++i)
                {
                    rgPh += inc; if (rgPh >= 1.0f) { rgPh -= 1.0f; rgNoise = rng.bi(); }
                    const float c = fsin (rgPh) * (1.0f - p3) + rgNoise * p3;
                    wl[i] = L[i] * c; wr[i] = R[i] * c;
                }
                break;
            }
            case fxDelay:
            {
                const float base = 0.01f * std::pow (200.0f, p1);
                dlCycle += (float) n / sr;
                if (dlCycle >= dlTime) { dlCycle = 0; dlRand = p3 * 0.5f * rng.bi(); }
                const float tgt = juce::jlimit (0.005f, 3.5f, base * (1.0f + dlRand));
                dlTime += (tgt - dlTime) * 0.02f;
                const float d = dlTime * sr, fb = p2 * 0.95f;
                for (int i = 0; i < n; ++i)
                {
                    const float yl = readBuf (bufL, (float) bw - d), yr = readBuf (bufR, (float) bw - d);
                    dlLp[0] += 0.45f * (yl - dlLp[0]); dlLp[1] += 0.45f * (yr - dlLp[1]);
                    write (flushDenorm ((L[i] + R[i]) * 0.5f + dlLp[1] * fb), flushDenorm (dlLp[0] * fb));
                    wl[i] = yl; wr[i] = yr;
                }
                break;
            }
            case fxReverb:
            {
                static const float ms[8] = { 29.7f, 37.1f, 41.1f, 43.7f, 53.3f, 59.9f, 67.1f, 73.3f };
                const float scale = 0.4f + p1 * 2.2f, rt = 0.3f + p1 * p1 * 14.0f, a = 1.0f - p2 * 0.85f;
                float g[8];
                for (int j = 0; j < 8; ++j)
                {
                    rvLen[j] = juce::jmin ((float) rvSize - 80.0f, ms[j] * scale * sr / 1000.0f);
                    g[j] = std::pow (10.0f, -3.0f * rvLen[j] / (rt * sr));
                    if (rng.chance (0.05f + p3 * 0.2f)) rvModT[j] = rng.bi();
                    rvMod[j] += (rvModT[j] - rvMod[j]) * 0.02f;
                }
                for (int i = 0; i < n; ++i)
                {
                    float y[8], s = 0;
                    for (int j = 0; j < 8; ++j)
                    {
                        float rp = (float) rvW[j] - rvLen[j] - rvMod[j] * p3 * 40.0f - 1.0f;
                        while (rp < 0) rp += (float) rvSize;
                        const int i0 = (int) rp % rvSize; const float f = rp - std::floor (rp);
                        const float v = rv[j][(size_t) i0] + f * (rv[j][(size_t) ((i0 + 1) % rvSize)] - rv[j][(size_t) i0]);
                        rvLp[j] += a * (v - rvLp[j]);
                        y[j] = rvLp[j]; s += y[j];
                    }
                    float ol = 0, orr = 0;
                    for (int j = 0; j < 8; ++j)
                    {
                        const float in = (j & 1) ? R[i] : L[i];
                        rv[j][(size_t) rvW[j]] = flushDenorm ((y[j] - 0.25f * s) * g[j] + in * 0.35f);
                        rvW[j] = (rvW[j] + 1) % rvSize;
                        if (j & 1) orr += y[j]; else ol += y[j];
                    }
                    wl[i] = ol * 0.5f; wr[i] = orr * 0.5f;
                }
                break;
            }
            case fxStutter:
            {
                static const double beats[] = { 0.125, 0.25, 0.5, 1.0, 2.0 };
                const int slice = juce::jlimit (64, bsize / 2, (int) (60.0 / ctx.bpm * beats[juce::jlimit (0, 4, (int) (p2 * 4.99f))] * sr));
                for (int i = 0; i < n; ++i)
                {
                    write (L[i], R[i]);
                    stCounter -= 1.0;
                    if (stCounter <= 0)
                    {
                        stCounter += slice;
                        if (stOn && stLeft > 0) { --stLeft; stPos = 0; }
                        else if (rng.chance (p1)) { stOn = true; stLen = slice; stStart = bw - slice; stLeft = rng.between (0, 3); stRev = rng.chance (p3); stPos = 0; }
                        else stOn = false;
                    }
                    if (stOn)
                    {
                        const int k = stRev ? stLen - 1 - stPos : stPos;
                        const int fade = juce::jmin (256, stLen / 4);
                        float e = 1.0f;
                        if (stPos < fade) e = (float) stPos / (float) fade;
                        else if (stPos > stLen - fade) e = (float) (stLen - stPos) / (float) fade;
                        const int idx = wrap (stStart + k);
                        wl[i] = bufL[(size_t) idx] * e; wr[i] = bufR[(size_t) idx] * e;
                        stPos = juce::jmin (stLen - 1, stPos + 1);
                    }
                    else { wl[i] = L[i]; wr[i] = R[i]; }
                }
                break;
            }
            case fxWobble:
            {
                const float rate = 0.1f * std::pow (80.0f, p2);
                if (rng.chance (0.03f)) wbRndT = rng.bi();
                wbRnd += (wbRndT - wbRnd) * 0.01f;
                if (rng.chance (0.3f)) wbFlT = rng.bi();
                wbFl += (wbFlT - wbFl) * 0.2f;
                for (int i = 0; i < n; ++i)
                {
                    write (L[i], R[i]);
                    wbPh += rate / sr; if (wbPh >= 1.0f) wbPh -= 1.0f;
                    const float base = 0.004f + p1 * 0.008f, depth = p1 * 0.006f, flut = wbFl * p3 * 0.0012f;
                    const float dl = (base + depth * (fsin (wbPh) * 0.6f + wbRnd * 0.4f) + flut) * sr;
                    const float dr = (base + depth * (fsin (wbPh + 0.25f) * 0.6f + wbRnd * 0.4f) + flut) * sr;
                    wl[i] = readBuf (bufL, (float) bw - 1.0f - dl); wr[i] = readBuf (bufR, (float) bw - 1.0f - dr);
                }
                break;
            }
            case fxGate:
            {
                static const double beats[] = { 1.0, 0.5, 0.25, 0.125 };
                const double step = 60.0 / ctx.bpm * beats[juce::jlimit (0, 3, (int) (p1 * 3.99f))] * sr;
                const float a = 1.0f - std::exp (-1.0f / ((0.001f + p3 * 0.04f) * sr));
                for (int i = 0; i < n; ++i)
                {
                    gtCounter -= 1.0;
                    if (gtCounter <= 0) { gtCounter += step; gtTgt = rng.chance (p2) ? 1.0f : 0.0f; }
                    gtGain += a * (gtTgt - gtGain);
                    wl[i] = L[i] * gtGain; wr[i] = R[i] * gtGain;
                }
                break;
            }
            case fxSpray:
            {
                const float prob = 2.0f * std::pow (40.0f, p1) / sr;
                for (int i = 0; i < n; ++i)
                {
                    write (L[i], R[i]);
                    if (rng.uni() < prob)
                        for (auto& g : sg)
                            if (! g.on)
                            {
                                const int semi = sc.quantize (60 + (int) std::round (rng.bi() * p2 * 12.0f)) - 60;
                                g.rate = std::exp2 ((float) semi / 12.0f);
                                g.len = (0.02f + p3 * 0.38f) * sr * (0.6f + 0.4f * rng.uni());
                                g.start = (float) bw - g.len * juce::jmax (0.0f, g.rate - 1.0f) - 64.0f - rng.uni() * sr * 0.8f;
                                const float pan = rng.bi();
                                g.gl = std::sqrt (0.5f - 0.5f * pan); g.gr = std::sqrt (0.5f + 0.5f * pan);
                                g.amp = 0.5f + 0.5f * rng.uni(); g.t = 0; g.on = true;
                                break;
                            }
                    float a = 0, b = 0;
                    for (auto& g : sg)
                    {
                        if (! g.on) continue;
                        const float e = fsin (0.5f * g.t / g.len);
                        const float pos = g.start + g.t * g.rate;
                        a += readBuf (bufL, pos) * e * e * g.amp * g.gl;
                        b += readBuf (bufR, pos) * e * e * g.amp * g.gr;
                        g.t += 1.0f; if (g.t >= g.len) g.on = false;
                    }
                    wl[i] = a * 0.7f; wr[i] = b * 0.7f;
                }
                break;
            }
            default:
                return;
        }

        for (int i = 0; i < n; ++i)
        {
            L[i] += (wl[i] - L[i]) * mix;
            R[i] += (wr[i] - R[i]) * mix;
        }
    }
};
} // namespace dado
