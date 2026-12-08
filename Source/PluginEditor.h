#pragma once
#include "PluginProcessor.h"
#include "Look.h"

namespace dado
{
using Fmt = std::function<juce::String (double)>;
inline Look& lookOf (const juce::Component& c) { return static_cast<Look&> (c.getLookAndFeel()); }
inline const Skin& skOf (const juce::Component& c) { return lookOf (c).sk; }

//==============================================================================
struct Knob : juce::Component
{
    Knob (DadoProcessor& p, const juce::String& id, const juce::String& lbl, Fmt f, bool bipolar = false, bool big = false);
    void paint (juce::Graphics&) override;
    void resized() override;
    void setLabel (const juce::String& l) { if (l != label) { label = l; repaint(); } }
    juce::Slider s;
    juce::String label;
    Fmt fmt;
    bool isBig = false;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att;
};

struct Panel : juce::Component
{
    juce::String title;
    explicit Panel (const juce::String& t = {}) : title (t) { setInterceptsMouseClicks (false, true); }
    void paint (juce::Graphics&) override;
    juce::Rectangle<int> body() const { return getLocalBounds().withTrimmedTop (28).reduced (6, 0).withTrimmedBottom (2); }
    int titleRight() const;
};

// base for the 4 pages: owns controls + attachments
struct Page : juce::Component
{
    explicit Page (DadoProcessor& pr) : proc (pr) {}
    virtual void tick() {}
    Knob* knob (Panel& on, const juce::String& id, const juce::String& lbl, Fmt f, bool bip = false);
    juce::ComboBox* combo (Panel& on, const juce::String& id, const juce::StringArray& items);
    juce::TextButton* toggle (Panel& on, const juce::String& id, const juce::String& text);
    static void row (const std::vector<juce::Component*>& cs, juce::Rectangle<int> area);

    DadoProcessor& proc;
    std::vector<std::unique_ptr<Knob>> knobs;
    std::vector<std::unique_ptr<juce::ComboBox>> combos;
    std::vector<std::unique_ptr<juce::TextButton>> buttons;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment>> catts;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>> batts;
};

struct GenPage : Page
{
    explicit GenPage (DadoProcessor&);
    void resized() override;
    void tick() override;
    Panel gp[3], fp { "VOICE FILTER" };
    juce::TextButton* on[3] {}; juce::ComboBox* algo[3] {}; juce::ComboBox* ftype = nullptr;
    std::vector<Knob*> gk[3], fk;
    Knob* chaosK[3] {}; Knob* colorK[3] {};
};

struct ScaleView : juce::Component, public juce::SettableTooltipClient
{
    explicit ScaleView (DadoProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    DadoProcessor& proc;
};

struct RegisterView : juce::Component, public juce::SettableTooltipClient
{
    explicit RegisterView (DadoProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    DadoProcessor& proc;
};

struct DicePage : Page
{
    explicit DicePage (DadoProcessor&);
    void resized() override;
    void tick() override { scaleView.repaint(); regView.repaint(); }
    Panel seqP { "DICE SEQUENCER" }, phrP { "PHRASING" }, scP { "SCALE" }, regP { "REGISTER" };
    juce::TextButton* seqOn = nullptr; juce::ComboBox* mode = nullptr; juce::ComboBox* rate = nullptr;
    juce::ComboBox* root = nullptr; juce::ComboBox* scale = nullptr;
    std::vector<Knob*> sk, pk; Knob* quant = nullptr; Knob* seed = nullptr;
    juce::TextButton* seedLock = nullptr; juce::TextButton newSeed { "NEW" };
    ScaleView scaleView; RegisterView regView;
};

struct ModTrace : juce::Component
{
    ModTrace (DadoProcessor& p, int i) : proc (p), idx (i) {}
    void paint (juce::Graphics&) override;
    DadoProcessor& proc; int idx;
};

struct ModPage : Page
{
    explicit ModPage (DadoProcessor&);
    void resized() override;
    void tick() override { for (auto& t : traces) t->repaint(); }
    Panel envP { "ENVELOPE" }, mp[4];
    std::vector<Knob*> ek, mk[4];
    juce::ComboBox* shape[4] {}; juce::ComboBox* dest[4] {};
    std::vector<std::unique_ptr<ModTrace>> traces;
};

struct FlowStrip : juce::Component
{
    explicit FlowStrip (DadoProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    DadoProcessor& proc;
};

struct ChainPage : Page
{
    explicit ChainPage (DadoProcessor&);
    void resized() override;
    void tick() override;
    Panel flowP { "CHAIN" }, sp[6];
    FlowStrip flow;
    juce::TextButton shuffle { "SHUFFLE" };
    juce::TextButton* on[6] {}; juce::ComboBox* type[6] {};
    juce::TextButton left[6], right[6];
    std::vector<Knob*> ck[6];
};

struct Scope : juce::Component, public juce::SettableTooltipClient
{
    explicit Scope (DadoProcessor& p) : proc (p) { snapL.assign (4096, 0.0f); snapR.assign (4096, 0.0f); }
    void refresh();
    void paint (juce::Graphics&) override;
    DadoProcessor& proc;
    int mode = 0; bool hold = false;
    std::vector<float> snapL, snapR;
};

//==============================================================================
class Root : public juce::Component, private juce::Timer
{
public:
    Root (DadoProcessor&, Look&);
    ~Root() override { stopTimer(); }
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void setSkin (int idx);
    void prepareSnapshot (int pg);   // used by the headless renderer
    static constexpr int W = 980, H = 580;

private:
    void timerCallback() override;
    void goTo (int page);
    juce::Rectangle<int> tabRect (int i) const { return { 192 + i * 78, 8, 74, 30 }; }

    DadoProcessor& proc; Look& look;
    Scope scope;
    juce::TextButton bWave { "WAVE" }, bXY { "XY" }, bHold { "HOLD" };
    std::unique_ptr<Knob> kEntropy, kWidth, kOut;
    juce::TextButton bRoll { "ROLL ALL" }, bNudge { "NUDGE" }, bUndo { "UNDO" }, bRollPage { "ROLL GEN" };
    juce::ComboBox presetBox, skinBox;
    juce::Component clip, strip;
    std::unique_ptr<Page> pages[4];
    int page = 0; float fromX = 0, toX = 0; double animStart = 0; bool animating = false;
    float barFrom = 0, barTo = 0, barX = 0;
    int frame = 0;
    int lastMidi = 0, lastSeq = 0, lastClip = 0; double litMidi = 0, litSeq = 0, litClip = 0;
    std::unique_ptr<juce::PropertiesFile> settings;
};
} // namespace dado

class DadoEditor : public juce::AudioProcessorEditor
{
public:
    explicit DadoEditor (DadoProcessor&);
    ~DadoEditor() override;
    void resized() override;
    void paint (juce::Graphics& g) override { g.fillAll (look.sk.bg); }

    dado::Look look;
    std::unique_ptr<dado::Root> root;
    juce::TooltipWindow tips { this, 700 };
};
