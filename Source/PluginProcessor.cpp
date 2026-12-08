#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace dado;

//==============================================================================
juce::AudioProcessorValueTreeState::ParameterLayout DadoProcessor::createLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> v;
    auto F = [&] (const juce::String& id, const juce::String& name, float lo, float hi, float def, float centre = -1.0f, const juce::String& unit = {})
    {
        juce::NormalisableRange<float> r (lo, hi);
        if (centre > 0) r.setSkewForCentre (centre);
        v.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { id, 1 }, name, r, def,
                                                                  juce::AudioParameterFloatAttributes().withLabel (unit)));
    };
    auto C = [&] (const juce::String& id, const juce::String& name, const juce::StringArray& ch, int def)
    { v.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { id, 1 }, name, ch, def)); };
    auto B = [&] (const juce::String& id, const juce::String& name, bool def)
    { v.push_back (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { id, 1 }, name, def)); };
    auto I = [&] (const juce::String& id, const juce::String& name, int lo, int hi, int def)
    { v.push_back (std::make_unique<juce::AudioParameterInt> (juce::ParameterID { id, 1 }, name, lo, hi, def)); };

    F ("entropy", "Entropy", 0, 1, 0.5f);
    F ("out", "Output", -36, 6, 0, -1, "dB");
    F ("width", "Width", 0, 2, 1);
    I ("seed", "Seed", 1, 9999, 1234);
    B ("seedLock", "Seed Lock", false);
    F ("velSens", "Velocity", 0, 1, 0.5f);

    const int defAlgo[3] = { aDrift, aGendy, aCrackle };
    const float defLvl[3] = { 0.8f, 0.45f, 0.5f };
    for (int g = 0; g < kGens; ++g)
    {
        const juce::String n = juce::String::charToString ((juce::juce_wchar) ('A' + g)) + " ";
        B (gid (g, "on"), n + "On", g < 2);
        C (gid (g, "algo"), n + "Algorithm", algoNames(), defAlgo[g]);
        I (gid (g, "oct"), n + "Octave", -3, 3, g == 1 ? -1 : 0);
        I (gid (g, "semi"), n + "Semitone", -12, 12, 0);
        F (gid (g, "fine"), n + "Fine", -100, 100, g == 1 ? 7.0f : 0.0f, -1, "ct");
        F (gid (g, "level"), n + "Level", 0, 1, defLvl[g]);
        F (gid (g, "chaos"), n + "Chaos", 0, 1, 0.3f);
        F (gid (g, "color"), n + "Color", 0, 1, 0.5f);
        F (gid (g, "drift"), n + "Drift", 0, 1, 0.15f);
        F (gid (g, "pan"), n + "Pan", -1, 1, g == 0 ? 0.0f : (g == 1 ? -0.4f : 0.4f));
    }

    C ("fType", "Filter Type", { "LP", "BP", "HP", "NOTCH" }, 0);
    F ("fCut", "Cutoff", 20, 20000, 2400, 1000, "Hz");
    F ("fReso", "Resonance", 0, 1, 0.25f);
    F ("fEnv", "Filter Env", -1, 1, 0.35f);
    F ("fDecay", "Filter Decay", 0.01f, 4, 0.35f, 0.4f, "s");
    F ("fKey", "Key Track", 0, 1, 0.5f);
    F ("fRand", "Cutoff Random", 0, 1, 0.2f);
    F ("fVel", "Velocity > Cutoff", 0, 1, 0.3f);

    F ("aAtt", "Attack", 0.0005f, 5, 0.004f, 0.15f, "s");
    F ("aDec", "Decay", 0.01f, 8, 0.4f, 0.6f, "s");
    F ("aSus", "Sustain", 0, 1, 0.35f);
    F ("aRel", "Release", 0.005f, 10, 0.6f, 0.8f, "s");
    F ("aRand", "Envelope Random", 0, 1, 0.25f);

    B ("seqOn", "Dice Sequencer", true);
    C ("seqMode", "Sequencer Mode", { "HOST", "FREE", "HOLD" }, 0);
    C ("seqRate", "Rate", rateNames(), 5);
    F ("seqDensity", "Density", 0, 1, 0.55f);
    F ("seqLock", "Lock", 0, 1, 0.6f);
    I ("seqLength", "Length", 2, 32, 16);
    I ("seqRange", "Range", 1, 5, 2);
    I ("seqBase", "Base Octave", 0, 7, 3);
    F ("seqSwing", "Swing", 0, 0.75f, 0.0f);
    F ("seqBpm", "Internal BPM", 40, 240, 112, -1, "bpm");
    F ("seqGate", "Gate", 0.05f, 1, 0.55f);
    F ("seqGateRnd", "Gate Random", 0, 1, 0.35f);
    F ("seqVelRnd", "Velocity Random", 0, 1, 0.4f);
    F ("seqChord", "Chord", 0, 1, 0.1f);
    F ("seqRatchet", "Ratchet", 0, 1, 0.08f);
    F ("midiRnd", "MIDI Random", 0, 1, 0.0f);

    {
        juce::StringArray roots; for (auto& s : noteNames()) roots.add (s);
        C ("root", "Root", roots, 9);
    }
    C ("scale", "Scale", scaleNames(), 11);
    F ("quant", "Quantize", 0, 1, 1);

    const int defShape[4] = { 0, 1, 2, 3 };
    const float defRate[4] = { 0.3f, 1.5f, 0.4f, 0.15f };
    const int defDest[4] = { mdCutoff, mdColorA, mdSlotBase + 3, mdPan };
    const float defAmt[4] = { 0.25f, 0.2f, 0.3f, 0.5f };
    for (int m = 0; m < kMods; ++m)
    {
        const juce::String n = "Mod " + juce::String (m + 1) + " ";
        C (mid (m, "shape"), n + "Shape", modShapeNames(), defShape[m]);
        F (mid (m, "rate"), n + "Rate", 0.01f, 40, defRate[m], 1.0f, "Hz");
        C (mid (m, "dest"), n + "Destination", modDestNames(), defDest[m]);
        F (mid (m, "amt"), n + "Amount", -1, 1, defAmt[m]);
        F (mid (m, "slew"), n + "Slew", 0, 1, 0.1f);
    }

    const int defType[6] = { fxDrive, fxScaleReso, fxFilter, fxDelay, fxReverb, fxStutter };
    const bool defOn[6] = { true, true, false, true, true, false };
    const float d1[6] = { 0.25f, 0.3f, 0.7f, 0.45f, 0.6f, 0.3f }, d2[6] = { 0.1f, 0.5f, 0.2f, 0.4f, 0.4f, 0.4f },
                d3[6] = { 0.7f, 0.5f, 0.0f, 0.3f, 0.3f, 0.3f }, dm[6] = { 1.0f, 0.35f, 1.0f, 0.25f, 0.3f, 1.0f };
    for (int s = 0; s < kSlots; ++s)
    {
        const juce::String n = "FX " + juce::String (s + 1) + " ";
        B (sid (s, "on"), n + "On", defOn[s]);
        C (sid (s, "type"), n + "Type", fxNames(), defType[s]);
        F (sid (s, "p1"), n + "P1", 0, 1, d1[s]);
        F (sid (s, "p2"), n + "P2", 0, 1, d2[s]);
        F (sid (s, "p3"), n + "P3", 0, 1, d3[s]);
        F (sid (s, "mix"), n + "Mix", 0, 1, dm[s]);
    }
    return { v.begin(), v.end() };
}

