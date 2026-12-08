// Headless test tool: renders demo audio for every preset (with NaN / level / CPU checks)
// and PNG screenshots of every page and skin. Not part of the plugin.
#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"
#include <juce_audio_formats/juce_audio_formats.h>

static void runAudio (DadoProcessor& p, double seconds, juce::AudioBuffer<float>* out, double& cpuSec, bool& bad, float& peak, double& rms)
{
    const int bs = 512;
    juce::AudioBuffer<float> buf (2, bs);
    juce::MidiBuffer midi;
    const int blocks = (int) (seconds * 48000.0 / bs);
    if (out) out->setSize (2, blocks * bs);
    double sum = 0; peak = 0; bad = false;
    const auto t0 = juce::Time::getMillisecondCounterHiRes();
    for (int b = 0; b < blocks; ++b)
    {
        midi.clear();
        p.processBlock (buf, midi);
        for (int c = 0; c < 2; ++c)
        {
            auto* d = buf.getReadPointer (c);
            for (int i = 0; i < bs; ++i)
            {
                if (! std::isfinite (d[i])) bad = true;
                peak = juce::jmax (peak, std::abs (d[i])); sum += d[i] * d[i];
            }
            if (out) out->copyFrom (c, b * bs, buf, c, 0, bs);
        }
    }
    cpuSec = (juce::Time::getMillisecondCounterHiRes() - t0) / 1000.0;
    rms = std::sqrt (sum / (2.0 * blocks * bs));
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const juce::String mode = argc > 1 ? argv[1] : "audio";
    const juce::File outDir = juce::File::getCurrentWorkingDirectory().getChildFile ("render_out");
    outDir.createDirectory();

    if (mode == "font")
    {
        for (bool b : { false, true })
        {
            auto f = dado::uiFont (40.0f, b);
            auto tf = f.getTypefacePtr();
            printf ("bold=%d -> %s / %s\n", (int) b, tf->getName().toRawUTF8(), tf->getStyle().toRawUTF8());
        }
        return 0;
    }
    if (mode == "diag")
    {
        const int pi = juce::String (argv[2]).getIntValue();
        for (int variant = 0; variant < 9; ++variant)
        {
            DadoProcessor p;
            p.setPlayConfigDetails (0, 2, 48000.0, 512);
            p.prepareToPlay (48000.0, 512);
            p.applyPreset (pi); p.setParam ("seqMode", 1); p.setParam ("seed", 100 + pi);
            if (variant >= 1 && variant <= 6) p.setParam (dado::sid (variant - 1, "on"), 0);
            if (variant == 7) for (int s = 0; s < 6; ++s) p.setParam (dado::sid (s, "on"), 0);
            if (variant == 8) { for (int s = 0; s < 6; ++s) p.setParam (dado::sid (s, "on"), 0); p.setParam ("fType", 0); p.setParam ("fCut", 20000); }
            double cpu = 0, rms = 0; bool bad = false; float peak = 0;
            runAudio (p, 8.0, nullptr, cpu, bad, peak, rms);
            printf ("variant %d rms %.1f dBFS\n", variant, juce::Decibels::gainToDecibels ((float) rms, -120.0f));
        }
        return 0;
    }
    if (mode == "algos")
    {
        for (int a = 0; a < dado::kNumAlgos; ++a)
        {
            DadoProcessor p;
            p.setPlayConfigDetails (0, 2, 48000.0, 512);
            p.prepareToPlay (48000.0, 512);
            p.setParam ("seqMode", 1);
            p.setParam ("gA_algo", (float) a); p.setParam ("gB_on", 0); p.setParam ("gA_drift", 0);
            for (int s = 0; s < 6; ++s) p.setParam (dado::sid (s, "on"), 0);
            for (int m = 0; m < 4; ++m) p.setParam (dado::mid (m, "dest"), 0);
            p.setParam ("seqDensity", 1); p.setParam ("seqGate", 1); p.setParam ("seqGateRnd", 0); p.setParam ("seqVelRnd", 0);
            p.setParam ("seqChord", 0); p.setParam ("seqRatchet", 0); p.setParam ("aSus", 1); p.setParam ("aRand", 0);
            p.setParam ("fCut", 20000); p.setParam ("fEnv", 0); p.setParam ("fRand", 0); p.setParam ("fKey", 0); p.setParam ("out", 0);
            p.setParam ("seqRate", 2);
            double cpu = 0, rms = 0; bool bad = false; float peak = 0;
            runAudio (p, 4.0, nullptr, cpu, bad, peak, rms);
            printf ("%-12s rms %.1f dBFS  peak %.2f  cpu %.2f%%%s\n", dado::algoNames()[a].toRawUTF8(),
                    juce::Decibels::gainToDecibels ((float) rms, -120.0f), peak, 100.0 * cpu / 4.0, bad ? " NaN" : "");
        }
        return 0;
    }
    if (mode == "audio")
    {
        const double secs = argc > 2 ? juce::String (argv[2]).getDoubleValue() : 12.0;
        for (int pi = 0; pi < DadoProcessor::presetNames().size(); ++pi)
        {
            DadoProcessor p;
            p.setPlayConfigDetails (0, 2, 48000.0, 512);
            p.prepareToPlay (48000.0, 512);
            p.applyPreset (pi);
            p.setParam ("seqMode", 1);
            p.setParam ("seed", (float) (100 + pi));
            juce::AudioBuffer<float> out;
            double cpu = 0, rms = 0; bool bad = false; float peak = 0;
            runAudio (p, secs, &out, cpu, bad, peak, rms);
            const auto name = DadoProcessor::presetNames()[pi];
            printf ("%-18s peak %.3f  rms %.4f (%.1f dBFS)  cpu %.1f%% of realtime %s\n", name.toRawUTF8(), peak, rms,
                    juce::Decibels::gainToDecibels ((float) rms, -120.0f), 100.0 * cpu / secs, bad ? "  NaN!!" : "");
            auto f = outDir.getChildFile ("DADO demo " + juce::String (pi + 1).paddedLeft ('0', 2) + " " + name + ".wav");
            f.deleteFile();
            juce::WavAudioFormat wav;
            if (auto os = std::unique_ptr<juce::OutputStream> (f.createOutputStream()))
                if (auto* w = wav.createWriterFor (os.get(), 48000.0, 2, 24, {}, 0))
                {
                    os.release();
                    std::unique_ptr<juce::AudioFormatWriter> wr (w);
                    wr->writeFromAudioSampleBuffer (out, 0, out.getNumSamples());
                }
        }
        // torture: random rolls
        DadoProcessor p;
        p.setPlayConfigDetails (0, 2, 48000.0, 512);
        p.prepareToPlay (48000.0, 512);
        p.setParam ("seqMode", 1);
        int badCount = 0; float worst = 0;
        for (int r = 0; r < 60; ++r)
        {
            p.roll (DadoProcessor::secAll, 1.0f);
            p.setParam ("entropy", (float) (r % 5) / 4.0f);
            double cpu = 0, rms = 0; bool bad = false; float peak = 0;
            runAudio (p, 2.0, nullptr, cpu, bad, peak, rms);
            if (bad) ++badCount;
            worst = juce::jmax (worst, (float) (100.0 * cpu / 2.0));
        }
        printf ("random rolls: 60 x 2s, NaN in %d, worst cpu %.1f%%\n", badCount, worst);
        return 0;
    }

    // screenshots
    DadoProcessor p;
    p.setPlayConfigDetails (0, 2, 48000.0, 512);
    p.prepareToPlay (48000.0, 512);
    p.setParam ("seqMode", 1);
    p.setParam ("seed", 777);
    std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
    auto* e = dynamic_cast<DadoEditor*> (ed.get());
    const float scale = argc > 2 ? juce::String (argv[2]).getFloatValue() : 1.5f;
    auto shot = [&] (const juce::String& name)
    {
        auto img = e->createComponentSnapshot (e->getLocalBounds(), true, scale);
        auto f = outDir.getChildFile (name + ".png");
        f.deleteFile();
        juce::FileOutputStream fos (f);
        juce::PNGImageFormat png; png.writeImageToStream (img, fos);
    };
    double cpu, rms; bool bad; float peak;
    static const char* pn[] = { "GEN", "DICE", "MOD", "CHAIN" };
    for (int s = 0; s < (int) dado::skins().size(); ++s)
    {
        e->root->setSkin (s);
        for (int pg = 0; pg < 4; ++pg)
        {
            runAudio (p, 1.3, nullptr, cpu, bad, peak, rms);
            e->root->prepareSnapshot (pg);
            if (s == 0 || pg == 0) shot ("DADO " + dado::skins()[(size_t) s].name + " " + juce::String (pg + 1) + " " + pn[pg]);
        }
    }
    e->root->setSkin (0);
    return 0;
}
