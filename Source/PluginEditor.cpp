#include "PluginEditor.h"

using namespace dado;

namespace fm
{
using juce::String;
inline String pct (double v) { return String (juce::roundToInt (v * 100.0)) + "%"; }
inline String bip (double v) { const int i = juce::roundToInt (v * 100.0); return String (i > 0 ? "+" : "") + String (i) + "%"; }
inline String hz (double v) { return v < 1000.0 ? String (v, v < 10.0 ? 2 : (v < 100.0 ? 1 : 0)) + " Hz" : String (v / 1000.0, 2) + " kHz"; }
inline String sec (double v) { return v < 1.0 ? String (juce::roundToInt (v * 1000.0)) + " ms" : String (v, 2) + " s"; }
inline String db (double v) { return String (v, 1) + " dB"; }
inline String sint (double v, const char* u) { const int i = juce::roundToInt (v); return String (i > 0 ? "+" : "") + String (i) + u; }
inline String pan (double v) { const int i = juce::roundToInt (v * 100.0); return i == 0 ? String ("C") : (i < 0 ? "L" + String (-i) : "R" + String (i)); }

inline String chain (int t, int k, double v)
{
    switch (t)
    {
        case fxFilter:
            if (k == 0) return hz (20.0 * std::pow (1000.0, v));
            if (k == 1) return pct (v);
            return v < 0.17 ? "LP" : v < 0.42 ? "LP/BP" : v < 0.58 ? "BP" : v < 0.83 ? "BP/HP" : "HP";
        case fxScaleReso:
            if (k == 0) return hz (0.1 * std::pow (160.0, v));
            if (k == 1) return pct (v);
            return String ((12.0 + 48.0 * v) / 12.0, 1) + " oct";
        case fxComb:
            if (k == 0) return midiName (24 + (int) (v * 72.0));
            if (k == 1) return bip (v * 2.0 - 1.0);
            return pct (v);
        case fxFormant:
            if (k == 0) { static const char* vw[] = { "A", "E", "I", "O", "U" }; return vw[juce::jlimit (0, 4, juce::roundToInt (v * 4.0))]; }
            if (k == 1) return String ((v - 0.5) * 2.0, 2) + " oct";
            return pct (v);
        case fxDrive:
            if (k == 0) return "+" + String (v * 48.0, 1) + " dB";
            if (k == 1) { static const char* s[] = { "TANH", "HARD", "FOLD", "RECT" }; return s[juce::jlimit (0, 3, juce::roundToInt (v * 3.0))]; }
            return hz (600.0 * std::pow (33.0, v));
        case fxCrush:
            if (k == 0) return String (16.0 - 15.0 * v, 1) + " bit";
            if (k == 1) return "/" + String (juce::roundToInt (1.0 + v * v * 63.0));
            return pct (v);
        case fxRing:
            if (k == 0) return midiName (24 + (int) (v * 84.0));
            if (k == 1) return v < 0.01 ? String ("OFF") : hz (v * v * 20.0);
            return pct (v);
        case fxDelay:
            if (k == 0) return sec (0.01 * std::pow (200.0, v));
            if (k == 1) return pct (v * 0.95);
            return pct (v);
        case fxReverb:
            if (k == 0) return sec (0.3 + v * v * 14.0);
            return pct (v);
        case fxStutter:
            if (k == 1) { static const char* s[] = { "1/32", "1/16", "1/8", "1/4", "1/2" }; return s[juce::jlimit (0, 4, (int) (v * 4.99))]; }
            return pct (v);
        case fxWobble:
            if (k == 1) return hz (0.1 * std::pow (80.0, v));
            return pct (v);
        case fxGate:
            if (k == 0) { static const char* s[] = { "1/4", "1/8", "1/16", "1/32" }; return s[juce::jlimit (0, 3, (int) (v * 3.99))]; }
            if (k == 2) return sec (0.001 + v * 0.04);
            return pct (v);
        case fxSpray:
            if (k == 0) return String (2.0 * std::pow (40.0, v), 1) + "/s";
            if (k == 1) return "+/-" + String (juce::roundToInt (v * 12.0)) + " st";
            return sec (0.02 + v * 0.38);
        default: return pct (v);
    }
}
} // namespace fm

//==============================================================================
Knob::Knob (DadoProcessor& p, const juce::String& id, const juce::String& lbl, Fmt f, bool bipolar, bool big)
    : label (lbl), fmt (std::move (f)), isBig (big)
{
    s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    s.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
    s.getProperties().set ("bipolar", bipolar);
    s.getProperties().set ("big", big);
    s.setMouseDragSensitivity (230);
    addAndMakeVisible (s);
    att = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (p.apvts, id, s);
    if (auto* prm = p.apvts.getParameter (id))
    {
        s.setDoubleClickReturnValue (true, prm->convertFrom0to1 (prm->getDefaultValue()));
        s.setTooltip (prm->getName (64) + "  (double click = default)");
    }
    s.onValueChange = [this] { repaint(); };
}

void Knob::paint (juce::Graphics& g)
{
    const auto& k = skOf (*this);
    auto r = getLocalBounds();
    g.setColour (k.text);
    g.setFont (uiFont (isBig ? 11.0f : 10.0f, true));
    g.drawFittedText (label, r.removeFromTop (14), juce::Justification::centred, 1);
    g.setColour (k.strong);
    g.setFont (uiFont (isBig ? 12.0f : 11.0f));
    g.drawFittedText (fmt ? fmt (s.getValue()) : juce::String (s.getValue(), 2), r.removeFromBottom (16), juce::Justification::centred, 1);
}

void Knob::resized()
{
    auto r = getLocalBounds();
    r.removeFromTop (14); r.removeFromBottom (16);
    const int d = juce::jmin (r.getWidth(), r.getHeight());
    s.setBounds (r.withSizeKeepingCentre (d, d));
}