//==============================================================================
DadoProcessor::DadoProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "DADO", createLayout())
{
    auto g = [this] (const juce::String& id) { auto* a = apvts.getRawParameterValue (id); jassert (a != nullptr); return a; };
    p.entropy = g ("entropy"); p.out = g ("out"); p.width = g ("width"); p.seed = g ("seed"); p.seedLock = g ("seedLock"); p.velSens = g ("velSens");
    for (int i = 0; i < kGens; ++i)
    {
        p.gOn[i] = g (gid (i, "on")); p.gAlgo[i] = g (gid (i, "algo")); p.gOct[i] = g (gid (i, "oct")); p.gSemi[i] = g (gid (i, "semi"));
        p.gFine[i] = g (gid (i, "fine")); p.gLevel[i] = g (gid (i, "level")); p.gChaos[i] = g (gid (i, "chaos"));
        p.gColor[i] = g (gid (i, "color")); p.gDrift[i] = g (gid (i, "drift")); p.gPan[i] = g (gid (i, "pan"));
    }
    p.fType = g ("fType"); p.fCut = g ("fCut"); p.fReso = g ("fReso"); p.fEnv = g ("fEnv"); p.fDecay = g ("fDecay");
    p.fKey = g ("fKey"); p.fRand = g ("fRand"); p.fVel = g ("fVel");
    p.aAtt = g ("aAtt"); p.aDec = g ("aDec"); p.aSus = g ("aSus"); p.aRel = g ("aRel"); p.aRand = g ("aRand");
    p.seqOn = g ("seqOn"); p.seqMode = g ("seqMode"); p.seqRate = g ("seqRate"); p.seqDensity = g ("seqDensity"); p.seqLock = g ("seqLock");
    p.seqLength = g ("seqLength"); p.seqRange = g ("seqRange"); p.seqBase = g ("seqBase"); p.seqSwing = g ("seqSwing"); p.seqBpm = g ("seqBpm");
    p.seqGate = g ("seqGate"); p.seqGateRnd = g ("seqGateRnd"); p.seqVelRnd = g ("seqVelRnd"); p.seqChord = g ("seqChord");
    p.seqRatchet = g ("seqRatchet"); p.midiRnd = g ("midiRnd");
    p.root = g ("root"); p.scale = g ("scale"); p.quant = g ("quant");
    for (int m = 0; m < kMods; ++m)
    { p.mShape[m] = g (mid (m, "shape")); p.mRate[m] = g (mid (m, "rate")); p.mDest[m] = g (mid (m, "dest")); p.mAmt[m] = g (mid (m, "amt")); p.mSlew[m] = g (mid (m, "slew")); }
    for (int s = 0; s < kSlots; ++s)
    { p.cOn[s] = g (sid (s, "on")); p.cType[s] = g (sid (s, "type")); p.cP1[s] = g (sid (s, "p1")); p.cP2[s] = g (sid (s, "p2")); p.cP3[s] = g (sid (s, "p3")); p.cMix[s] = g (sid (s, "mix")); }

    for (auto& n : uiNotes) n = -1;
    for (int i = 0; i < kReg; ++i) { uiRegPitch[i] = 0; uiRegGate[i] = 0; }
    for (auto& m : uiModHist) for (auto& x : m) x = 0;

    rngMaster.seedWith ((uint64_t) juce::Time::getHighResolutionTicks());
    reg.fill (rngMaster);
    for (int m = 0; m < kMods; ++m) { mods[m].rng.seedWith (0x51ED + (uint64_t) m * 977); mods[m].b = mods[m].rng.bi(); }
    scale.set (9, 11);
}

bool DadoProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto& o = l.getMainOutputChannelSet();
    return o == juce::AudioChannelSet::stereo() || o == juce::AudioChannelSet::mono();
}

