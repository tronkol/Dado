#pragma once
#include "Defs.h"

namespace dado
{
// One sound generator (16 algorithms). Control values are set every sub-block, tick() runs per sample.
struct Generator
{
    float sr = 48000.0f;
    Rng rng;
    const Scale* scale = nullptr;
    int algo = -1;
    float freq = 220.0f, chaos = 0.0f, color = 0.5f, midi = 57.0f, inc = 0.0f;

    double ph = 0.0;
    float dcX = 0, dcY = 0;
    float lp = 0, toneA = 0.1f, toneGain = 1.0f; bool toneHP = false;
    float burst = 1.0f, burstT = 1.0f;
    // pink / brown
    float pb[7] {}; float brown = 0;
    // velvet
    float velPh = 0, velNext = 1, velGain = 1, velRate = 100, velLp = 0;
    // crackle
    struct Res { float y1 = 0, y2 = 0, c = 0, r = 0; } res[4]; int resNext = 0; float crackProb = 0;
    // logistic
    float lx = 0.31f, lvals[17] {}; float lr = 3.8f;
    // lorenz
    float lzx = 0.1f, lzy = 0.0f, lzz = 20.0f;
    // rule
    uint32_t cells = 0; int ruleNo = 30, perCount = 0, perGen = 8; float ruleOut = 0, ruleA = 0.3f;
    // gendy
    float gA[24] {}, gD[24] {}; int gN = 12, gSeg = 0; float gPos = 0, gLen = 1, gScale = 1;
    // drift table
    float tab[2][257] {}; float xf = 0; int cur = 0; float morphRate = 0; int harm = 4;
    // partials
    float pAmp[16] {}, pTgt[16] {}, pPh[16] {}, pInh[16] {}, pW[16] {}; float pNorm = 1;
    // string
    std::vector<float> sbuf; int sw = 0; float slp = 0, sexLp = 0, sDamp = 0.5f, sFb = 0.996f, sDelay = 100;
    int exciteLeft = 0; float exciteAmp = 1;
    // reso noise
    Svf rf[3]; float rRatio[3] { 1, 1.5f, 2 }, rAmp[3] { 1, 0.6f, 0.4f }, rComp = 1;
    // fm
    float fmPh = 0, fmRat = 1, fmRatT = 1, fmPrev = 0, fmIndex = 1, fmFb = 0;
    // shards
    struct Grain { bool on = false; float ph = 0, inc = 0, pos = 0, len = 1, amp = 0; } gr[8]; float grainProb = 0, grainLenMul = 1;
    // bytebeat
    double bt = 0; int bForm = 0, bA = 3, bB = 5; float bLp = 0;

    void prepare (float sampleRate, const Scale* sc)
    {
        sr = sampleRate; scale = sc;
        sbuf.assign (8192, 0.0f);
    }

    void noteOn (uint64_t seed, float noteMidi)
    {
        rng.seedWith (seed);
        midi = noteMidi;
        ph = rng.uni();
        algo = -1;   // forces initAlgo() on the next setControl (with the right frequency)
    }

    void initAlgo()
    {
        dcX = dcY = 0; lp = 0; burst = burstT = 1;
        for (auto& p : pb) p = 0;
        brown = 0;
        velPh = 0; velNext = 1;
        for (auto& r : res) r = {};
        lx = 0.2f + 0.6f * rng.uni();
        for (auto& v : lvals) v = 0.5f;
        lzx = 0.1f + rng.bi(); lzy = rng.bi(); lzz = 20.0f + rng.bi() * 5.0f;
        cells = (uint32_t) rng.next(); if (cells == 0) cells = 1u; perCount = 0; ruleOut = 0;
        for (int i = 0; i < 24; ++i) { gA[i] = rng.bi(); gD[i] = 0.5f + rng.uni(); }
        gSeg = 0; gPos = 0; gLen = 1;
        harm = 1 + (int) (color * 31.0f);
        makeTable (tab[0]); makeTable (tab[1]); xf = 0; cur = 0;
        for (int k = 0; k < 16; ++k) { pAmp[k] = pTgt[k] = rng.uni(); pPh[k] = rng.uni(); pInh[k] = rng.bi(); }
        std::fill (sbuf.begin(), sbuf.end(), 0.0f); sw = 0; slp = sexLp = 0;
        exciteLeft = (int) (sr / juce::jmax (20.0f, freq)); exciteAmp = 1.0f;
        for (auto& f : rf) f.reset();
        rRatio[0] = 1.0f; rollReso (1); rollReso (2);
        fmPh = rng.uni(); fmPrev = 0;
        {
            static const float simple[] = { 1.0f, 2.0f, 0.5f, 3.0f };
            fmRat = fmRatT = simple[rng.range (4)];
        }
        for (auto& g : gr) g.on = false;
        bt = 0; bA = rng.between (1, 8); bB = rng.between (1, 7); bLp = 0;
    }