void Panel::paint (juce::Graphics& g)
{
    const auto& k = skOf (*this);
    g.setColour (k.band);
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 6.0f);
    g.setColour (k.strong);
    g.setFont (uiFont (11.0f, true));
    g.drawText (title, 10, 0, getWidth() - 20, 28, juce::Justification::centredLeft);
}

int Panel::titleRight() const
{
    return 10 + (int) juce::GlyphArrangement::getStringWidth (uiFont (11.0f, true), title) + 10;
}

//==============================================================================
Knob* Page::knob (Panel& on, const juce::String& id, const juce::String& lbl, Fmt f, bool bip)
{
    knobs.push_back (std::make_unique<Knob> (proc, id, lbl, std::move (f), bip));
    on.addAndMakeVisible (*knobs.back());
    return knobs.back().get();
}

juce::ComboBox* Page::combo (Panel& on, const juce::String& id, const juce::StringArray& items)
{
    combos.push_back (std::make_unique<juce::ComboBox>());
    auto* c = combos.back().get();
    c->addItemList (items, 1);
    on.addAndMakeVisible (*c);
    catts.push_back (std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, id, *c));
    if (auto* prm = proc.apvts.getParameter (id)) c->setTooltip (prm->getName (64));
    return c;
}

juce::TextButton* Page::toggle (Panel& on, const juce::String& id, const juce::String& text)
{
    buttons.push_back (std::make_unique<juce::TextButton> (text));
    auto* b = buttons.back().get();
    b->setClickingTogglesState (true);
    on.addAndMakeVisible (*b);
    batts.push_back (std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, id, *b));
    if (auto* prm = proc.apvts.getParameter (id)) b->setTooltip (prm->getName (64));
    return b;
}

void Page::row (const std::vector<juce::Component*>& cs, juce::Rectangle<int> area)
{
    if (cs.empty()) return;
    const float cw = (float) area.getWidth() / (float) cs.size();
    for (size_t i = 0; i < cs.size(); ++i)
    {
        const int x0 = area.getX() + juce::roundToInt (cw * (float) i), x1 = area.getX() + juce::roundToInt (cw * (float) (i + 1));
        cs[i]->setBounds (x0, area.getY(), x1 - x0, area.getHeight());
    }
}

template <typename T> static std::vector<juce::Component*> asComps (const std::vector<T*>& v)
{
    std::vector<juce::Component*> r; for (auto* x : v) r.push_back (x); return r;
}

//==============================================================================
GenPage::GenPage (DadoProcessor& p) : Page (p)
{
    for (int g = 0; g < kGens; ++g)
    {
        gp[g].title = "GEN " + juce::String::charToString ((juce::juce_wchar) ('A' + g));
        addAndMakeVisible (gp[g]);
        on[g] = toggle (gp[g], gid (g, "on"), "ON");
        algo[g] = combo (gp[g], gid (g, "algo"), algoNames());
        gk[g] = { knob (gp[g], gid (g, "oct"), "OCT", [] (double v) { return fm::sint (v, " oct"); }, true),
                  knob (gp[g], gid (g, "semi"), "SEMI", [] (double v) { return fm::sint (v, " st"); }, true),
                  knob (gp[g], gid (g, "fine"), "FINE", [] (double v) { return fm::sint (v, " ct"); }, true),
                  knob (gp[g], gid (g, "level"), "LEVEL", fm::pct),
                  knob (gp[g], gid (g, "chaos"), "CHAOS", fm::pct),
                  knob (gp[g], gid (g, "color"), "COLOR", fm::pct),
                  knob (gp[g], gid (g, "drift"), "DRIFT", fm::pct),
                  knob (gp[g], gid (g, "pan"), "PAN", fm::pan, true) };
        chaosK[g] = gk[g][4]; colorK[g] = gk[g][5];
        gk[g][6]->s.setTooltip ("Drift: random scale-step jumps at note start + slow pitch wander. Scaled by ENTROPY.");
    }
    addAndMakeVisible (fp);
    ftype = combo (fp, "fType", { "LP", "BP", "HP", "NOTCH" });
    fk = { knob (fp, "fCut", "CUTOFF", fm::hz), knob (fp, "fReso", "RESO", fm::pct), knob (fp, "fEnv", "ENV", fm::bip, true),
           knob (fp, "fDecay", "DECAY", fm::sec), knob (fp, "fKey", "KEY", fm::pct), knob (fp, "fRand", "RANDOM", fm::pct),
           knob (fp, "fVel", "VELOCITY", fm::pct) };
    fk[5]->s.setTooltip ("Random cutoff offset for every note");
    tick();
}

void GenPage::resized()
{
    auto r = getLocalBounds();
    const int h = (r.getHeight() - 3 * 8) / 4;
    for (int g = 0; g < kGens; ++g)
    {
        gp[g].setBounds (r.removeFromTop (h)); r.removeFromTop (8);
        const int x = gp[g].titleRight();
        on[g]->setBounds (x, 4, 36, 20);
        algo[g]->setBounds (x + 42, 4, 150, 20);
        row (asComps (gk[g]), gp[g].body());
    }
    fp.setBounds (r);
    ftype->setBounds (fp.titleRight(), 4, 80, 20);
    row (asComps (fk), fp.body());
}

void GenPage::tick()
{
    for (int g = 0; g < kGens; ++g)
    {
        const int a = algo[g]->getSelectedItemIndex();
        chaosK[g]->setLabel (algoChaosLabel (a));
        colorK[g]->setLabel (algoColorLabel (a));
        algo[g]->setTooltip (algoHint (a));
        const float alpha = on[g]->getToggleState() ? 1.0f : 0.4f;
        for (auto* k : gk[g]) if (k->getAlpha() != alpha) k->setAlpha (alpha);
        if (algo[g]->getAlpha() != alpha) algo[g]->setAlpha (alpha);
    }
}