void DadoProcessor::prepareToPlay (double sampleRate, int)
{
    sr = sampleRate; uiSr = (float) sr;
    for (auto& v : voices) { v.prepare ((float) sr, &scale); v.active = false; }
    for (int s = 0; s < kSlots; ++s) slots[s].prepare ((float) sr, 0xC0FFEEull + (uint64_t) s * 7919);
    seqCounter = 0; lastHostStep = -1; held.clear(); ratchet = {};
    events.reserve (512);
}

//==============================================================================
void DadoProcessor::reseed()
{
    const int s = (int) p.seed->load();
    rngMaster.seedWith ((uint64_t) s * 2654435761ull + 17);
    reg.fill (rngMaster);
    seqCounter = 0; stepIndex = 0;
    for (int m = 0; m < kMods; ++m) { mods[m].rng.seedWith ((uint64_t) s * 31 + (uint64_t) m); mods[m].b = mods[m].rng.bi(); }
}

void DadoProcessor::startNote (int note, float vel, bool fromSeq, int gateSamples, int srcKey, const VoiceCtl& c)
{
    note = juce::jlimit (0, 127, note);
    Voice* best = nullptr;
    for (auto& v : voices) if (! v.active) { best = &v; break; }
    if (best == nullptr)
    {
        float lowest = 10.0f;
        for (auto& v : voices) if (v.released && v.amp.v < lowest) { lowest = v.amp.v; best = &v; }
    }
    if (best == nullptr)
    {
        uint64_t oldest = UINT64_MAX;
        for (auto& v : voices) if (v.age < oldest) { oldest = v.age; best = &v; }
    }
    best->start (note, srcKey, vel, fromSeq, gateSamples, rngMaster.next(), ++ageCounter, c, scale);
    best->setEnvRandom (p.aRand->load());
}

void DadoProcessor::doStep (int stepSamples, const VoiceCtl& c, float densMod, float gateMod)
{
    const float E = p.entropy->load() * 2.0f;
    const int len = juce::jlimit (2, kReg, (int) p.seqLength->load());
    reg.pos = (reg.pos + 1) % len;
    const int i = reg.pos;
    const float lockE = juce::jlimit (0.0f, 1.0f, 1.0f - (1.0f - p.seqLock->load()) * E);
    if (rngMaster.uni() > lockE) { reg.pitch[i] = rngMaster.uni(); reg.gate[i] = rngMaster.uni(); }
    if (rngMaster.uni() > lockE) { reg.vel[i] = rngMaster.uni(); reg.len[i] = rngMaster.uni(); }

    const bool holdMode = (int) p.seqMode->load() == 2;
    if (holdMode && held.empty()) return;
    const float dens = juce::jlimit (0.0f, 1.0f, p.seqDensity->load() + densMod);
    if (reg.gate[i] >= dens) return;

    const int base = holdMode ? held.back() : (int) p.root->load() + 12 * ((int) p.seqBase->load() + 1);
    const int span = juce::jmax (1, (int) p.seqRange->load() * scale.n);
    const int deg = juce::jlimit (0, span - 1, (int) (reg.pitch[i] * (float) span));
    const int note = scale.degree (base, deg);
    const float vel = 1.0f - p.seqVelRnd->load() * reg.vel[i] * 0.85f;
    const float gate = juce::jlimit (0.03f, 1.5f, p.seqGate->load() + gateMod);
    int gLen = (int) ((float) stepSamples * gate * (1.0f - p.seqGateRnd->load() * reg.len[i] * 0.9f));
    gLen = juce::jmax ((int) (0.004 * sr), gLen);

    int notes[3] { note, 0, 0 }; int nn = 1;
    const float ch = p.seqChord->load();
    if (rngMaster.uni() < ch) { notes[nn++] = scale.degree (note, 2); if (rngMaster.uni() < ch * 0.7f) notes[nn++] = scale.degree (note, 4); }

    if (rngMaster.uni() < p.seqRatchet->load())
    {
        const int r = rngMaster.between (2, 4);
        ratchet.left = r - 1; ratchet.interval = juce::jmax (16, stepSamples / r); ratchet.counter = ratchet.interval;
        ratchet.nn = nn; for (int k = 0; k < nn; ++k) ratchet.notes[k] = notes[k];
        ratchet.vel = vel * 0.85f; ratchet.gate = juce::jmax (16, juce::jmin (gLen, ratchet.interval - 8));
        gLen = ratchet.gate;
    }
    for (int k = 0; k < nn; ++k) startNote (notes[k], vel, true, gLen, -1, c);
    uiSeqFlash.fetch_add (1);
}