    void makeTable (float* t)
    {
        float amp[33], phs[33];
        const bool oddOnly = rng.chance (0.3f);
        for (int k = 1; k <= harm; ++k)
        {
            float a = std::pow (rng.uni(), 1.5f) / std::pow ((float) k, 0.8f);
            if (oddOnly && (k % 2 == 0)) a *= 0.1f;
            amp[k] = a; phs[k] = rng.uni();
        }
        amp[1] = juce::jmax (amp[1], 0.4f);
        float peak = 1.0e-6f;
        for (int i = 0; i < 256; ++i)
        {
            const float x = (float) i / 256.0f;
            float s = 0;
            for (int k = 1; k <= harm; ++k) s += amp[k] * fsin (x * (float) k + phs[k]);
            t[i] = s; peak = juce::jmax (peak, std::abs (s));
        }
        for (int i = 0; i < 256; ++i) t[i] /= peak;
        t[256] = t[0];
    }

    void rollReso (int i)
    {
        if (scale == nullptr) { rRatio[i] = 1.5f; return; }
        const int base = (int) std::floor (midi + 0.5f);
        const int deg = rng.between (1, 9);
        const int n = scale->degree (base, deg);
        rRatio[i] = std::exp2 ((float) (n - base) / 12.0f);
    }

    // per sub-block
    void setControl (int a, float hz, float m, float ch, float co)
    {
        freq = juce::jlimit (5.0f, sr * 0.45f, hz); midi = m; chaos = ch; color = co;
        if (a != algo) { algo = a; initAlgo(); }
        inc = freq / sr;

        switch (algo)
        {
            case aWhite: case aPink: case aBrown:
            {
                float fc;
                if (color < 0.5f) { fc = 120.0f * std::pow (160.0f, color * 2.0f); toneHP = false; toneGain = 1.0f + (0.5f - color) * 3.0f; }
                else              { fc = 20.0f * std::pow (150.0f, (color - 0.5f) * 2.0f); toneHP = true; toneGain = 1.0f + (color - 0.5f) * 1.5f; }
                toneA = 1.0f - std::exp (-kTwoPi * fc / sr);
                break;
            }
            case aVelvet:
                velRate = juce::jmin (sr * 0.4f, freq * std::exp2 (color * 6.0f));
                velGain = juce::jlimit (0.3f, 2.5f, std::sqrt (sr / velRate) * 0.2f);
                break;
            case aCrackle: crackProb = 2.0f * std::pow (1000.0f, color) / sr; break;
            case aLogistic: lr = 3.5f + color * 0.5f; break;
            case aRule:
            {
                static const int rules[] = { 90, 30, 45, 110, 150, 105, 73, 54 };
                ruleNo = rules[juce::jlimit (0, 7, (int) (color * 7.99f))];
                perGen = 1 + (int) ((1.0f - chaos) * (1.0f - chaos) * 63.0f);
                ruleA = 1.0f - std::exp (-kTwoPi * juce::jmin (12000.0f, freq * 10.0f) / sr);
                break;
            }
            case aGendy: gN = 4 + (int) (color * 20.0f); if (gSeg >= gN) gSeg = 0; break;
            case aDrift:
                morphRate = chaos < 0.01f ? 0.0f : 0.05f * std::pow (300.0f, chaos);
                harm = 1 + (int) (color * 31.0f);
                break;
            case aPartials:
            {
                const float tilt = 1.8f - color * 1.6f;
                float sum = 0;
                for (int k = 0; k < 16; ++k)
                {
                    pW[k] = std::pow ((float) (k + 1), -tilt);
                    sum += pW[k];
                    if (rng.chance (chaos * 0.15f)) pTgt[k] = rng.uni() * rng.uni();
                    pAmp[k] += (pTgt[k] - pAmp[k]) * (0.02f + chaos * 0.1f);
                }
                pNorm = 1.4f / juce::jmax (0.5f, sum);
                break;
            }
            case aString:
                sDelay = juce::jlimit (2.0f, 8100.0f, sr / freq * (1.0f + chaos * 0.004f * rng.bi()));
                sDamp = 0.12f + color * 0.85f;
                sFb = 0.990f + color * 0.0095f;
                break;
            case aReso:
            {
                const float q = 2.0f + color * color * 260.0f;
                const float k = 1.0f / q;
                for (int i = 0; i < 3; ++i) rf[i].setHz (freq * rRatio[i], k, sr);
                rComp = std::sqrt (q) * 0.9f;
                if (rng.chance (chaos * 0.04f)) rollReso (1 + rng.range (2));
                rAmp[1] = 0.25f + chaos * 0.5f; rAmp[2] = 0.15f + chaos * 0.45f;
                break;
            }
            case aFm:
            {
                static const float ratios[] = { 0.25f, 0.5f, 1, 1.5f, 2, 2.5f, 3, 3.5f, 4, 5, 6, 7, 1.414f, 2.718f, 3.1416f, 0.707f };
                fmIndex = color * 7.0f; fmFb = chaos * 0.7f;
                if (rng.chance (chaos * 0.03f)) fmRatT = ratios[rng.range (16)];
                fmRat += (fmRatT - fmRat) * 0.08f;
                break;
            }
            case aShards: grainProb = 3.0f * std::pow (60.0f, color) / sr; grainLenMul = 1.0f - color * 0.7f; break;
            case aByte:
                bForm = juce::jlimit (0, 7, (int) (color * 7.99f));
                if (rng.chance (chaos * 0.02f)) { bA = rng.between (1, 8); bB = rng.between (1, 7); }
                break;
            default: break;
        }
    }

