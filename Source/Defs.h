#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <vector>
#include <cmath>
#include <atomic>
#include <cstdint>

namespace dado
{
constexpr int kGens = 3, kMods = 4, kSlots = 6, kVoices = 8, kReg = 32, kSub = 32;
constexpr float kPi = 3.14159265359f, kTwoPi = 6.28318530718f;

//==============================================================================
// Generator algorithms
enum Algo { aWhite, aPink, aBrown, aVelvet, aCrackle, aLogistic, aLorenz, aRule, aGendy,
            aDrift, aPartials, aString, aReso, aFm, aShards, aByte, kNumAlgos };

inline const juce::StringArray& algoNames()
{
    static juce::StringArray a { "WHITE", "PINK", "BROWN", "VELVET", "CRACKLE", "LOGISTIC", "LORENZ", "RULE 30",
                                 "GENDY", "DRIFT TABLE", "PARTIALS", "STRING", "RESO NOISE", "FM CHAOS", "SHARDS", "BYTEBEAT" };
    return a;
}
// loudness calibration per algorithm (measured with the render tool, target about -20 dBFS per voice)
inline float algoGain (int a)
{
    static const float g[] = { 1.4f, 1.9f, 2.7f, 2.8f, 0.8f, 1.45f, 1.2f, 0.9f, 1.1f, 1.5f, 5.0f, 3.5f, 4.5f, 0.75f, 1.4f, 1.3f };
    return g[juce::jlimit (0, kNumAlgos - 1, a)];
}
inline const char* algoChaosLabel (int a)
{
    static const char* l[] = { "BURSTS", "BURSTS", "BURSTS", "JITTER", "SPREAD", "CHAOS", "WARP", "EVOLVE",
                               "WALK", "MORPH", "DRIFT", "REPLUCK", "REROLL", "REROLL", "SPREAD", "MUTATE" };
    return l[juce::jlimit (0, kNumAlgos - 1, a)];
}
inline const char* algoColorLabel (int a)
{
    static const char* l[] = { "TONE", "TONE", "TONE", "DENSITY", "DENSITY", "SHAPE", "NOISE", "RULE",
                               "POINTS", "HARMONICS", "BRIGHT", "BRIGHT", "FOCUS", "INDEX", "DENSITY", "FORMULA" };
    return l[juce::jlimit (0, kNumAlgos - 1, a)];
}
inline const char* algoHint (int a)
{
    static const char* l[] = {
        "White noise. CHAOS = random volume bursts, TONE = dark <-> bright.",
        "Pink noise. CHAOS = random volume bursts, TONE = dark <-> bright.",
        "Brown noise. CHAOS = random volume bursts, TONE = dark <-> bright.",
        "Impulse train at the note pitch. JITTER moves it from a clean buzz to velvet noise.",
        "Random clicks ringing on scale notes. SPREAD = how far from the note, DENSITY = clicks per second.",
        "Logistic map drawn as a waveform. CHAOS lets it stop repeating, SHAPE = map parameter.",
        "Sine warped by a Lorenz attractor. WARP = depth, NOISE = raw attractor mix.",
        "Cellular automaton: each generation is one waveform cycle. EVOLVE = speed + mutations, RULE = automaton rule.",
        "Xenakis dynamic stochastic synthesis, pitch locked. WALK = random walk size, POINTS = breakpoints.",
        "Random wavetables that morph into new random wavetables. MORPH = speed, HARMONICS = complexity.",
        "16 partials with drifting amplitudes and inharmonic offsets. DRIFT = instability, BRIGHT = tilt.",
        "Plucked string with random excitation. REPLUCK = random re-plucks, BRIGHT = damping.",
        "Noise through resonators tuned to scale intervals. REROLL = interval changes, FOCUS = resonance.",
        "FM with random ratios. REROLL = ratio changes + feedback, INDEX = modulation depth.",
        "Grain cloud on scale notes. SPREAD = pitch range, DENSITY = grains per second.",
        "Bytebeat formulas clocked at the note pitch. MUTATE = random formula params, FORMULA = which one." };
    return l[juce::jlimit (0, kNumAlgos - 1, a)];
}

//==============================================================================
// Scales
struct ScaleDef { const char* name; std::vector<int> steps; };
inline const std::vector<ScaleDef>& scaleDefs()
{
    static std::vector<ScaleDef> s {
        { "CHROMATIC",    { 0,1,2,3,4,5,6,7,8,9,10,11 } },
        { "MAJOR",        { 0,2,4,5,7,9,11 } },
        { "MINOR",        { 0,2,3,5,7,8,10 } },
        { "DORIAN",       { 0,2,3,5,7,9,10 } },
        { "PHRYGIAN",     { 0,1,3,5,7,8,10 } },
        { "LYDIAN",       { 0,2,4,6,7,9,11 } },
        { "MIXOLYDIAN",   { 0,2,4,5,7,9,10 } },
        { "LOCRIAN",      { 0,1,3,5,6,8,10 } },
        { "HARM MINOR",   { 0,2,3,5,7,8,11 } },
        { "MEL MINOR",    { 0,2,3,5,7,9,11 } },
        { "PENTA MAJ",    { 0,2,4,7,9 } },
        { "PENTA MIN",    { 0,3,5,7,10 } },
        { "BLUES",        { 0,3,5,6,7,10 } },
        { "WHOLE TONE",   { 0,2,4,6,8,10 } },
        { "DIMINISHED",   { 0,2,3,5,6,8,9,11 } },
        { "HIRAJOSHI",    { 0,2,3,7,8 } },
        { "IN SEN",       { 0,1,5,7,10 } },
        { "PELOG",        { 0,1,3,7,8 } },
        { "HUNGARIAN",    { 0,2,3,6,7,8,11 } },
        { "DOUBLE HARM",  { 0,1,4,5,7,8,11 } },
        { "PROMETHEUS",   { 0,2,4,6,9,10 } },
        { "ENIGMATIC",    { 0,1,4,6,8,10,11 } },
        { "FIFTHS",       { 0,7 } },
        { "OCTAVES",      { 0 } } };
    return s;
}
inline juce::StringArray scaleNames() { juce::StringArray a; for (auto& d : scaleDefs()) a.add (d.name); return a; }
inline const juce::StringArray& noteNames()
{
    static juce::StringArray n { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    return n;
}
inline juce::String midiName (int m) { return noteNames()[((m % 12) + 12) % 12] + juce::String (m / 12 - 1); }

inline int floorDiv (int a, int b) { int q = a / b; if ((a % b != 0) && ((a < 0) != (b < 0))) --q; return q; }

struct Scale
{
    int root = 0, idx = 1;
    bool mask[12] {};
    int steps[12] {}; int n = 1;

    void set (int r, int s)
    {
        root = r; idx = juce::jlimit (0, (int) scaleDefs().size() - 1, s);
        auto& d = scaleDefs()[(size_t) idx].steps;
        n = (int) d.size();
        for (int i = 0; i < 12; ++i) mask[i] = false;
        for (int i = 0; i < n; ++i) { steps[i] = d[(size_t) i]; mask[d[(size_t) i]] = true; }
    }
    bool in (int m) const { return mask[(((m - root) % 12) + 12) % 12]; }
    int quantize (int m) const
    {
        for (int d = 0; d < 12; ++d) { if (in (m - d)) return m - d; if (in (m + d)) return m + d; }
        return m;
    }
    float quantizeF (float m) const { return (float) quantize ((int) std::floor (m + 0.5f)); }
    // move "deg" scale steps from (quantized) base note
    int degree (int base, int deg) const
    {
        const int b = quantize (base);
        const int rel = b - root;
        const int oct = floorDiv (rel, 12);
        const int pc = rel - oct * 12;
        int i = 0; for (int k = 0; k < n; ++k) if (steps[k] == pc) { i = k; break; }
        const int tot = i + deg;
        const int o2 = floorDiv (tot, n);
        const int j = tot - o2 * n;
        return root + 12 * (oct + o2) + steps[j];
    }
};

//==============================================================================
// Mods
inline const juce::StringArray& modShapeNames()
{
    static juce::StringArray a { "SMOOTH", "S&H", "DRUNK", "LORENZ", "LOGISTIC", "SINE", "DUST", "SQUARE" };
    return a;
}
enum ModDest { mdNone, mdPitchA, mdPitchB, mdPitchC, mdPitchAll, mdLevelA, mdLevelB, mdLevelC,
               mdChaosA, mdChaosB, mdChaosC, mdColorA, mdColorB, mdColorC, mdDriftAll,
               mdCutoff, mdReso, mdPan, mdDensity, mdGate, mdSlotBase, kNumDest = mdSlotBase + kSlots * 3 };
inline const juce::StringArray& modDestNames()
{
    static juce::StringArray a = []
    {
        juce::StringArray s { "NONE", "A PITCH", "B PITCH", "C PITCH", "ALL PITCH", "A LEVEL", "B LEVEL", "C LEVEL",
                              "A CHAOS", "B CHAOS", "C CHAOS", "A COLOR", "B COLOR", "C COLOR", "DRIFT",
                              "CUTOFF", "RESO", "PAN", "DENSITY", "GATE" };
        for (int i = 0; i < kSlots; ++i)
        {
            s.add ("FX" + juce::String (i + 1) + " P1");
            s.add ("FX" + juce::String (i + 1) + " P2");
            s.add ("FX" + juce::String (i + 1) + " MIX");
        }
        return s;
    }();
    return a;
}

//==============================================================================
// FX chain
enum FxType { fxFilter, fxScaleReso, fxComb, fxFormant, fxDrive, fxCrush, fxRing, fxDelay, fxReverb,
              fxStutter, fxWobble, fxGate, fxSpray, kNumFx };
inline const juce::StringArray& fxNames()
{
    static juce::StringArray a { "FILTER", "SCALE RESO", "COMB", "FORMANT", "DRIVE", "CRUSH", "RING",
                                 "DELAY", "REVERB", "STUTTER", "WOBBLE", "GATE", "SPRAY" };
    return a;
}
inline const char* fxShort (int t)
{
    static const char* l[] = { "FILT", "SRES", "COMB", "FORM", "DRIV", "CRSH", "RING", "DLY", "VERB", "STUT", "WOBL", "GATE", "SPRY" };
    return l[juce::jlimit (0, kNumFx - 1, t)];
}
inline const char* fxParamLabel (int t, int p)
{
    static const char* l[kNumFx][3] = {
        { "CUTOFF", "RESO", "MORPH" }, { "RATE", "RESO", "SPAN" }, { "NOTE", "FEEDBACK", "DAMP" },
        { "VOWEL", "SHIFT", "WANDER" }, { "DRIVE", "SHAPE", "TONE" }, { "BITS", "RATE", "JITTER" },
        { "NOTE", "HOP", "NOISE" }, { "TIME", "FEEDBACK", "RANDOM" }, { "SIZE", "DAMP", "CHAOS" },
        { "CHANCE", "LENGTH", "REVERSE" }, { "DEPTH", "RATE", "FLUTTER" }, { "RATE", "DENSITY", "SMOOTH" },
        { "DENSITY", "PITCH", "SIZE" } };
    return l[juce::jlimit (0, kNumFx - 1, t)][juce::jlimit (0, 2, p)];
}
inline const char* fxHint (int t)
{
    static const char* l[] = {
        "Multimode filter, MORPH goes LP > BP > HP.",
        "4 resonators that jump to random notes of the scale. RATE = how often, SPAN = octave range.",
        "Comb filter tuned to a scale note.",
        "Vowel filter with random wander.",
        "Saturation, SHAPE morphs tanh > hard > fold > rectify.",
        "Bitcrusher + sample-rate reduction with random hold jitter.",
        "Ring modulator hopping between scale notes.",
        "Ping-pong delay whose time wanders randomly at each repeat.",
        "8-line FDN reverb with chaotic modulation.",
        "Random beat repeats synced to tempo, with random reverse.",
        "Tape wobble and random flutter.",
        "Random trance gate synced to tempo.",
        "Granular spray: random grains of the recent past, pitched to scale intervals." };
    return l[juce::jlimit (0, kNumFx - 1, t)];
}

inline const juce::StringArray& rateNames()
{
    static juce::StringArray a { "1/1", "1/2", "1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32" };
    return a;
}
inline double rateBeats (int i)
{
    static const double b[] = { 4.0, 2.0, 1.0, 0.5, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125 };
    return b[juce::jlimit (0, 7, i)];
}

//==============================================================================
// ids
inline juce::String gid (int g, const char* n) { return juce::String ("g") + juce::String::charToString ((juce::juce_wchar) ('A' + g)) + "_" + n; }
inline juce::String mid (int m, const char* n) { return "m" + juce::String (m + 1) + "_" + n; }
inline juce::String sid (int s, const char* n) { return "c" + juce::String (s + 1) + "_" + n; }

//==============================================================================
// utilities
struct Rng
{
    uint64_t s = 0x9E3779B97F4A7C15ull;
    Rng() = default;
    explicit Rng (uint64_t seed) { seedWith (seed); }
    void seedWith (uint64_t x) { s = x ^ 0xA5A5A5A55A5A5A5Aull; for (int i = 0; i < 3; ++i) next(); }
    inline uint64_t next()
    {
        uint64_t z = (s += 0x9E3779B97F4A7C15ull);
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
        return z ^ (z >> 31);
    }
    inline float uni() { return (float) (next() >> 40) * (1.0f / 16777216.0f); }
    inline float bi() { return uni() * 2.0f - 1.0f; }
    inline int range (int n) { return n <= 1 ? 0 : (int) (uni() * (float) n) % n; }
    inline int between (int lo, int hi) { return lo + range (hi - lo + 1); }
    inline bool chance (float p) { return uni() < p; }
};

struct SinTab
{
    float t[4097];
    SinTab() { for (int i = 0; i <= 4096; ++i) t[i] = (float) std::sin (2.0 * 3.14159265358979 * i / 4096.0); }
};
inline const SinTab gSinTab;
inline float fsin (float ph)    // ph in cycles
{
    ph -= std::floor (ph);
    const float x = ph * 4096.0f;
    int i = (int) x; if (i > 4095) i = 4095;
    const float f = x - (float) i;
    return gSinTab.t[i] + f * (gSinTab.t[i + 1] - gSinTab.t[i]);
}
inline float mtof (float m) { return 440.0f * std::exp2 ((m - 69.0f) / 12.0f); }

struct Svf
{
    float ic1 = 0, ic2 = 0, a1 = 1, a2 = 0, a3 = 0, k = 1;
    void set (float g, float kk) { k = kk; a1 = 1.0f / (1.0f + g * (g + k)); a2 = g * a1; a3 = g * a2; }
    void setHz (float hz, float kk, float sr) { set (std::tan (kPi * juce::jlimit (10.0f, sr * 0.45f, hz) / sr), kk); }
    inline void tick (float x, float& lp, float& bp, float& hp)
    {
        const float v3 = x - ic2;
        const float v1 = a1 * ic1 + a2 * v3;
        const float v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.0f * v1 - ic1; ic2 = 2.0f * v2 - ic2;
        lp = v2; bp = v1; hp = x - k * v1 - v2;
    }
    inline float bp (float x) { float l, b, h; tick (x, l, b, h); return b; }
    void reset() { ic1 = ic2 = 0; }
};

inline float flushDenorm (float x) { return std::abs (x) < 1.0e-15f ? 0.0f : x; }
} // namespace dado