//==============================================================================
void ScaleView::paint (juce::Graphics& g)
{
    const auto& k = skOf (*this);
    const int root = (int) proc.apvts.getRawParameterValue ("root")->load();
    Scale sc; sc.set (root, (int) proc.apvts.getRawParameterValue ("scale")->load());
    bool playing[12] {};
    for (auto& n : proc.uiNotes) { const int v = n.load(); if (v >= 0) playing[v % 12] = true; }
    const float cw = (float) getWidth() / 12.0f;
    const float kh = (float) getHeight() - 16.0f;
    for (int i = 0; i < 12; ++i)
    {
        auto r = juce::Rectangle<float> (cw * (float) i + 3.0f, 2.0f, cw - 6.0f, kh - 2.0f);
        auto sq = squircle (r);
        const bool in = sc.in (i);
        if (playing[i]) { g.setColour (k.hot); g.fillPath (sq); }
        else if (i == root) { g.setColour (k.accent); g.fillPath (sq); }
        else if (in) { g.setColour (k.fill); g.fillPath (sq); }
        else { g.setColour (k.text.withAlpha (0.2f)); g.strokePath (sq, juce::PathStrokeType (1.5f)); }
        g.setColour (in || playing[i] ? k.strong : k.text.withAlpha (0.45f));
        g.setFont (uiFont (10.0f, true));
        g.drawText (noteNames()[i], juce::Rectangle<float> (cw * (float) i, kh, cw, 16.0f), juce::Justification::centred);
    }
}

void RegisterView::paint (juce::Graphics& g)
{
    const auto& k = skOf (*this);
    const int len = proc.uiRegLen.load(), pos = proc.uiRegPos.load();
    const float dens = proc.apvts.getRawParameterValue ("seqDensity")->load();
    const float cw = (float) getWidth() / 16.0f, ch = ((float) getHeight() - 6.0f) / 2.0f;
    for (int i = 0; i < kReg; ++i)
    {
        const int rr = i / 16, cc = i % 16;
        auto r = juce::Rectangle<float> (cw * (float) cc + 2.5f, (float) rr * (ch + 6.0f), cw - 5.0f, ch);
        auto sq = squircle (r);
        if (i >= len) { g.setColour (k.text.withAlpha (0.08f)); g.strokePath (sq, juce::PathStrokeType (1.5f)); continue; }
        const float pitch = proc.uiRegPitch[i].load();
        const bool fires = proc.uiRegGate[i].load() < dens;
        g.setColour (k.body); g.fillPath (sq);
        if (fires)
        {
            g.saveState();
            g.reduceClipRegion (sq);
            const float hh = r.getHeight() * (0.12f + 0.88f * pitch);
            g.setColour (k.arc);
            g.fillRect (r.withTop (r.getBottom() - hh));
            g.restoreState();
        }
        else
        {
            g.setColour (k.text.withAlpha (0.3f));
            const float y = r.getBottom() - r.getHeight() * (0.12f + 0.88f * pitch);
            g.drawLine (r.getX() + 4, y, r.getRight() - 4, y, 2.0f);
        }
        if (i == pos) { g.setColour (k.hot); g.strokePath (sq, juce::PathStrokeType (2.5f)); }
    }
}

DicePage::DicePage (DadoProcessor& p) : Page (p), scaleView (p), regView (p)
{
    for (auto* pn : { &seqP, &phrP, &scP, &regP }) addAndMakeVisible (*pn);
    seqOn = toggle (seqP, "seqOn", "ON");
    mode = combo (seqP, "seqMode", { "HOST", "FREE", "HOLD" });
    mode->setTooltip ("HOST: runs with the DAW transport.  FREE: always runs.  HOLD: runs while you hold keys, from the held key.");
    rate = combo (seqP, "seqRate", rateNames());
    sk = { knob (seqP, "seqDensity", "DENSITY", fm::pct), knob (seqP, "seqLock", "LOCK", fm::pct),
           knob (seqP, "seqLength", "LENGTH", [] (double v) { return juce::String (juce::roundToInt (v)) + " st"; }),
           knob (seqP, "seqRange", "RANGE", [] (double v) { return juce::String (juce::roundToInt (v)) + " oct"; }),
           knob (seqP, "seqBase", "BASE", [] (double v) { return "OCT " + juce::String (juce::roundToInt (v)); }),
           knob (seqP, "seqSwing", "SWING", fm::pct),
           knob (seqP, "seqBpm", "BPM", [] (double v) { return juce::String (v, 1); }) };
    sk[1]->s.setTooltip ("Lock: 100% = the register loops forever, 0% = every step is rerolled (Turing machine). Scaled by ENTROPY.");
    sk[6]->s.setTooltip ("Internal tempo, used when there is no host tempo (standalone)");
    pk = { knob (phrP, "seqGate", "GATE", fm::pct), knob (phrP, "seqGateRnd", "GATE RND", fm::pct),
           knob (phrP, "seqVelRnd", "VEL RND", fm::pct), knob (phrP, "seqChord", "CHORD", fm::pct),
           knob (phrP, "seqRatchet", "RATCHET", fm::pct), knob (phrP, "midiRnd", "MIDI RND", fm::pct) };
    pk[5]->s.setTooltip ("Chance that a note you play gets moved by an octave or a few scale steps");
    juce::StringArray roots; for (auto& s : noteNames()) roots.add (s);
    root = combo (scP, "root", roots);
    scale = combo (scP, "scale", scaleNames());
    scP.addAndMakeVisible (scaleView);
    quant = knob (scP, "quant", "QUANTIZE", fm::pct);
    regP.addAndMakeVisible (regView);
    regView.setTooltip ("The random register. Filled cells play, height = pitch, red = current step.");
    seed = knob (regP, "seed", "SEED", [] (double v) { return juce::String (juce::roundToInt (v)); });
    seedLock = toggle (regP, "seedLock", "LOCK SEED");
    seedLock->setTooltip ("Same seed = same random story: restarts from the seed on every play / sequencer start");
    regP.addAndMakeVisible (newSeed);
    newSeed.setTooltip ("Pick a new random seed");
    newSeed.onClick = [this] { proc.newSeed(); };
}