//==============================================================================
void DadoProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals nd;
    const int N = buffer.getNumSamples();
    buffer.clear();
    if (N <= 0) return;
    float* outL = buffer.getWritePointer (0);
    float* outR = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : nullptr;

    // host
    double bpm = p.seqBpm->load(), ppq = 0; bool playing = false, hasPpq = false, hasHost = false;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            hasHost = true;
            if (auto b = pos->getBpm()) bpm = *b;
            playing = pos->getIsPlaying();
            if (auto q = pos->getPpqPosition()) { ppq = *q; hasPpq = true; }
        }
    bpm = juce::jlimit (20.0, 400.0, bpm);
    if (wrapperType == wrapperType_Standalone) hasHost = false;

    scale.set ((int) p.root->load(), (int) p.scale->load());

    const int seedNow = (int) p.seed->load();
    const bool seedLock = p.seedLock->load() > 0.5f;
    const float seqOnF = p.seqOn->load();
    if (seedNow != lastSeed) { lastSeed = seedNow; reseed(); }
    else if (seedLock && ((playing && ! wasPlaying) || (seqOnF > 0.5f && lastSeqOn < 0.5f))) reseed();
    wasPlaying = playing; lastSeqOn = seqOnF;

    events.clear();
    for (const auto meta : midi) events.emplace_back (meta.samplePosition, meta.getMessage());
    size_t ev = 0;

    const float E = p.entropy->load() * 2.0f;
    const int mode = (int) p.seqMode->load();
    const bool seqOn = seqOnF > 0.5f;
    const double stepBeats = rateBeats ((int) p.seqRate->load());
    const int stepSamples = juce::jmax (16, (int) (stepBeats * 60.0 / bpm * sr));
    const float swing = p.seqSwing->load();
    const bool hostSync = (mode == 0) && hasHost;
    uiSeqRunning = seqOn && (! hostSync || playing) && ! (mode == 2 && held.empty()) ? 1 : 0;

    const float outTarget = juce::Decibels::decibelsToGain (p.out->load());
    const float width = p.width->load();
    float peakL = 0, peakR = 0; bool clipped = false;

    for (int start = 0; start < N; start += kSub)
    {
        const int n = juce::jmin (kSub, N - start);

        // ---- mods
        float mv[kNumDest] {};
        for (int m = 0; m < kMods; ++m)
        {
            const float val = mods[m].advance ((int) p.mShape[m]->load(), p.mRate[m]->load(), p.mSlew[m]->load(), n, (float) sr);
            const int d = (int) p.mDest[m]->load();
            if (d > 0 && d < kNumDest) mv[d] += val * p.mAmt[m]->load() * E;
        }
        modHistCounter += n;
        if (modHistCounter >= (int) (sr / 40.0))
        {
            modHistCounter = 0;
            const int w = (uiModW.load() + 1) & 127;
            for (int m = 0; m < kMods; ++m) uiModHist[m][w] = mods[m].sm;
            uiModW = w;
        }

        // ---- voice control
        VoiceCtl c;
        for (int g = 0; g < kGens; ++g)
        {
            c.on[g] = p.gOn[g]->load() > 0.5f;
            c.algo[g] = (int) p.gAlgo[g]->load();
            c.pitchOff[g] = p.gOct[g]->load() * 12.0f + p.gSemi[g]->load() + (mv[mdPitchA + g] + mv[mdPitchAll]) * 12.0f;
            c.fine[g] = p.gFine[g]->load() / 100.0f;
            c.level[g] = juce::jlimit (0.0f, 1.5f, p.gLevel[g]->load() * (1.0f + mv[mdLevelA + g]));
            c.chaos[g] = juce::jlimit (0.0f, 1.0f, p.gChaos[g]->load() * E + mv[mdChaosA + g]);
            c.color[g] = juce::jlimit (0.0f, 1.0f, p.gColor[g]->load() + mv[mdColorA + g]);
            c.drift[g] = juce::jlimit (0.0f, 1.0f, p.gDrift[g]->load() * E + mv[mdDriftAll]);
            const float pan = juce::jlimit (-1.0f, 1.0f, p.gPan[g]->load() + mv[mdPan]);
            c.panL[g] = std::cos ((pan + 1.0f) * kPi * 0.25f) * 1.414f;
            c.panR[g] = std::sin ((pan + 1.0f) * kPi * 0.25f) * 1.414f;
        }
        c.quant = p.quant->load();
        c.att = p.aAtt->load(); c.dec = p.aDec->load(); c.sus = p.aSus->load(); c.rel = p.aRel->load();
        c.fType = (int) p.fType->load(); c.cutHz = p.fCut->load(); c.reso = juce::jlimit (0.0f, 1.0f, p.fReso->load() + mv[mdReso]);
        c.fEnv = p.fEnv->load(); c.fDecay = p.fDecay->load(); c.fKey = p.fKey->load(); c.fRand = p.fRand->load() * juce::jmin (1.0f, E);
        c.fVel = p.fVel->load(); c.cutMod = mv[mdCutoff] * 5.0f; c.velSens = p.velSens->load();

        // ---- MIDI
        while (ev < events.size() && events[ev].first < start + n)
        {
            const auto& msg = events[ev].second; ++ev;
            if (msg.isNoteOn())
            {
                uiMidiFlash.fetch_add (1);
                const int key = msg.getNoteNumber();
                if (seqOn && mode == 2)
                {
                    held.erase (std::remove (held.begin(), held.end(), key), held.end());
                    held.push_back (key);
                    continue;
                }
                int nn = key;
                if (rngMaster.uni() < p.midiRnd->load() * juce::jmin (1.0f, E))
                {
                    if (rngMaster.chance (0.35f)) nn += rngMaster.chance (0.5f) ? 12 : -12;
                    else { int st = rngMaster.between (1, 3); if (rngMaster.chance (0.5f)) st = -st; nn = scale.degree (key, st); }
                }
                startNote (nn, msg.getFloatVelocity(), false, 0, key, c);
            }
            else if (msg.isNoteOff())
            {
                const int key = msg.getNoteNumber();
                held.erase (std::remove (held.begin(), held.end(), key), held.end());
                for (auto& v : voices) if (v.active && ! v.seqNote && v.src == key) v.release();
            }
            else if (msg.isAllNotesOff() || msg.isAllSoundOff())
            {
                held.clear();
                for (auto& v : voices) v.release();
            }
        }

        // ---- sequencer
        const float densMod = mv[mdDensity], gateMod = mv[mdGate];
        if (seqOn)
        {
            if (hostSync)
            {
                if (playing && hasPpq)
                {
                    const double ppqNow = ppq + (double) start / sr * bpm / 60.0;
                    const double posSteps = ppqNow / stepBeats;
                    int64_t idx = (int64_t) std::floor (posSteps + 1.0e-9);
                    const double frac = posSteps - (double) idx;
                    if ((idx & 1) && frac < swing) --idx;
                    if (idx != lastHostStep) { lastHostStep = idx; doStep (stepSamples, c, densMod, gateMod); }
                }
                else lastHostStep = -1;
            }
            else
            {
                seqCounter -= n;
                if (seqCounter <= 0)
                {
                    doStep (stepSamples, c, densMod, gateMod);
                    const double l = stepSamples * ((stepIndex & 1) ? (1.0 - swing) : (1.0 + swing));
                    seqCounter += l; ++stepIndex;
                    if (seqCounter <= 0) seqCounter = stepSamples;
                }
            }
            if (ratchet.left > 0)
            {
                ratchet.counter -= n;
                if (ratchet.counter <= 0)
                {
                    ratchet.counter += ratchet.interval; --ratchet.left;
                    for (int k = 0; k < ratchet.nn; ++k) startNote (ratchet.notes[k], ratchet.vel, true, ratchet.gate, -1, c);
                }
            }
        }

        // ---- voices
        float L[kSub] {}, R[kSub] {};
        int nv = 0;
        for (auto& v : voices) if (v.active) { v.render (L, R, n, c, scale); ++nv; }

        // ---- chain
        FxContext ctx { (float) sr, bpm, &scale };
        for (int s = 0; s < kSlots; ++s)
        {
            if (p.cOn[s]->load() < 0.5f) continue;
            const int b = mdSlotBase + s * 3;
            slots[s].process (L, R, n, (int) p.cType[s]->load(), p.cP1[s]->load() + mv[b], p.cP2[s]->load() + mv[b + 1],
                              p.cP3[s]->load(), p.cMix[s]->load() + mv[b + 2], ctx);
        }

        // ---- safety + output
        bool bad = false;
        for (int i = 0; i < n; ++i) if (! std::isfinite (L[i]) || ! std::isfinite (R[i]) || std::abs (L[i]) > 1.0e4f) { bad = true; break; }
        if (bad)
        {
            for (int i = 0; i < n; ++i) L[i] = R[i] = 0;
            for (auto& s : slots) s.type = -1;
            for (auto& v : voices) v.active = false;
        }

        int w = scopeW.load();
        for (int i = 0; i < n; ++i)
        {
            outGain += (outTarget - outGain) * 0.002f;
            float l = L[i] * outGain, r = R[i] * outGain;
            const float m = (l + r) * 0.5f, sd = (l - r) * 0.5f * width;
            l = m + sd; r = m - sd;
            auto clip = [&clipped] (float x)
            {
                const float a = std::abs (x);
                if (a <= 0.8f) return x;
                clipped = true;
                return std::copysign (0.8f + 0.2f * std::tanh ((a - 0.8f) / 0.2f), x);
            };
            l = clip (l); r = clip (r);
            if (outR != nullptr) { outL[start + i] = l; outR[start + i] = r; }
            else outL[start + i] = (l + r) * 0.5f;
            peakL = juce::jmax (peakL, std::abs (l)); peakR = juce::jmax (peakR, std::abs (r));
            scopeL[w] = l; scopeR[w] = r; w = (w + 1) & (kScope - 1);
        }
        scopeW = w;
        uiVoices = nv;
    }

    // ---- UI feed
    uiPeakL = juce::jmax (peakL, uiPeakL.load() * 0.85f);
    uiPeakR = juce::jmax (peakR, uiPeakR.load() * 0.85f);
    if (clipped) uiClipFlash.fetch_add (1);
    for (int i = 0; i < kVoices; ++i)
        uiNotes[i] = (voices[i].active && ! voices[i].released) ? voices[i].note : -1;
    {
        float lowest = 1.0e9f;
        for (auto& v : voices)
            if (v.active)
                lowest = juce::jmin (lowest, mtof ((float) v.note + p.gOct[0]->load() * 12.0f + p.gSemi[0]->load()));
        if (lowest < 1.0e8f) uiScopeFreq = lowest;
    }
    uiRegLen = juce::jlimit (2, kReg, (int) p.seqLength->load());
    uiRegPos = reg.pos;
    for (int i = 0; i < kReg; ++i) { uiRegPitch[i] = reg.pitch[i]; uiRegGate[i] = reg.gate[i]; }
    midi.clear();
}

