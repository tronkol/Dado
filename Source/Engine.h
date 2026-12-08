#pragma once
#include "Generator.h"
#include "Fx.h"

namespace dado
{
struct Env
{
    enum { Idle, Att, Dec, Sus, Rel } st = Idle;
    float v = 0, aInc = 0.01f, dCoef = 0.999f, sus = 0.5f, rCoef = 0.999f;
    void set (float a, float d, float s, float r, float sr)
    {
        aInc = 1.0f / (juce::jmax (0.0003f, a) * sr);
        dCoef = std::exp (-4.6f / (juce::jmax (0.005f, d) * sr));
        sus = s;
        rCoef = std::exp (-4.6f / (juce::jmax (0.003f, r) * sr));
    }
    void on() { st = Att; }
    void off() { if (st != Idle) st = Rel; }
    inline float tick()
    {
        switch (st)
        {
            case Att: v += aInc; if (v >= 1.0f) { v = 1.0f; st = Dec; } break;
            case Dec: v = sus + (v - sus) * dCoef; if (v - sus < 1.0e-4f) st = Sus; break;
            case Sus: v = sus; if (sus <= 0.0001f) { v = 0; st = Idle; } break;
            case Rel: v *= rCoef; if (v < 1.0e-5f) { v = 0; st = Idle; } break;
            default: break;
        }
        return v;
    }
};

struct VoiceCtl
{
    bool on[kGens] {}; int algo[kGens] {};
    float pitchOff[kGens] {}, fine[kGens] {}, level[kGens] {}, chaos[kGens] {}, color[kGens] {}, panL[kGens] {}, panR[kGens] {};
    float drift[kGens] {}, quant = 1;
    float att = 0.01f, dec = 0.3f, sus = 0.6f, rel = 0.5f;
    float cutHz = 2000, reso = 0.2f, fEnv = 0.3f, fDecay = 0.4f, fKey = 0.5f, fRand = 0.1f, fVel = 0.3f, cutMod = 0; int fType = 0;
    float velSens = 0.5f;
};

struct Voice
{
    bool active = false, seqNote = false, released = false;
    int note = 60, src = -1, gateLeft = 0; float vel = 1; uint64_t age = 0;
    Generator gen[kGens];
    float driftOff[kGens] {}, wander[kGens] {}, wanderT[kGens] {};
    float aMul = 1, dMul = 1, rMul = 1, cutRand = 0, fe = 0;
    Env amp; Svf filt[2];
    Rng rng;
    float sr = 48000.0f;

    void prepare (float s, const Scale* sc) { sr = s; for (auto& g : gen) g.prepare (s, sc); }

    void start (int n, int srcKey, float velocity, bool fromSeq, int gate, uint64_t seed, uint64_t ageStamp, const VoiceCtl& c, const Scale& sc)
    {
        rng.seedWith (seed);
        const bool wasActive = active && amp.v > 0.001f;
        active = true; released = false; note = n; src = srcKey; vel = velocity; seqNote = fromSeq; gateLeft = gate; age = ageStamp;
        for (int g = 0; g < kGens; ++g)
        {
            gen[g].noteOn (rng.next(), (float) n);
            driftOff[g] = 0;
            if (rng.uni() < c.drift[g])
            {
                const int mx = 1 + (int) (c.drift[g] * 6.0f);
                const int steps = rng.between (-mx, mx);
                driftOff[g] = (float) (sc.degree (n, steps) - n);
            }
            wander[g] = wanderT[g] = 0;
        }
        cutRand = rng.bi();
        fe = 1.0f;
        if (! wasActive) { amp.v = 0; filt[0].reset(); filt[1].reset(); }
        amp.on();
    }

    void setEnvRandom (float amount)
    {
        aMul = std::exp2 (rng.bi() * amount * 1.5f);
        dMul = std::exp2 (rng.bi() * amount * 1.5f);
        rMul = std::exp2 (rng.bi() * amount * 1.5f);
    }

    void release() { if (! released) { released = true; amp.off(); } }