void DicePage::resized()
{
    auto r = getLocalBounds();
    const int h = (r.getHeight() - 3 * 8) / 4;
    seqP.setBounds (r.removeFromTop (h)); r.removeFromTop (8);
    phrP.setBounds (r.removeFromTop (h)); r.removeFromTop (8);
    scP.setBounds (r.removeFromTop (h)); r.removeFromTop (8);
    regP.setBounds (r);

    int x = seqP.titleRight();
    seqOn->setBounds (x, 4, 36, 20); mode->setBounds (x + 42, 4, 80, 20); rate->setBounds (x + 128, 4, 74, 20);
    row (asComps (sk), seqP.body());
    row (asComps (pk), phrP.body());

    x = scP.titleRight();
    root->setBounds (x, 4, 60, 20); scale->setBounds (x + 66, 4, 130, 20);
    {
        auto b = scP.body();
        quant->setBounds (b.removeFromRight (90));
        scaleView.setBounds (b.reduced (2, 4));
    }
    x = regP.titleRight();
    seedLock->setBounds (x, 4, 80, 20); newSeed.setBounds (x + 86, 4, 46, 20);
    {
        auto b = regP.body();
        seed->setBounds (b.removeFromRight (90));
        regView.setBounds (b.reduced (2, 6));
    }
}