//==============================================================================
void DadoProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto st = apvts.copyState();
    st.setProperty ("preset", currentPreset, nullptr);
    if (auto xml = st.createXml()) copyXmlToBinary (*xml, dest);
}

void DadoProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto t = juce::ValueTree::fromXml (*xml);
            currentPreset = (int) t.getProperty ("preset", 0);
            apvts.replaceState (t);
        }
}

juce::AudioProcessorEditor* DadoProcessor::createEditor() { return new DadoEditor (*this); }

//==============================================================================
void DadoProcessor::setParam (const juce::String& id, float plain)
{
    if (auto* prm = apvts.getParameter (id))
    {
        prm->beginChangeGesture();
        prm->setValueNotifyingHost (prm->convertTo0to1 (plain));
        prm->endChangeGesture();
    }
}

void DadoProcessor::pushUndo()
{
    undoStack.push_back (apvts.copyState());
    if (undoStack.size() > 30) undoStack.erase (undoStack.begin());
}

bool DadoProcessor::undo()
{
    if (undoStack.empty()) return false;
    auto t = undoStack.back(); undoStack.pop_back();
    apvts.replaceState (t);
    return true;
}

const juce::StringArray& DadoProcessor::presetNames()
{
    static juce::StringArray n { "DICE GARDEN", "RULE 30 BASS", "GENDY WIND", "BROKEN MUSIC BOX", "LORENZ CHOIR", "BYTE RAIN",
                                 "DUST ORGAN", "GLASS SHARDS", "TAPE GHOST", "NOISE WALL", "TURING BELLS", "RESO RIVER",
                                 "VELVET PULSE", "LOGISTIC SWARM" };
    return n;
}