    // adds into L/R
    void render (float* L, float* R, int n, const VoiceCtl& c, const Scale& sc)
    {
        if (! active) return;
        if (seqNote && ! released) { gateLeft -= n; if (gateLeft <= 0) release(); }

        amp.set (c.att * aMul, c.dec * dMul, c.sus, c.rel * rMul, sr);
        float tl[kSub] {}, tr[kSub] {};

        for (int g = 0; g < kGens; ++g)
        {
            if (! c.on[g] || c.level[g] <= 0.0001f) continue;
            float m = (float) note + driftOff[g] + c.pitchOff[g];
            if (c.quant > 0.0f) { const float q = sc.quantizeF (m); m += (q - m) * c.quant; }
            if (rng.chance (0.04f)) wanderT[g] = rng.bi() * c.drift[g] * 0.45f;
            wander[g] += (wanderT[g] - wander[g]) * 0.03f;
            m += c.fine[g] + wander[g];
            m = juce::jlimit (-24.0f, 140.0f, m);
            auto& gg = gen[g];
            gg.setControl (c.algo[g], mtof (m), m, c.chaos[g], c.color[g]);
            const float ag = algoGain (c.algo[g]);
            const float gl = c.level[g] * c.panL[g] * ag, gr = c.level[g] * c.panR[g] * ag;
            for (int i = 0; i < n; ++i) { const float s = gg.tick(); tl[i] += s * gl; tr[i] += s * gr; }
        }

        // filter
        fe *= std::pow (std::exp (-4.6f / (juce::jmax (0.01f, c.fDecay) * sr)), (float) n);
        const float oct = c.fEnv * fe * 7.0f + c.fKey * ((float) note - 60.0f) / 12.0f + cutRand * c.fRand * 3.0f
                        + c.fVel * (vel - 1.0f) * 4.0f + c.cutMod;
        const float hz = juce::jlimit (20.0f, sr * 0.45f, c.cutHz * std::exp2 (oct));
        const float k = 2.0f - 1.94f * juce::jlimit (0.0f, 1.0f, c.reso);
        filt[0].setHz (hz, k, sr); filt[1].setHz (hz, k, sr);
        const float vg = (1.0f - c.velSens * (1.0f - vel)) * 0.5f;

        for (int i = 0; i < n; ++i)
        {
            float lo, bp, hi, a, b;
            filt[0].tick (tl[i], lo, bp, hi);
            a = c.fType == 0 ? lo : c.fType == 1 ? bp * k * 1.5f : c.fType == 2 ? hi : lo + hi;
            filt[1].tick (tr[i], lo, bp, hi);
            b = c.fType == 0 ? lo : c.fType == 1 ? bp * k * 1.5f : c.fType == 2 ? hi : lo + hi;
            const float e = amp.tick() * vg;
            L[i] += a * e; R[i] += b * e;
        }
        if (amp.st == Env::Idle) active = false;
    }
};

// Random modulation source
struct ChaosMod
{
    float ph = 0, a = 0, b = 0, out = 0, sm = 0, rateMul = 1;
    float lx = 1.0f, ly = 1.0f, lz = 20, lg = 0.4f;
    Rng rng;

    float advance (int shape, float rate, float slew, int n, float sr)
    {
        const float dtc = (float) n / sr;
        const float dph = rate * dtc * rateMul;
        ph += dph;
        const bool wrap = ph >= 1.0f;
        if (wrap) ph -= std::floor (ph);

        switch (shape)
        {
            case 0: // smooth
                if (wrap) { a = b; b = rng.bi(); }
                out = a + (b - a) * (0.5f - 0.5f * fsin (ph * 0.5f + 0.25f));
                break;
            case 1: if (wrap) b = rng.bi(); out = b; break;
            case 2:
            {
                out += rng.bi() * std::sqrt (dph) * 0.9f;
                if (out > 1) out = 2 - out; if (out < -1) out = -2 - out;
                break;
            }
            case 3:
            {
                float dt = juce::jmin (0.2f, dph * 4.0f); const int st = 1 + (int) (dt / 0.01f); dt /= (float) st;
                for (int i = 0; i < st; ++i)
                {
                    const float dx = 10 * (ly - lx), dy = lx * (28 - lz) - ly, dz = lx * ly - 2.6667f * lz;
                    lx += dx * dt; ly += dy * dt; lz += dz * dt;
                }
                if (! std::isfinite (lx)) { lx = 1.0f; ly = 1.0f; lz = 20; }
                out = juce::jlimit (-1.0f, 1.0f, lx / 20.0f);
                break;
            }
            case 4: if (wrap) { lg = 3.99f * lg * (1.0f - lg); lg = juce::jlimit (0.001f, 0.999f, lg); } out = lg * 2.0f - 1.0f; break;
            case 5: out = fsin (ph); break;
            case 6:
                if (rng.uni() < dph) out = rng.chance (0.5f) ? 1.0f : -1.0f;
                out *= std::exp (-dtc / juce::jmax (0.01f, 0.4f / juce::jmax (0.05f, rate)));
                break;
            default:
                if (wrap) { b = rng.chance (0.5f) ? 1.0f : -1.0f; rateMul = 0.5f + rng.uni(); }
                out = b;
                break;
        }
        const float st = slew * slew * 0.6f;
        const float coef = st <= 0.0001f ? 1.0f : 1.0f - std::exp (-dtc / st);
        sm += (out - sm) * coef;
        return sm;
    }
};

// Turing-machine style register
struct SeqReg
{
    float pitch[kReg] {}, gate[kReg] {}, vel[kReg] {}, len[kReg] {};
    int pos = -1;
    void fill (Rng& r) { for (int i = 0; i < kReg; ++i) { pitch[i] = r.uni(); gate[i] = r.uni(); vel[i] = r.uni(); len[i] = r.uni(); } pos = -1; }
};
} // namespace dado