//==============================================================================
void ModTrace::paint (juce::Graphics& g)
{
    const auto& k = skOf (*this);
    auto r = getLocalBounds().toFloat();
    g.setColour (k.body); g.fillRoundedRectangle (r, 5.0f);
    g.setColour (k.text.withAlpha (0.07f));
    for (int i = 1; i < 4; ++i) g.fillRect (r.getX(), r.getY() + r.getHeight() * (float) i / 4.0f - 0.5f, r.getWidth(), 1.0f);
    const int w = proc.uiModW.load();
    juce::Path p;
    const float mid = r.getCentreY(), amp = r.getHeight() * 0.42f;
    float lastY = mid;
    for (int i = 0; i < 128; ++i)
    {
        const float v = juce::jlimit (-1.0f, 1.0f, proc.uiModHist[idx][(w + 1 + i) & 127].load());
        const float x = r.getX() + 6.0f + (r.getWidth() - 16.0f) * (float) i / 127.0f, y = mid - v * amp;
        if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
        lastY = y;
    }
    g.setColour (k.curve);
    g.strokePath (p, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (k.accent);
    g.fillPath (squircle ({ r.getRight() - 14.0f, lastY - 4.0f, 8.0f, 8.0f }));
}

ModPage::ModPage (DadoProcessor& p) : Page (p)
{
    addAndMakeVisible (envP);
    ek = { knob (envP, "aAtt", "ATTACK", fm::sec), knob (envP, "aDec", "DECAY", fm::sec), knob (envP, "aSus", "SUSTAIN", fm::pct),
           knob (envP, "aRel", "RELEASE", fm::sec), knob (envP, "aRand", "ENV RND", fm::pct), knob (envP, "velSens", "VELOCITY", fm::pct) };
    ek[4]->s.setTooltip ("Every note gets its own random attack / decay / release");
    for (int m = 0; m < kMods; ++m)
    {
        mp[m].title = "MOD " + juce::String (m + 1);
        addAndMakeVisible (mp[m]);
        shape[m] = combo (mp[m], mid (m, "shape"), modShapeNames());
        dest[m] = combo (mp[m], mid (m, "dest"), modDestNames());
        traces.push_back (std::make_unique<ModTrace> (proc, m));
        mp[m].addAndMakeVisible (*traces.back());
        mk[m] = { knob (mp[m], mid (m, "rate"), "RATE", fm::hz), knob (mp[m], mid (m, "amt"), "AMOUNT", fm::bip, true),
                  knob (mp[m], mid (m, "slew"), "SLEW", fm::pct) };
    }
}

void ModPage::resized()
{
    auto r = getLocalBounds();
    envP.setBounds (r.removeFromTop ((r.getHeight() - 3 * 8) / 4)); r.removeFromTop (8);
    row (asComps (ek), envP.body());
    const int cw = (r.getWidth() - 8) / 2, ch = (r.getHeight() - 8) / 2;
    for (int m = 0; m < kMods; ++m)
    {
        mp[m].setBounds (r.getX() + (m % 2) * (cw + 8), r.getY() + (m / 2) * (ch + 8), cw, ch);
        const int x = mp[m].titleRight();
        shape[m]->setBounds (x, 4, 92, 20);
        dest[m]->setBounds (x + 98, 4, cw - x - 98 - 6, 20);
        auto b = mp[m].body();
        auto kr = b.removeFromBottom (84);
        traces[(size_t) m]->setBounds (b.reduced (0, 2));
        row (asComps (mk[m]), kr);
    }
}

//==============================================================================
void FlowStrip::paint (juce::Graphics& g)
{
    const auto& k = skOf (*this);
    const float gap = 16.0f, cw = ((float) getWidth() - gap * 5.0f) / 6.0f, h = (float) getHeight();
    for (int s = 0; s < kSlots; ++s)
    {
        const bool on = proc.apvts.getRawParameterValue (sid (s, "on"))->load() > 0.5f;
        const int t = (int) proc.apvts.getRawParameterValue (sid (s, "type"))->load();
        auto r = juce::Rectangle<float> ((cw + gap) * (float) s, 0.0f, cw, h);
        if (on) { g.setColour (k.body); g.fillRoundedRectangle (r, 5.0f); }
        else { g.setColour (k.text.withAlpha (0.25f)); g.drawRoundedRectangle (r.reduced (0.5f), 5.0f, 1.0f); }
        g.setColour (on ? k.strong : k.text.withAlpha (0.4f));
        g.setFont (uiFont (10.5f, true));
        g.drawFittedText (juce::String (s + 1) + "  " + fxNames()[t], r.toNearestInt().reduced (4, 0), juce::Justification::centred, 1);
        if (on)
        {
            const float mix = proc.apvts.getRawParameterValue (sid (s, "mix"))->load();
            g.setColour (k.arc);
            g.fillRoundedRectangle (r.getX() + 6.0f, r.getBottom() - 5.0f, (r.getWidth() - 12.0f) * mix, 2.5f, 1.2f);
        }
        if (s < kSlots - 1)
        {
            juce::Path a; const float ax = r.getRight() + gap * 0.5f, ay = h * 0.5f;
            a.startNewSubPath (ax - 2.5f, ay - 4.0f); a.lineTo (ax + 2.5f, ay); a.lineTo (ax - 2.5f, ay + 4.0f);
            g.setColour (k.text.withAlpha (0.6f));
            g.strokePath (a, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
    }
}

ChainPage::ChainPage (DadoProcessor& p) : Page (p), flow (p)
{
    addAndMakeVisible (flowP);
    flowP.addAndMakeVisible (flow);
    flowP.addAndMakeVisible (shuffle);
    shuffle.setTooltip ("Shuffle the order of the chain (UNDO brings it back)");
    shuffle.onClick = [this] { proc.shuffleChain(); };
    for (int s = 0; s < kSlots; ++s)
    {
        sp[s].title = "FX " + juce::String (s + 1);
        addAndMakeVisible (sp[s]);
        on[s] = toggle (sp[s], sid (s, "on"), "ON");
        type[s] = combo (sp[s], sid (s, "type"), fxNames());
        left[s].setButtonText ("<"); right[s].setButtonText (">");
        left[s].setTooltip ("Move earlier in the chain"); right[s].setTooltip ("Move later in the chain");
        sp[s].addAndMakeVisible (left[s]); sp[s].addAndMakeVisible (right[s]);
        left[s].onClick = [this, s] { proc.swapSlots (s, s - 1); };
        right[s].onClick = [this, s] { proc.swapSlots (s, s + 1); };
        left[s].setEnabled (s > 0); right[s].setEnabled (s < kSlots - 1);
        for (int k = 0; k < 3; ++k)
        {
            const char* ids[] = { "p1", "p2", "p3" };
            ck[s].push_back (knob (sp[s], sid (s, ids[k]), "P" + juce::String (k + 1), [this, s, k] (double v)
            {
                return fm::chain ((int) proc.apvts.getRawParameterValue (sid (s, "type"))->load(), k, v);
            }));
        }
        ck[s].push_back (knob (sp[s], sid (s, "mix"), "MIX", fm::pct));
    }
    tick();
}

void ChainPage::resized()
{
    auto r = getLocalBounds();
    flowP.setBounds (r.removeFromTop (64)); r.removeFromTop (8);
    shuffle.setBounds (flowP.getWidth() - 86, 4, 80, 20);
    flow.setBounds (flowP.body().reduced (0, 2));
    const int cw = (r.getWidth() - 8) / 2, ch = (r.getHeight() - 16) / 3;
    for (int s = 0; s < kSlots; ++s)
    {
        sp[s].setBounds (r.getX() + (s % 2) * (cw + 8), r.getY() + (s / 2) * (ch + 8), cw, ch);
        const int x = sp[s].titleRight();
        on[s]->setBounds (x, 4, 36, 20);
        type[s]->setBounds (x + 42, 4, cw - x - 42 - 64, 20);
        left[s].setBounds (cw - 60, 4, 26, 20); right[s].setBounds (cw - 32, 4, 26, 20);
        auto b = sp[s].body();
        row (asComps (ck[s]), b.withSizeKeepingCentre (b.getWidth(), juce::jmin (b.getHeight(), 90)));
    }
}

void ChainPage::tick()
{
    flow.repaint();
    for (int s = 0; s < kSlots; ++s)
    {
        const int t = type[s]->getSelectedItemIndex();
        for (int k = 0; k < 3; ++k) { ck[s][(size_t) k]->setLabel (fxParamLabel (t, k)); ck[s][(size_t) k]->repaint(); }
        type[s]->setTooltip (fxHint (t));
        const float a = on[s]->getToggleState() ? 1.0f : 0.4f;
        for (auto* k : ck[s]) if (k->getAlpha() != a) k->setAlpha (a);
    }
}

//==============================================================================
void Scope::refresh()
{
    if (! hold)
    {
        const int w = proc.scopeW.load();
        const int n = (int) snapL.size();
        for (int i = 0; i < n; ++i)
        {
            const int idx = (w - n + i) & (DadoProcessor::kScope - 1);
            snapL[(size_t) i] = proc.scopeL[idx]; snapR[(size_t) i] = proc.scopeR[idx];
        }
    }
    repaint();
}

void Scope::paint (juce::Graphics& g)
{
    const auto& k = skOf (*this);
    auto r = getLocalBounds().toFloat().reduced (1.0f);
    auto sq = squircle (r);
    g.setColour (k.body); g.fillPath (sq);
    g.saveState();
    g.reduceClipRegion (sq);
    g.setColour (k.text.withAlpha (0.07f));
    for (int i = 1; i < 8; ++i)
    {
        g.fillRect (r.getX() + r.getWidth() * (float) i / 8.0f - 0.5f, r.getY(), 1.0f, r.getHeight());
        g.fillRect (r.getX(), r.getY() + r.getHeight() * (float) i / 8.0f - 0.5f, r.getWidth(), 1.0f);
    }
    g.setColour (k.text.withAlpha (0.14f));
    g.fillRect (r.getCentreX() - 0.75f, r.getY(), 1.5f, r.getHeight());
    g.fillRect (r.getX(), r.getCentreY() - 0.75f, r.getWidth(), 1.5f);

    const int n = (int) snapL.size();
    juce::Path p;
    if (mode == 0)
    {
        const float sr = proc.uiSr.load();
        const float period = sr / juce::jmax (20.0f, proc.uiScopeFreq.load());
        const int win = juce::jlimit (128, 2048, (int) (period * 2.0f));
        int start = n - win - 1;
        for (int i = n - win - 2; i > juce::jmax (1, n - win - 2 - (int) period * 2); --i)
        {
            const float a = snapL[(size_t) i - 1] + snapR[(size_t) i - 1], b = snapL[(size_t) i] + snapR[(size_t) i];
            if (a < 0.0f && b >= 0.0f) { start = i; break; }
        }
        float peak = 0.05f;
        for (int i = 0; i < win; ++i) peak = juce::jmax (peak, std::abs ((snapL[(size_t) (start + i)] + snapR[(size_t) (start + i)]) * 0.5f));
        const float gain = 0.42f / juce::jmax (0.25f, peak);
        for (int i = 0; i < win; ++i)
        {
            const float v = (snapL[(size_t) (start + i)] + snapR[(size_t) (start + i)]) * 0.5f;
            const float x = r.getX() + 10.0f + (r.getWidth() - 20.0f) * (float) i / (float) (win - 1);
            const float y = r.getCentreY() - v * gain * r.getHeight();
            if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
        }
        g.setColour (k.curve);
        g.strokePath (p, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    else
    {
        float peak = 0.05f;
        for (int i = n - 1024; i < n; ++i) peak = juce::jmax (peak, juce::jmax (std::abs (snapL[(size_t) i]), std::abs (snapR[(size_t) i])));
        const float gain = 0.36f / juce::jmax (0.2f, peak) * r.getWidth();
        for (int i = n - 1024; i < n; ++i)
        {
            const float l = snapL[(size_t) i], rr = snapR[(size_t) i];
            const float x = r.getCentreX() + (l - rr) * 0.707f * gain, y = r.getCentreY() - (l + rr) * 0.707f * gain;
            if (i == n - 1024) p.startNewSubPath (x, y); else p.lineTo (x, y);
        }
        g.setColour (k.curve.withAlpha (0.85f));
        g.strokePath (p, juce::PathStrokeType (1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    g.restoreState();

    g.setFont (uiFont (10.0f, true));
    g.setColour (k.text.withAlpha (0.7f));
    g.drawText (mode == 0 ? "WAVE" : "XY", (int) r.getX() + 22, (int) r.getY() + 14, 60, 14, juce::Justification::centredLeft);
    if (hold) { g.setColour (k.accent); g.drawText ("HOLD", (int) r.getRight() - 82, (int) r.getY() + 14, 60, 14, juce::Justification::centredRight); }
    else
    {
        juce::String notes;
        for (auto& nn : proc.uiNotes) { const int v = nn.load(); if (v >= 0) { notes = midiName (v); break; } }
        g.drawText (notes, (int) r.getRight() - 82, (int) r.getY() + 14, 60, 14, juce::Justification::centredRight);
    }
}

//==============================================================================
Root::Root (DadoProcessor& p, Look& l) : proc (p), look (l), scope (p)
{
    setLookAndFeel (&look);
    juce::PropertiesFile::Options o;
    o.applicationName = "DADO"; o.filenameSuffix = ".settings"; o.folderName = "tronkol"; o.osxLibrarySubFolder = "Application Support";
    settings = std::make_unique<juce::PropertiesFile> (o);
    const int skinIdx = juce::jlimit (0, (int) skins().size() - 1, settings->getIntValue ("skin", 0));
    look.setSkin (skins()[(size_t) skinIdx]);

    addAndMakeVisible (scope);
    scope.setTooltip ("Squircle scope. WAVE is locked to the lowest playing note, XY shows the stereo image.");
    for (auto* b : { &bWave, &bXY }) { b->setClickingTogglesState (true); b->setRadioGroupId (4201); addAndMakeVisible (*b); }
    bWave.setToggleState (true, juce::dontSendNotification);
    bWave.onClick = [this] { scope.mode = 0; scope.repaint(); };
    bXY.onClick = [this] { scope.mode = 1; scope.repaint(); };
    bHold.setClickingTogglesState (true); addAndMakeVisible (bHold);
    bHold.getProperties().set ("solo", true);
    bHold.onClick = [this] { scope.hold = bHold.getToggleState(); };

    kEntropy = std::make_unique<Knob> (proc, "entropy", "ENTROPY", fm::pct, false, true);
    kEntropy->s.setTooltip ("Master randomness: scales every CHAOS, DRIFT, mod amount and how often the register rerolls. 50% = as set.");
    kWidth = std::make_unique<Knob> (proc, "width", "WIDTH", fm::pct);
    kOut = std::make_unique<Knob> (proc, "out", "OUTPUT", fm::db);
    for (auto* k : { kEntropy.get(), kWidth.get(), kOut.get() }) addAndMakeVisible (*k);

    for (auto* b : { &bRoll, &bNudge, &bUndo, &bRollPage }) addAndMakeVisible (*b);
    bRoll.setTooltip ("Randomize everything (keeps output, tempo, seed)");
    bNudge.setTooltip ("Small random push on every parameter");
    bUndo.setTooltip ("Undo the last roll / nudge / shuffle / preset");
    bRollPage.setTooltip ("Randomize only this page");
    bRoll.onClick = [this] { proc.roll (DadoProcessor::secAll, 1.0f); };
    bNudge.onClick = [this] { proc.roll (DadoProcessor::secAll, 0.15f); };
    bUndo.onClick = [this] { proc.undo(); };
    bRollPage.onClick = [this] { proc.roll (page, 1.0f); };

    presetBox.addItemList (DadoProcessor::presetNames(), 1);
    presetBox.setSelectedId (proc.currentPreset + 1, juce::dontSendNotification);
    presetBox.onChange = [this] { if (presetBox.getSelectedId() > 0) proc.applyPreset (presetBox.getSelectedId() - 1); };
    presetBox.setTooltip ("Presets");
    addAndMakeVisible (presetBox);
    for (auto& s : skins()) skinBox.addItem (s.name, skinBox.getNumItems() + 1);
    skinBox.setSelectedId (skinIdx + 1, juce::dontSendNotification);
    skinBox.onChange = [this] { setSkin (skinBox.getSelectedId() - 1); };
    skinBox.setTooltip ("Skin");
    addAndMakeVisible (skinBox);

    clip.setInterceptsMouseClicks (false, true);
    strip.setInterceptsMouseClicks (false, true);
    addAndMakeVisible (clip);
    clip.addAndMakeVisible (strip);
    pages[0] = std::make_unique<GenPage> (proc);
    pages[1] = std::make_unique<DicePage> (proc);
    pages[2] = std::make_unique<ModPage> (proc);
    pages[3] = std::make_unique<ChainPage> (proc);
    for (auto& pg : pages) strip.addAndMakeVisible (*pg);
    barX = barFrom = barTo = (float) tabRect (0).getX();

    setSize (W, H);
    startTimerHz (60);
}

void Root::setSkin (int idx)
{
    idx = juce::jlimit (0, (int) skins().size() - 1, idx);
    look.setSkin (skins()[(size_t) idx]);
    skinBox.setSelectedId (idx + 1, juce::dontSendNotification);
    settings->setValue ("skin", idx);
    settings->saveIfNeeded();
    if (auto* top = getTopLevelComponent()) top->repaint();
    sendLookAndFeelChange();
    repaint();
}

void Root::resized()
{
    scope.setBounds (14, 60, 296, 296);
    bWave.setBounds (14, 364, 96, 24); bXY.setBounds (114, 364, 96, 24); bHold.setBounds (214, 364, 96, 24);
    kEntropy->setBounds (14, 394, 100, 86); kWidth->setBounds (114, 394, 98, 86); kOut->setBounds (212, 394, 98, 86);
    bRoll.setBounds (14, 488, 96, 26); bNudge.setBounds (114, 488, 96, 26); bUndo.setBounds (214, 488, 96, 26);
    bRollPage.setBounds (536, 11, 100, 24);
    presetBox.setBounds (644, 11, 210, 24);
    skinBox.setBounds (862, 11, 104, 24);
    clip.setBounds (332, 58, 636, 488);
    strip.setBounds (-page * 636, 0, 4 * 636, 488);
    for (int i = 0; i < 4; ++i) pages[i]->setBounds (i * 636, 0, 636, 488);
}

void Root::goTo (int pg)
{
    pg = juce::jlimit (0, 3, pg);
    if (pg == page) return;
    page = pg;
    fromX = (float) strip.getX(); toX = (float) (-pg * 636);
    barFrom = barX; barTo = (float) tabRect (pg).getX();
    animStart = juce::Time::getMillisecondCounterHiRes(); animating = true;
    static const char* names[] = { "ROLL GEN", "ROLL DICE", "ROLL MOD", "ROLL CHAIN" };
    bRollPage.setButtonText (names[pg]);
    repaint (0, 0, W, 48);
}

void Root::prepareSnapshot (int pg)
{
    page = juce::jlimit (0, 3, pg); animating = false;
    strip.setTopLeftPosition (-page * 636, 0);
    barX = (float) tabRect (page).getX();
    static const char* names[] = { "ROLL GEN", "ROLL DICE", "ROLL MOD", "ROLL CHAIN" };
    bRollPage.setButtonText (names[page]);
    scope.refresh();
    for (auto& pgc : pages) pgc->tick();
    lastMidi = proc.uiMidiFlash.load();
    litSeq = juce::Time::getMillisecondCounterHiRes() + 1000;
}

void Root::mouseDown (const juce::MouseEvent& e)
{
    for (int i = 0; i < 4; ++i) if (tabRect (i).contains (e.getPosition())) { goTo (i); return; }
}

void Root::timerCallback()
{
    const double now = juce::Time::getMillisecondCounterHiRes();
    if (animating)
    {
        const float t = juce::jlimit (0.0f, 1.0f, (float) ((now - animStart) / 600.0));
        const float e = (1.0f - std::exp2 (-7.0f * t)) / (1.0f - std::exp2 (-7.0f));
        strip.setTopLeftPosition (juce::roundToInt (fromX + (toX - fromX) * e), 0);
        barX = barFrom + (barTo - barFrom) * e;
        repaint (0, 36, W, 12);
        if (t >= 1.0f) animating = false;
    }
    if ((++frame & 1) == 0)
    {
        scope.refresh();
        for (int i = 0; i < 4; ++i) if (i == page || animating) pages[i]->tick();
        const int m = proc.uiMidiFlash.load(), s = proc.uiSeqFlash.load(), c = proc.uiClipFlash.load();
        if (m != lastMidi) { lastMidi = m; litMidi = now + 90; }
        if (s != lastSeq) { lastSeq = s; litSeq = now + 90; }
        if (c != lastClip) { lastClip = c; litClip = now + 300; }
        repaint (0, 516, 330, 30);
        repaint (0, H - 26, W, 26);
        if (presetBox.getSelectedId() != proc.currentPreset + 1) presetBox.setSelectedId (proc.currentPreset + 1, juce::dontSendNotification);
    }
}

void Root::paint (juce::Graphics& g)
{
    const auto& k = look.sk;
    g.fillAll (k.bg);

    // header
    g.setColour (k.band);
    g.fillRect (0, 0, W, 48);
    {
        // wordmark: fills the box, but with a capped horizontal stretch (letters keep their shape);
        // whatever width is left is spread as letter spacing
        juce::GlyphArrangement ga;
        ga.addLineOfText (uiFont (40.0f, true), "DADO", 0.0f, 0.0f);
        const auto box = juce::Rectangle<float> (14.0f, 10.0f, 160.0f, 28.0f);
        juce::Path tmp; ga.createPath (tmp);
        const auto nb = tmp.getBounds();
        const float ks = box.getHeight() / nb.getHeight();
        const float sx = juce::jlimit (1.0f, 1.12f, box.getWidth() / (nb.getWidth() * ks));
        const int ng = ga.getNumGlyphs();
        if (ng > 1)
        {
            // equal *visible* gaps between letters (glyph ink bounds, not advances)
            float inkW = 0;
            for (int i = 0; i < ng; ++i) inkW += ga.getBoundingBox (i, 1, true).getWidth();
            const float target = box.getWidth() / (ks * sx);
            const float gap = juce::jmax (0.0f, (target - inkW) / (float) (ng - 1));
            float x = nb.getX();
            for (int i = 0; i < ng; ++i)
            {
                const auto gb = ga.getBoundingBox (i, 1, true);
                ga.moveRangeOfGlyphs (i, 1, x - gb.getX(), 0.0f);
                x += gb.getWidth() + gap;
            }
        }
        juce::Path wm; ga.createPath (wm);
        const auto b2 = wm.getBounds();
        wm.applyTransform (juce::AffineTransform::translation (-b2.getX(), -b2.getY()).scaled (ks * sx, ks).translated (box.getX(), box.getY()));
        g.setColour (k.strong);
        g.fillPath (wm);
        g.strokePath (wm, juce::PathStrokeType (1.1f));
    }
    static const char* tabs[] = { "GEN", "DICE", "MOD", "CHAIN" };
    for (int i = 0; i < 4; ++i)
    {
        g.setColour (i == page ? k.strong : k.text.withAlpha (0.55f));
        g.setFont (uiFont (11.5f, true));
        g.drawText (tabs[i], tabRect (i), juce::Justification::centred);
    }
    g.setColour (k.accent);
    g.fillRoundedRectangle (barX + 14.0f, 39.0f, (float) tabRect (0).getWidth() - 28.0f, 3.0f, 1.5f);

    // meters
    auto meter = [&] (float pk, int y)
    {
        const auto r = juce::Rectangle<float> (14.0f, (float) y, 296.0f, 8.0f);
        g.setColour (k.body); g.fillRoundedRectangle (r, 3.0f);
        const float dbv = juce::Decibels::gainToDecibels (pk, -60.0f);
        const float nv = juce::jlimit (0.0f, 1.0f, (dbv + 48.0f) / 48.0f);
        g.setColour (dbv > -1.0f ? k.hot : k.arc);
        if (nv > 0.0f) g.fillRoundedRectangle (r.withWidth (juce::jmax (4.0f, r.getWidth() * nv)), 3.0f);
    };
    meter (proc.uiPeakL.load(), 524);
    meter (proc.uiPeakR.load(), 536);

    // footer
    g.setColour (k.band);
    g.fillRect (0, H - 26, W, 26);
    const double now = juce::Time::getMillisecondCounterHiRes();
    auto light = [&] (int x, const char* name, bool lit, juce::Colour c)
    {
        g.setColour (lit ? c : k.text.withAlpha (0.2f));
        g.fillPath (squircle ({ (float) x, (float) H - 17.0f, 9.0f, 9.0f }));
        g.setColour (k.text);
        g.setFont (uiFont (10.0f, true));
        g.drawText (name, x + 14, H - 26, 40, 26, juce::Justification::centredLeft);
    };
    light (16, "MIDI", now < litMidi, k.accent);
    light (70, "STEP", now < litSeq, k.arc);
    light (124, "RUN", proc.uiSeqRunning.load() != 0, k.fill);
    light (172, "CLIP", now < litClip, k.hot);

    g.setColour (k.text);
    g.setFont (uiFont (11.0f));
    juce::String notes;
    for (auto& n : proc.uiNotes) { const int v = n.load(); if (v >= 0) notes << midiName (v) << "  "; }
    g.drawText ("VOICES " + juce::String (proc.uiVoices.load()) + "/" + juce::String (kVoices), 240, H - 26, 90, 26, juce::Justification::centredLeft);
    g.setColour (k.strong);
    g.drawText (notes, 340, H - 26, 380, 26, juce::Justification::centredLeft);
    g.setColour (k.text);
    const auto sc = scaleDefs()[(size_t) proc.apvts.getRawParameterValue ("scale")->load()].name;
    g.drawText (noteNames()[(int) proc.apvts.getRawParameterValue ("root")->load()] + " " + sc + "   SEED "
                    + juce::String ((int) proc.apvts.getRawParameterValue ("seed")->load())
                    + (proc.apvts.getRawParameterValue ("seedLock")->load() > 0.5f ? " (LOCK)" : ""),
                W - 330, H - 26, 316, 26, juce::Justification::centredRight);
}

//==============================================================================
DadoEditor::DadoEditor (DadoProcessor& p) : AudioProcessorEditor (p)
{
    setLookAndFeel (&look);
    root = std::make_unique<dado::Root> (p, look);
    addAndMakeVisible (*root);
    setResizable (true, true);
    setResizeLimits (dado::Root::W * 3 / 4, dado::Root::H * 3 / 4, dado::Root::W * 2, dado::Root::H * 2);
    getConstrainer()->setFixedAspectRatio ((double) dado::Root::W / (double) dado::Root::H);
    setSize (dado::Root::W, dado::Root::H);
}

DadoEditor::~DadoEditor()
{
    root->setLookAndFeel (nullptr);
    root.reset();
    setLookAndFeel (nullptr);
}

void DadoEditor::resized()
{
    root->setBounds (0, 0, dado::Root::W, dado::Root::H);
    root->setTransform (juce::AffineTransform::scale ((float) getWidth() / (float) dado::Root::W));
}