void DadoProcessor::applyPreset (int index)
{
    using PV = std::vector<std::pair<const char*, float>>;
    static const std::vector<PV> presets {
        {},
        { { "gA_algo", aRule }, { "gA_oct", -1 }, { "gA_color", 0.15f }, { "gA_chaos", 0.2f }, { "gA_drift", 0.05f },
          { "gB_algo", aBrown }, { "gB_oct", -1 }, { "gB_level", 0.3f }, { "gB_color", 0.2f }, { "gB_pan", 0 }, { "gB_fine", 0 },
          { "fCut", 600 }, { "fReso", 0.5f }, { "fEnv", 0.6f }, { "fDecay", 0.25f }, { "aSus", 0.5f }, { "aRel", 0.15f },
          { "seqDensity", 0.7f }, { "seqLock", 0.85f }, { "seqRange", 1 }, { "seqBase", 2 }, { "root", 4 }, { "scale", 2 },
          { "c1_p1", 0.4f }, { "c2_on", 0 }, { "c4_mix", 0.15f }, { "c5_mix", 0.12f }, { "m3_dest", mdNone } },
        { { "gA_algo", aGendy }, { "gA_chaos", 0.7f }, { "gA_level", 1 }, { "gB_algo", aPink }, { "gB_level", 0.55f }, { "gB_color", 0.3f }, { "gB_chaos", 0.6f },
          { "seqDensity", 0.45f }, { "seqRate", 2 }, { "seqGate", 1 }, { "aAtt", 0.6f }, { "aSus", 0.8f }, { "aRel", 2.5f },
          { "c5_mix", 0.5f }, { "c5_p1", 0.85f }, { "c2_mix", 0.5f }, { "c2_p1", 0.2f }, { "seqLock", 0.3f }, { "root", 2 }, { "scale", 3 }, { "c1_p1", 0.1f } },
        { { "gA_algo", aPartials }, { "gA_color", 0.8f }, { "gA_chaos", 0.4f }, { "gA_level", 1 }, { "gB_algo", aString }, { "gB_oct", 1 }, { "gB_level", 0.7f },
          { "seqRate", 6 }, { "seqDensity", 0.55f }, { "seqRatchet", 0.2f }, { "seqChord", 0.2f },
          { "aAtt", 0.002f }, { "aDec", 0.5f }, { "aSus", 0 }, { "aRel", 0.4f },
          { "c1_type", fxWobble }, { "c1_p1", 0.5f }, { "c1_p2", 0.3f }, { "c1_p3", 0.6f }, { "c2_type", fxCrush }, { "c2_p1", 0.45f }, { "c2_p2", 0.15f }, { "c2_mix", 0.4f },
          { "c4_mix", 0.3f }, { "c5_mix", 0.35f }, { "root", 5 }, { "scale", 5 } },
        { { "gA_algo", aLorenz }, { "gA_chaos", 0.5f }, { "gA_color", 0.1f }, { "gB_algo", aLorenz }, { "gB_oct", 0 }, { "gB_semi", 7 }, { "gB_chaos", 0.6f }, { "gB_color", 0.1f },
          { "gC_on", 1 }, { "gC_algo", aLorenz }, { "gC_oct", 1 }, { "gC_level", 0.4f }, { "gC_color", 0.05f },
          { "seqRate", 1 }, { "seqDensity", 0.8f }, { "seqChord", 0.7f }, { "seqGate", 1 }, { "aAtt", 0.4f }, { "aSus", 0.8f }, { "aRel", 2.0f },
          { "c1_type", fxFormant }, { "c1_p1", 0.3f }, { "c1_p3", 0.7f }, { "c1_mix", 0.8f }, { "c5_mix", 0.45f }, { "root", 0 }, { "scale", 2 } },
        { { "gA_algo", aByte }, { "gA_color", 0.4f }, { "gA_chaos", 0.5f }, { "gB_on", 0 }, { "gA_level", 1 }, { "fCut", 5000 }, { "fReso", 0.4f }, { "fEnv", 0.4f },
          { "seqRate", 7 }, { "seqDensity", 0.5f }, { "seqLock", 0.2f }, { "seqRange", 3 }, { "aAtt", 0.001f }, { "aDec", 0.15f }, { "aSus", 0.2f }, { "aRel", 0.12f },
          { "c1_type", fxCrush }, { "c1_p1", 0.5f }, { "c1_p2", 0.2f }, { "c2_type", fxStutter }, { "c2_p1", 0.35f }, { "c2_mix", 1 },
          { "c3_on", 1 }, { "c3_type", fxSpray }, { "c3_p1", 0.4f }, { "c3_p2", 0.5f }, { "c3_p3", 0.3f }, { "c3_mix", 0.3f }, { "c5_mix", 0.2f }, { "scale", 13 } },
        { { "gA_algo", aCrackle }, { "gA_color", 0.45f }, { "gA_chaos", 0.4f }, { "gB_algo", aPartials }, { "gB_oct", 0 }, { "gB_level", 0.6f }, { "gB_color", 0.3f }, { "gB_chaos", 0.2f },
          { "seqRate", 3 }, { "seqDensity", 0.5f }, { "seqChord", 0.4f }, { "aAtt", 0.05f }, { "aSus", 0.6f }, { "aRel", 1.2f },
          { "scale", 15 }, { "root", 9 }, { "c5_mix", 0.5f }, { "c5_p1", 0.8f }, { "c2_mix", 0.4f } },
        { { "gA_algo", aShards }, { "gA_color", 0.6f }, { "gA_chaos", 0.5f }, { "gA_oct", 1 }, { "gA_level", 1 }, { "gB_algo", aFm }, { "gB_color", 0.3f }, { "gB_chaos", 0.4f }, { "gB_level", 0.5f }, { "gB_oct", 0 },
          { "seqDensity", 0.6f }, { "fCut", 8000 }, { "aSus", 0.6f },
          { "c3_on", 1 }, { "c3_type", fxSpray }, { "c3_p1", 0.5f }, { "c3_p2", 0.6f }, { "c3_p3", 0.4f }, { "c3_mix", 0.5f },
          { "c5_mix", 0.4f }, { "c4_mix", 0.3f }, { "scale", 10 }, { "root", 1 } },
        { { "gA_algo", aDrift }, { "gA_chaos", 0.5f }, { "gA_color", 0.4f }, { "gB_algo", aString }, { "gB_level", 0.5f }, { "gB_oct", 0 },
          { "seqRate", 3 }, { "seqDensity", 0.6f }, { "seqSwing", 0.3f }, { "aSus", 0.6f }, { "gA_level", 1 },
          { "c1_type", fxWobble }, { "c1_p1", 0.8f }, { "c1_p2", 0.25f }, { "c1_p3", 0.8f }, { "c2_type", fxCrush }, { "c2_p1", 0.3f }, { "c2_p2", 0.1f }, { "c2_mix", 0.3f },
          { "c5_mix", 0.5f }, { "scale", 6 }, { "root", 7 } },
        { { "gA_algo", aWhite }, { "gA_color", 0.35f }, { "gB_algo", aBrown }, { "gB_level", 0.7f }, { "gC_on", 1 }, { "gC_algo", aVelvet }, { "gC_chaos", 0.9f },
          { "seqRate", 0 }, { "seqDensity", 1 }, { "seqGate", 1 }, { "seqLock", 1 }, { "aSus", 1 }, { "aAtt", 0.5f }, { "aRel", 2.0f },
          { "c1_p1", 0.7f }, { "c1_p2", 0.7f }, { "c2_mix", 0.6f }, { "c2_p2", 0.7f }, { "c2_p1", 0.5f },
          { "c3_on", 1 }, { "c3_type", fxGate }, { "c3_p1", 0.7f }, { "c3_p2", 0.6f }, { "c3_p3", 0.2f }, { "c4_on", 0 }, { "c5_mix", 0.3f }, { "scale", 4 } },
        { { "gA_algo", aFm }, { "gA_color", 0.35f }, { "gA_chaos", 0.15f }, { "gB_algo", aPartials }, { "gB_oct", 1 }, { "gB_level", 0.4f },
          { "seqLock", 0.9f }, { "seqLength", 8 }, { "seqDensity", 0.7f }, { "seqRate", 3 },
          { "aAtt", 0.001f }, { "aDec", 1.2f }, { "aSus", 0 }, { "aRel", 1.0f }, { "c4_mix", 0.35f }, { "c5_mix", 0.35f }, { "c1_p1", 0.1f },
          { "scale", 1 }, { "root", 2 } },
        { { "gA_algo", aReso }, { "gA_color", 0.75f }, { "gA_chaos", 0.4f }, { "gB_algo", aReso }, { "gB_oct", 1 }, { "gB_color", 0.85f }, { "gB_level", 0.6f },
          { "seqRate", 3 }, { "seqDensity", 0.6f }, { "seqChord", 0.3f }, { "aAtt", 0.02f }, { "c5_mix", 0.4f }, { "c2_on", 0 }, { "scale", 2 }, { "root", 11 } },
        { { "gA_algo", aVelvet }, { "gA_color", 0.2f }, { "gA_chaos", 0.1f }, { "gA_oct", -1 }, { "gB_on", 0 },
          { "fCut", 900 }, { "fEnv", 0.7f }, { "fReso", 0.55f }, { "fDecay", 0.2f },
          { "seqDensity", 0.8f }, { "seqLock", 0.95f }, { "c1_p1", 0.45f }, { "c2_on", 0 }, { "c4_mix", 0.2f }, { "c5_mix", 0.15f },
          { "scale", 12 }, { "root", 7 } },
        { { "gA_algo", aLogistic }, { "gA_color", 0.7f }, { "gA_chaos", 0.3f }, { "gB_algo", aLogistic }, { "gB_semi", 7 }, { "gB_oct", 0 }, { "gB_color", 0.9f }, { "gB_chaos", 0.5f }, { "gB_level", 0.6f },
          { "seqRate", 7 }, { "seqDensity", 0.5f }, { "seqRatchet", 0.3f }, { "aSus", 0.1f }, { "aDec", 0.15f },
          { "c3_on", 1 }, { "c3_type", fxGate }, { "c3_p1", 0.5f }, { "c3_p2", 0.7f }, { "c3_p3", 0.1f }, { "c5_mix", 0.3f }, { "scale", 14 } }
    };

    pushUndo();
    index = juce::jlimit (0, (int) presets.size() - 1, index);
    currentPreset = index;
    const juce::StringArray keep { "out", "seed", "seedLock", "seqOn", "seqMode", "seqBpm" };
    for (auto* prm : getParameters())
        if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (prm))
            if (! keep.contains (r->getParameterID()))
            {
                r->beginChangeGesture(); r->setValueNotifyingHost (r->getDefaultValue()); r->endChangeGesture();
            }
    for (auto& kv : presets[(size_t) index]) setParam (kv.first, kv.second);
}

