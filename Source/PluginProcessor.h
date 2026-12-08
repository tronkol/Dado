#pragma once
#include "Engine.h"

class DadoProcessor : public juce::AudioProcessor
{
public:
    DadoProcessor();
    ~DadoProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "DADO"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 6.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    juce::AudioProcessorValueTreeState apvts;

    // presets / dice (message thread)
    static const juce::StringArray& presetNames();
    void applyPreset (int index);
    enum Section { secGen, secDice, secMod, secChain, secAll };
    void roll (int section, float amount);
    bool undo();
    bool canUndo() const { return ! undoStack.empty(); }
    void swapSlots (int a, int b);
    void shuffleChain();
    void newSeed();
    void setParam (const juce::String& id, float plainValue);
    int currentPreset = 0;

    // UI feed (audio thread writes, UI reads)
    static constexpr int kScope = 8192;
    float scopeL[kScope] {}, scopeR[kScope] {};
    std::atomic<int> scopeW { 0 };
    std::atomic<int> uiNotes[dado::kVoices];
    std::atomic<float> uiRegPitch[dado::kReg], uiRegGate[dado::kReg];
    std::atomic<int> uiRegPos { -1 }, uiRegLen { 16 };
    std::atomic<float> uiModHist[dado::kMods][128];
    std::atomic<int> uiModW { 0 };
    std::atomic<int> uiMidiFlash { 0 }, uiSeqFlash { 0 }, uiClipFlash { 0 }, uiVoices { 0 }, uiSeqRunning { 0 };
    std::atomic<float> uiPeakL { 0 }, uiPeakR { 0 }, uiScopeFreq { 110.0f };
    std::atomic<float> uiSr { 48000.0f };

private:
    struct P
    {
        std::atomic<float>* entropy, *out, *width, *seed, *seedLock, *velSens;
        std::atomic<float>* gOn[3], *gAlgo[3], *gOct[3], *gSemi[3], *gFine[3], *gLevel[3], *gChaos[3], *gColor[3], *gDrift[3], *gPan[3];
        std::atomic<float>* fType, *fCut, *fReso, *fEnv, *fDecay, *fKey, *fRand, *fVel;
        std::atomic<float>* aAtt, *aDec, *aSus, *aRel, *aRand;
        std::atomic<float>* seqOn, *seqMode, *seqRate, *seqDensity, *seqLock, *seqLength, *seqRange, *seqBase, *seqSwing, *seqBpm,
                          *seqGate, *seqGateRnd, *seqVelRnd, *seqChord, *seqRatchet, *midiRnd;
        std::atomic<float>* root, *scale, *quant;
        std::atomic<float>* mShape[4], *mRate[4], *mDest[4], *mAmt[4], *mSlew[4];
        std::atomic<float>* cOn[6], *cType[6], *cP1[6], *cP2[6], *cP3[6], *cMix[6];
    } p {};

    void startNote (int note, float vel, bool fromSeq, int gateSamples, int srcKey, const dado::VoiceCtl& c);
    void doStep (int stepSamples, const dado::VoiceCtl& c, float densMod, float gateMod);
    void reseed();

    double sr = 48000.0;
    dado::Scale scale;
    dado::Voice voices[dado::kVoices];
    dado::ChaosMod mods[dado::kMods];
    dado::FxSlot slots[dado::kSlots];
    dado::SeqReg reg;
    dado::Rng rngMaster;
    uint64_t ageCounter = 0;
    double seqCounter = 0; int stepIndex = 0; int64_t lastHostStep = -1;
    bool wasPlaying = false; float lastSeqOn = -1; int lastSeed = -1;
    std::vector<int> held;
    struct Ratchet { int left = 0; int interval = 0; int counter = 0; int notes[3] {}; int nn = 0; float vel = 1; int gate = 0; } ratchet;
    float outGain = 0.5f; int modHistCounter = 0;
    std::vector<std::pair<int, juce::MidiMessage>> events;

    std::vector<juce::ValueTree> undoStack;
    void pushUndo();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DadoProcessor)
};