    inline float dc (float x) { const float y = x - dcX + 0.995f * dcY; dcX = x; dcY = y; return y; }

    inline float tone (float x)
    {
        lp += toneA * (x - lp);
        return (toneHP ? (x - lp) : lp) * toneGain;
    }

    inline float bursts()
    {
        if (chaos > 0.001f)
        {
            if (rng.uni() < chaos * 0.0008f) burstT = 1.0f - chaos * rng.uni();
            burst += 0.003f * (burstT - burst);
            return burst * burst;
        }
        return 1.0f;
    }

    inline float advancePhase() { ph += inc; bool w = ph >= 1.0; if (w) ph -= 1.0; return w ? 1.0f : 0.0f; }

    inline float tick()
    {
        switch (algo)
        {
            case aWhite: return tone (rng.bi() * 0.6f) * bursts();
            case aPink:
            {
                const float w = rng.bi();
                pb[0] = 0.99886f * pb[0] + w * 0.0555179f; pb[1] = 0.99332f * pb[1] + w * 0.0750759f;
                pb[2] = 0.96900f * pb[2] + w * 0.1538520f; pb[3] = 0.86650f * pb[3] + w * 0.3104856f;
                pb[4] = 0.55000f * pb[4] + w * 0.5329522f; pb[5] = -0.7616f * pb[5] - w * 0.0168980f;
                const float p = pb[0] + pb[1] + pb[2] + pb[3] + pb[4] + pb[5] + pb[6] + w * 0.5362f;
                pb[6] = w * 0.115926f;
                return tone (p * 0.16f) * bursts();
            }
            case aBrown:
            {
                brown = (brown + 0.02f * rng.bi()) / 1.02f;
                return tone (brown * 3.2f) * bursts();
            }
            case aVelvet:
            {
                float out = 0;
                velPh += velRate / sr;
                if (velPh >= velNext)
                {
                    velPh -= velNext;
                    velNext = 1.0f + chaos * 0.9f * rng.bi();
                    const float sgn = rng.chance (chaos * 0.5f) ? -1.0f : 1.0f;
                    out = sgn * (1.0f - chaos * 0.5f * rng.uni()) * velGain;
                }
                velLp += 0.6f * (out - velLp);
                return dc (velLp) * 1.2f;
            }
            case aCrackle:
            {
                if (rng.uni() < crackProb)
                {
                    auto& r = res[resNext]; resNext = (resNext + 1) & 3;
                    const int n = scale ? scale->quantize ((int) std::floor (midi + rng.bi() * chaos * 24.0f + 0.5f)) : (int) midi;
                    const float w = kTwoPi * juce::jmin (sr * 0.4f, mtof ((float) n)) / sr;
                    const float tau = (0.02f + rng.uni() * 0.25f) * (1.0f - color * 0.6f);
                    const float rr = std::exp (-1.0f / (tau * sr));
                    r.c = 2.0f * rr * std::cos (w); r.r = rr * rr;
                    r.y1 += (0.3f + 0.7f * rng.uni()) * std::sin (w) * (rng.chance (0.5f) ? 1.0f : -1.0f);
                }
                float s = 0;
                for (auto& r : res) { const float y = r.c * r.y1 - r.r * r.y2; r.y2 = r.y1; r.y1 = flushDenorm (y); s += y; }
                return s * 0.6f;
            }
            case aLogistic:
            {
                if (advancePhase() > 0)
                {
                    float x = lvals[16];
                    for (int i = 0; i < 16; ++i) { lvals[i] = x; x = juce::jlimit (0.0001f, 0.9999f, lr * x * (1.0f - x)); }
                    lx = x;
                    lvals[16] = chaos * x + (1.0f - chaos) * 0.31f;
                }
                const float fi = (float) ph * 16.0f; const int i = juce::jlimit (0, 15, (int) fi); const float f = fi - (float) i;
                const float v = lvals[i] + f * (lvals[i + 1] - lvals[i]);
                return dc (v * 2.0f - 1.0f) * 0.8f;
            }
            case aLorenz:
            {
                advancePhase();
                float dt = inc * 0.9f; int steps = 1 + (int) (dt / 0.008f); dt /= (float) steps;
                const float rho = 28.0f;
                for (int s = 0; s < steps; ++s)
                {
                    const float dx = 10.0f * (lzy - lzx), dy = lzx * (rho - lzz) - lzy, dz = lzx * lzy - (8.0f / 3.0f) * lzz;
                    lzx += dx * dt; lzy += dy * dt; lzz += dz * dt;
                }
                if (! std::isfinite (lzx) || std::abs (lzx) > 100.0f) { lzx = 0.1f; lzy = 0; lzz = 20; }
                const float raw = lzx / 20.0f;
                const float s = fsin ((float) ph + chaos * 1.3f * raw);
                return dc (s * (1.0f - color) + raw * color) * 0.8f;
            }
            case aRule:
            {
                if (advancePhase() > 0 && ++perCount >= perGen)
                {
                    perCount = 0;
                    uint32_t nc = 0;
                    for (int i = 0; i < 32; ++i)
                    {
                        const int l = (cells >> ((i + 31) & 31)) & 1, c = (cells >> i) & 1, r = (cells >> ((i + 1) & 31)) & 1;
                        const int idx = (l << 2) | (c << 1) | r;
                        if ((ruleNo >> idx) & 1) nc |= (1u << i);
                    }
                    for (int i = 0; i < 32; ++i) if (rng.uni() < chaos * 0.03f) nc ^= (1u << i);
                    if (nc == 0 || nc == 0xffffffffu) nc = (uint32_t) rng.next() | 1u;
                    cells = nc;
                }
                const int bit = (cells >> juce::jlimit (0, 31, (int) (ph * 32.0))) & 1;
                ruleOut += ruleA * ((bit ? 1.0f : -1.0f) - ruleOut);
                return dc (ruleOut) * 0.55f;
            }
            case aGendy:
            {
                if (gSeg == 0 && gPos == 0)
                {
                    float sum = 0; for (int i = 0; i < gN; ++i) sum += gD[i];
                    gScale = (sr / freq) / juce::jmax (0.01f, sum);
                    gLen = juce::jmax (1.0f, gD[0] * gScale);
                }
                const int nx = (gSeg + 1) % gN;
                const float v = gA[gSeg] + (gA[nx] - gA[gSeg]) * (gPos / gLen);
                gPos += 1.0f;
                if (gPos >= gLen)
                {
                    auto mirror = [] (float x, float lo, float hi) { if (x > hi) x = 2 * hi - x; if (x < lo) x = 2 * lo - x; return juce::jlimit (lo, hi, x); };
                    gA[gSeg] = mirror (gA[gSeg] + rng.bi() * chaos * 0.3f, -1.0f, 1.0f);
                    gD[gSeg] = mirror (gD[gSeg] + rng.bi() * chaos * 0.35f, 0.25f, 1.75f);
                    gPos -= gLen; gSeg = nx;
                    if (gSeg == 0) gPos = 0;
                    else gLen = juce::jmax (1.0f, gD[gSeg] * gScale);
                }
                return dc (v) * 0.7f;
            }
            case aDrift:
            {
                advancePhase();
                if (morphRate > 0)
                {
                    xf += morphRate / sr;
                    if (xf >= 1.0f) { xf = 0; cur ^= 1; makeTable (tab[cur ^ 1]); }
                }
                const float fi = (float) ph * 256.0f; const int i = juce::jlimit (0, 255, (int) fi); const float f = fi - (float) i;
                const float a = tab[cur][i] + f * (tab[cur][i + 1] - tab[cur][i]);
                const float b = tab[cur ^ 1][i] + f * (tab[cur ^ 1][i + 1] - tab[cur ^ 1][i]);
                return (a + (b - a) * xf) * 0.6f;
            }
            case aPartials:
            {
                float s = 0;
                for (int k = 0; k < 16; ++k)
                {
                    const float rat = (float) (k + 1) * (1.0f + pInh[k] * chaos * 0.035f * std::sqrt ((float) (k + 1)));
                    const float pi = inc * rat;
                    if (pi > 0.45f) continue;
                    pPh[k] += pi; if (pPh[k] >= 1.0f) pPh[k] -= 1.0f;
                    s += pW[k] * pAmp[k] * fsin (pPh[k]);
                }
                return s * pNorm * 0.6f;
            }
            case aString:
            {
                const int n = (int) sbuf.size();
                float rp = (float) sw - sDelay; while (rp < 0) rp += (float) n;
                const int i0 = (int) rp; const float f = rp - (float) i0;
                const float y = sbuf[(size_t) i0] + f * (sbuf[(size_t) ((i0 + 1) % n)] - sbuf[(size_t) i0]);
                if (chaos > 0.001f && rng.uni() < chaos * 3.0f / sr) { exciteLeft = (int) sDelay; exciteAmp = 0.3f + 0.7f * rng.uni(); }
                float ex = 0;
                if (exciteLeft > 0) { --exciteLeft; const float e = rng.bi() * exciteAmp; sexLp += (0.2f + color * 0.8f) * (e - sexLp); ex = sexLp; }
                slp += sDamp * (y - slp);
                sbuf[(size_t) sw] = flushDenorm (slp * sFb + ex);
                sw = (sw + 1) % n;
                return y * 0.9f;
            }
            case aReso:
            {
                const float w = rng.bi();
                float s = 0;
                for (int i = 0; i < 3; ++i) s += rAmp[i] * rf[i].bp (w) * rf[i].k;
                return s * rComp * 0.8f;
            }
            case aFm:
            {
                advancePhase();
                fmPh += inc * fmRat; if (fmPh >= 1.0f) fmPh -= std::floor (fmPh);
                const float m = fsin (fmPh + fmFb * fmPrev * 0.3f);
                fmPrev = m;
                return fsin ((float) ph + fmIndex * 0.16f * m) * 0.7f;
            }
            case aShards:
            {
                if (rng.uni() < grainProb)
                {
                    for (auto& g : gr)
                        if (! g.on)
                        {
                            const int n = scale ? scale->quantize ((int) std::floor (midi + rng.bi() * chaos * 24.0f + 0.5f)) : (int) midi;
                            g.on = true; g.ph = rng.uni(); g.inc = juce::jmin (0.45f, mtof ((float) n) / sr);
                            g.pos = 0; g.len = juce::jmax (64.0f, (0.03f + rng.uni() * 0.25f) * sr * grainLenMul);
                            g.amp = 0.4f + 0.6f * rng.uni();
                            break;
                        }
                }
                float s = 0;
                for (auto& g : gr)
                {
                    if (! g.on) continue;
                    const float e = fsin (0.5f * g.pos / g.len); // sin(pi*x)
                    s += g.amp * e * e * fsin (g.ph);
                    g.ph += g.inc; if (g.ph >= 1.0f) g.ph -= 1.0f;
                    g.pos += 1.0f; if (g.pos >= g.len) g.on = false;
                }
                return s * 0.5f;
            }
            case aByte:
            {
                bt += (double) freq * 256.0 / (double) sr;
                if (bt > 1.0e12) bt = 0;
                const int64_t t = (int64_t) bt; const int64_t p = t >> 8;
                int64_t v = 0;
                switch (bForm)
                {
                    case 0: v = t & (t >> bA | 0x80); break;
                    case 1: v = t * (((p >> bA) & 7) | 1); break;
                    case 2: v = (t | (t >> bA)) ^ (p >> bB); break;
                    case 3: v = t ^ ((t >> bA) | (t >> bB)); break;
                    case 4: v = t * ((t >> bB) | (t >> bA)) >> 4; break;
                    case 5: v = t + (((p >> bA) & (t >> bB)) << 3); break;
                    case 6: v = (t >> ((p >> bB) & 3)) | (t ^ (p >> bA)); break;
                    default: v = t * ((((p >> bA) ^ (p >> bB)) & 5) | 2); break;
                }
                const float o = (float) ((v & 255) - 128) / 128.0f;
                bLp += 0.55f * (o - bLp);
                return dc (bLp) * 0.5f;
            }
            default: return 0.0f;
        }
    }
};
} // namespace dado