//==============================================================================
void DadoProcessor::roll (int section, float amount)
{
    pushUndo();
    juce::Random rnd;
    auto inSection = [section] (const juce::String& id)
    {
        const bool gen = id.startsWith ("g") || id.startsWith ("f");
        const bool dice = id.startsWith ("seq") || id == "root" || id == "scale" || id == "quant" || id == "midiRnd";
        const bool mod = (id.startsWith ("m") && id.containsChar ('_')) || (id.startsWith ("a") && id.length() > 1 && juce::CharacterFunctions::isUpperCase (id[1]));
        const bool chain = id.startsWith ("c") && id.containsChar ('_');
        switch (section)
        {
            case secGen: return gen; case secDice: return dice; case secMod: return mod; case secChain: return chain;
            default: return gen || dice || mod || chain;
        }
    };
    const juce::StringArray never { "seqOn", "seqMode", "seqBpm", "entropy", "out", "width", "seed", "seedLock", "velSens" };

    for (auto* prm : getParameters())
    {
        auto* r = dynamic_cast<juce::RangedAudioParameter*> (prm);
        if (r == nullptr) continue;
        const auto id = r->getParameterID();
        if (never.contains (id) || ! inSection (id)) continue;

        const float cur = r->getValue();
        const bool discrete = dynamic_cast<juce::AudioParameterChoice*> (r) != nullptr || dynamic_cast<juce::AudioParameterBool*> (r) != nullptr
                           || dynamic_cast<juce::AudioParameterInt*> (r) != nullptr;
        auto norm = [r] (float plain) { return r->convertTo0to1 (plain); };
        auto pick = [&rnd] (std::initializer_list<float> l) { auto it = l.begin(); std::advance (it, rnd.nextInt ((int) l.size())); return *it; };

        float t = rnd.nextFloat();
        if (id == "gA_on") t = 1.0f;
        else if (id.endsWith ("_on")) t = rnd.nextFloat() < (id.startsWith ("c") ? 0.6f : 0.65f) ? 1.0f : 0.0f;
        else if (id.endsWith ("_level")) t = norm (0.45f + 0.55f * rnd.nextFloat());
        else if (id.endsWith ("_oct")) t = norm (pick ({ -2, -1, -1, 0, 0, 0, 1 }));
        else if (id.endsWith ("_semi")) t = norm (rnd.nextFloat() < 0.7f ? 0.0f : pick ({ -12, -7, -5, 3, 4, 5, 7, 12 }));
        else if (id.endsWith ("_fine")) t = norm ((rnd.nextFloat() * 2 - 1) * 20.0f);
        else if (id.endsWith ("_pan")) t = norm ((rnd.nextFloat() * 2 - 1) * 0.7f);
        else if (id == "fCut") t = 0.45f + 0.55f * rnd.nextFloat();
        else if (id == "fReso") t = 0.75f * rnd.nextFloat();
        else if (id == "aAtt") t = 0.35f * rnd.nextFloat();
        else if (id == "aRel") t = 0.1f + 0.5f * rnd.nextFloat();
        else if (id == "seqDensity") t = 0.3f + 0.65f * rnd.nextFloat();
        else if (id == "seqRate") t = norm (rnd.nextFloat() < 0.7f ? pick ({ 3, 4, 5, 6 }) : (float) rnd.nextInt (8));
        else if (id == "seqRange") t = norm ((float) (1 + rnd.nextInt (3)));
        else if (id == "seqBase") t = norm ((float) (2 + rnd.nextInt (3)));
        else if (id == "quant") t = rnd.nextFloat() < 0.8f ? 1.0f : rnd.nextFloat();
        else if (id == "midiRnd") t = 0.5f * rnd.nextFloat();
        else if (id.endsWith ("_amt")) t = norm ((rnd.nextFloat() * 2 - 1) * 0.6f);
        else if (id.endsWith ("_dest")) t = norm (rnd.nextFloat() < 0.15f ? 0.0f : (float) (1 + rnd.nextInt (kNumDest - 1)));
        else if (id.startsWith ("m") && id.endsWith ("_rate")) t = 0.75f * rnd.nextFloat();
        else if (id.startsWith ("c") && id.endsWith ("_mix")) t = 0.15f + 0.55f * rnd.nextFloat();

        float nv;
        if (discrete) nv = (amount >= 0.99f || rnd.nextFloat() < amount * 0.5f) ? t : cur;
        else nv = cur + (t - cur) * amount;
        r->beginChangeGesture(); r->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, nv)); r->endChangeGesture();
    }
}

void DadoProcessor::swapSlots (int a, int b)
{
    if (a < 0 || b < 0 || a >= kSlots || b >= kSlots || a == b) return;
    for (auto* suf : { "on", "type", "p1", "p2", "p3", "mix" })
    {
        auto* pa = apvts.getParameter (sid (a, suf)); auto* pb = apvts.getParameter (sid (b, suf));
        const float va = pa->getValue(), vb = pb->getValue();
        pa->beginChangeGesture(); pa->setValueNotifyingHost (vb); pa->endChangeGesture();
        pb->beginChangeGesture(); pb->setValueNotifyingHost (va); pb->endChangeGesture();
    }
}

void DadoProcessor::shuffleChain()
{
    pushUndo();
    juce::Random rnd;
    for (int i = kSlots - 1; i > 0; --i) swapSlots (i, rnd.nextInt (i + 1));
}

void DadoProcessor::newSeed()
{
    setParam ("seed", (float) (1 + juce::Random::getSystemRandom().nextInt (9999)));
}

//==============================================================================
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new DadoProcessor(); }
