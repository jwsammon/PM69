// PM69 DRUM MASTER - plug-in tests (the real plug-in: genres, presets, LEARN, COMPARE, randomize + locks, state, mono, screen, licence)
#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"
#include "../Source/Presets.h"
#include "LicenceTests.h"
#include <iostream>
using pm69::factoryPresets;
using namespace pm69;

static int failures = 0;
static void check (bool ok, const juce::String& what) { std::cout << (ok ? "  PASS  " : "  FAIL  ") << what << "\n"; if (! ok) ++failures; }
static void pump (int ms) { juce::MessageManager::getInstance()->runDispatchLoopUntil (ms); }
static void setP (PM69AudioProcessor& p, const juce::String& id, float v) { if (auto* q = p.apvts.getParameter (id)) q->setValueNotifyingHost (q->convertTo0to1 (v)); }
static float getP (PM69AudioProcessor& p, const juce::String& id) { return p.apvts.getRawParameterValue (id)->load(); }
static constexpr double PI = 3.14159265358979323846;

// a drum loop: kick on every beat, snare on 2 and 4, 8th hats (120 BPM)
static std::vector<float> drumLoop (double sr, double secs, float gain = 0.5f)
{
    std::vector<float> x ((size_t) (secs * sr), 0.0f);
    juce::Random rnd (3);
    const double beat = 0.5;
    for (double t0 = 0; t0 < secs; t0 += beat)
    {
        const int b = (int) std::lround (t0 / beat);
        double ph = 0;
        for (int i = 0; i < (int) (0.35 * sr); ++i)
        {
            const size_t k = (size_t) (t0 * sr) + (size_t) i; if (k >= x.size()) break;
            const double t = i / sr, f = 48 + 140 * std::exp (-t / 0.03); ph += f / sr;
            x[k] += gain * (float) (std::sin (2 * PI * ph) * std::exp (-t / 0.15) * std::min (1.0, (0.35 - t) / 0.01));
        }
        if (b % 2 == 1)
            for (int i = 0; i < (int) (0.2 * sr); ++i)
            {
                const size_t k = (size_t) (t0 * sr) + (size_t) i; if (k >= x.size()) break;
                const double t = i / sr;
                x[k] += gain * 0.8f * (float) (0.5 * std::sin (2 * PI * 200 * t) * std::exp (-t / 0.05) + 0.6 * (rnd.nextFloat() * 2 - 1) * std::exp (-t / 0.06)) * (float) std::min (1.0, (0.2 - t) / 0.01);
            }
        for (int h = 0; h < 2; ++h)
        {
            float prev = 0;
            for (int i = 0; i < (int) (0.05 * sr); ++i)
            {
                const size_t k = (size_t) ((t0 + h * 0.25) * sr) + (size_t) i; if (k >= x.size()) break;
                const float w = rnd.nextFloat() * 2 - 1, hp = w - prev; prev = w;
                x[k] += gain * 0.25f * hp * (float) std::exp (-(i / sr) / 0.015) * (float) std::min (1.0, (0.05 - i / sr) / 0.005);
            }
        }
    }
    return x;
}

struct Out { std::vector<float> L, R; float peak = 0; bool finite = true; };
static Out play (PM69AudioProcessor& p, const std::vector<float>& in, int bs = 512)
{
    Out o; o.L.resize (in.size()); o.R.resize (in.size());
    juce::AudioBuffer<float> b (2, bs);
    for (size_t pos = 0; pos < in.size(); pos += (size_t) bs)
    {
        const int n = (int) std::min ((size_t) bs, in.size() - pos);
        b.setSize (2, n, false, false, true);
        for (int c = 0; c < 2; ++c) b.copyFrom (c, 0, in.data() + pos, n);
        juce::MidiBuffer m; p.processBlock (b, m);
        for (int i = 0; i < n; ++i)
        {
            const float l = b.getSample (0, i), r = b.getSample (1, i);
            o.L[pos + (size_t) i] = l; o.R[pos + (size_t) i] = r;
            if (! std::isfinite (l) || ! std::isfinite (r)) o.finite = false;
            o.peak = std::max (o.peak, std::max (std::abs (l), std::abs (r)));
        }
    }
    return o;
}
static double rmsOf (const std::vector<float>& x, size_t a = 0) { double s = 0; for (size_t i = a; i < x.size(); ++i) s += (double) x[i] * x[i]; return std::sqrt (s / (double) std::max ((size_t) 1, x.size() - a)); }

struct TestHead : juce::AudioPlayHead
{
    double bpm = 120;
    juce::Optional<PositionInfo> getPosition() const override { PositionInfo i; i.setBpm (bpm); i.setIsPlaying (true); return i; }
};

int main()
{
    juce::ScopedJuceInitialiser_GUI gui;
    const double sr = 48000; const int bs = 512;
    pm::Licence::testFolder = "PM Licence Tests PM69 main";
    const juce::File userDir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("PM69 test presets");
    userDir.deleteRecursively();
    PM69AudioProcessor::userFolderOverride = userDir.getFullPathName();
    const float ceilLin = juce::Decibels::decibelsToGain (-0.3f);

    PM69AudioProcessor proc;
    proc.setPlayConfigDetails (2, 2, sr, bs);
    proc.prepareToPlay (sr, bs);

    std::cout << "BASICS\n";
    check (! proc.acceptsMidi() && proc.getTotalNumInputChannels() == 2 && proc.getTotalNumOutputChannels() == 2, "effect: stereo in, stereo out");
    check (proc.getLatencySamples() == 127, "reports 127 samples latency (2.6 ms)");
    {
        juce::AudioProcessor::BusesLayout mono, st, bad;
        mono.inputBuses.add (juce::AudioChannelSet::mono()); mono.outputBuses.add (juce::AudioChannelSet::mono());
        st.inputBuses.add (juce::AudioChannelSet::stereo()); st.outputBuses.add (juce::AudioChannelSet::stereo());
        bad.inputBuses.add (juce::AudioChannelSet::mono()); bad.outputBuses.add (juce::AudioChannelSet::stereo());
        check (proc.checkBusesLayoutSupported (mono) && proc.checkBusesLayoutSupported (st) && ! proc.checkBusesLayoutSupported (bad), "mono and stereo tracks supported");
    }
    check (factoryPresets().size() == 23 && proc.presetName == "House Drums", "23 presets; opens on House Drums");

    std::cout << "\nPRESETS (on a drum loop: safe, and the genre presets make it louder)\n";
    {
        auto loop = drumLoop (sr, 6.0, 0.25f);
        const double inRms = rmsOf (loop, 48000);
        bool ok = true; juce::String bad, lv;
        for (int i = 0; i < (int) factoryPresets().size(); ++i)
        {
            proc.loadFactory (i); proc.engine.reset();
            auto o = play (proc, loop);
            const double gain = juce::Decibels::gainToDecibels (rmsOf (o.L, 48000) / inRms);
            const bool isInit = i == 0;
            const bool good = o.finite && o.peak <= ceilLin + 1e-6f && (isInit ? std::abs (gain) < 1.0 : gain > 3.0);
            if (! good) { ok = false; bad << factoryPresets()[(size_t) i].name << " (" << juce::String (gain, 1) << " dB) "; }
            if (i % 2 == 1) lv << juce::String (factoryPresets()[(size_t) i].category) << " " << juce::String (proc.engine.outLufs.load(), 1) << "  ";
        }
        check (ok, "all 23 presets safe; Init stays clean, genre presets make it louder" + (bad.isEmpty() ? "" : ": " + bad));
        std::cout << "        (out LUFS before LEARN: " << lv << ")\n";
    }

    std::cout << "\nGENRE MENU\n";
    {
        bool ok = true;
        for (int g = 0; g < kNumGenres; ++g)
        {
            proc.applyGenre (g);
            if ((int) getP (proc, "genre") != g || ! proc.presetName.endsWith ("Drums")) ok = false;
        }
        check (ok, "each genre loads its starting point");
        setP (proc, "inDb", 4.5f); setP (proc, "ceiling", -1.0f); setP (proc, "lockMid", 1);
        proc.applyGenre (gTechno);
        check (std::abs (getP (proc, "inDb") - 4.5f) < 0.05f && std::abs (getP (proc, "ceiling") + 1.0f) < 0.05f && getP (proc, "lockMid") > 0.5f, "genres and presets keep your INPUT, CEILING and LOCKs");
        setP (proc, "inDb", 0); setP (proc, "ceiling", -0.3f); setP (proc, "lockMid", 0);
    }

    std::cout << "\nRANDOMIZE + LOCKS\n";
    {
        proc.applyGenre (gHouse);
        auto snap = [&] (const char* a, const char* b) { return std::make_pair (getP (proc, a), getP (proc, b)); };
        setP (proc, "lockLow", 1); setP (proc, "lockMid", 0); setP (proc, "lockHigh", 1);
        const auto lo = snap ("type1", "drive1"), hi = snap ("type3", "drive3"), md = snap ("type2", "drive2");
        const auto others = std::make_tuple (getP (proc, "thr"), getP (proc, "louder"), getP (proc, "kickDb"), getP (proc, "genre"));
        proc.randomizeDrive();
        check (snap ("type1", "drive1") == lo && snap ("type3", "drive3") == hi, "RANDOMIZE leaves locked bands alone");
        check (snap ("type2", "drive2") != md, "RANDOMIZE changes the unlocked band");
        check (std::make_tuple (getP (proc, "thr"), getP (proc, "louder"), getP (proc, "kickDb"), getP (proc, "genre")) == others, "RANDOMIZE only touches the saturation");
        setP (proc, "lockLow", 0); setP (proc, "lockHigh", 0);
        bool ok = true; auto loop = drumLoop (sr, 2.0, 0.3f);
        for (int k = 0; k < 40; ++k)
        {
            proc.applyGenre (k % kNumGenres); proc.randomizeDrive(); proc.engine.reset();
            auto o = play (proc, loop);
            if (! o.finite || o.peak > ceilLin + 1e-6f) ok = false;
            const int t1 = (int) getP (proc, "type1");
            if (t1 == stFuzz || t1 == stFold || t1 == stCrush || t1 == stRectify || t1 == stHardClip) ok = false;   // gentle types only on the low band
        }
        check (ok, "40 RANDOMIZEs across every genre: all safe, low band only gets kick-friendly types");
    }

    std::cout << "\nLEARN\n";
    {
        TestHead head; head.bpm = 120; proc.setPlayHead (&head);
        bool ok = true; juce::String rep;
        for (auto [g, lvl] : { std::pair<int, float> { gHouse, 0.06f }, { gHardTechno, 0.5f }, { gUKG, 0.2f } })
        {
            proc.applyGenre (g); setP (proc, "inDb", 0); proc.engine.reset();
            proc.startLearn();
            auto loop = drumLoop (sr, 40.0, lvl);
            play (proc, loop);
            const float out = proc.engine.outLufs.load();
            const bool good = proc.engine.learnPhase.load() == 0 && std::abs (out - genreTargetLufs (g)) < 1.5f && std::abs (getP (proc, "inDb")) > 0.5f;
            if (! good) ok = false;
            rep << genreName (g) << ": INPUT " << juce::String (getP (proc, "inDb"), 1) << ", LOUDER " << juce::String (getP (proc, "louder"), 1) << " > " << juce::String (out, 1) << " LUFS  ";
            // the settings stay: play again with no LEARN, same loudness
            proc.engine.reset(); play (proc, drumLoop (sr, 8.0, lvl));
            if (std::abs (proc.engine.outLufs.load() - out) > 1.0f) { ok = false; rep << "(changed after) "; }
        }
        check (ok, "LEARN sets INPUT and LOUDER and hits the target: " + rep);
        proc.startLearn(); play (proc, drumLoop (sr, 2.0, 0.2f)); const float before = getP (proc, "louder");
        proc.cancelLearn(); play (proc, drumLoop (sr, 1.0, 0.2f));
        check (proc.engine.learnPhase.load() == 0 && getP (proc, "louder") == before, "stopping LEARN changes nothing");
        proc.setPlayHead (nullptr);
    }

    std::cout << "\nCOMPARE\n";
    {
        proc.applyGenre (gTechno); setP (proc, "louder", 8); proc.engine.reset();
        auto loop = drumLoop (sr, 10.0, 0.15f);
        play (proc, loop); const float a = proc.engine.outLufs.load();
        setP (proc, "compare", 1); auto o = play (proc, drumLoop (sr, 5.0, 0.15f)); const float b = proc.engine.outLufs.load();
        setP (proc, "compare", 0);
        check (std::abs (a - b) < 1.0f && o.peak <= ceilLin + 1e-6f, "COMPARE: dry drums at the same loudness (" + juce::String (a, 1) + " vs " + juce::String (b, 1) + " LUFS)");
    }

    std::cout << "\nTEMPO + MONO\n";
    {
        TestHead head; head.bpm = 174; proc.setPlayHead (&head);
        juce::AudioBuffer<float> b (2, bs); b.clear(); juce::MidiBuffer m; proc.processBlock (b, m);
        check (std::abs (proc.currentBpm() - 174.0) < 1e-6, "reads the song tempo (LEARN = 8 bars at your tempo)");
        proc.setPlayHead (nullptr);
        PM69AudioProcessor pm; pm.setPlayConfigDetails (1, 1, sr, bs); pm.prepareToPlay (sr, bs); pm.applyGenre (gDnB);
        auto in = drumLoop (sr, 3.0, 0.4f);
        juce::AudioBuffer<float> mb (1, bs); bool fin = true; float pk = 0;
        for (size_t pos = 0; pos + (size_t) bs <= in.size(); pos += (size_t) bs)
        { mb.copyFrom (0, 0, in.data() + pos, bs); juce::MidiBuffer mm; pm.processBlock (mb, mm); for (int i = 0; i < bs; ++i) { const float v = mb.getSample (0, i); if (! std::isfinite (v)) fin = false; pk = std::max (pk, std::abs (v)); } }
        check (fin && pk <= ceilLin + 1e-6f && pk > 0.1f, "mono track works, under the ceiling");
    }

    std::cout << "\nSTATE + USER PRESETS\n";
    {
        proc.applyGenre (gBassline); setP (proc, "drive2", 66.0f); setP (proc, "type3", 8);
        juce::MemoryBlock mb; proc.getStateInformation (mb);
        PM69AudioProcessor p2; p2.setStateInformation (mb.getData(), (int) mb.getSize());
        bool same = true; for (auto* id : { "drive2", "type3", "genre", "thr", "louder", "kickHz" }) if (std::abs (getP (p2, id) - getP (proc, id)) > 1e-2f) same = false;
        check (same && p2.presetName == proc.presetName, "save / reload in a project keeps every setting");
        check (proc.saveUser ("My Bus") && userDir.getChildFile ("My Bus.pm69preset").existsAsFile(), "SAVE writes a .pm69preset");
        proc.loadFactory (0);
        check (proc.loadUser (userDir.getChildFile ("My Bus.pm69preset")) && std::abs (getP (proc, "drive2") - 66.0f) < 0.1f, "loading it brings the settings back");
    }

    std::cout << "\nOTHER SAMPLE RATES\n";
    for (double r2 : { 44100.0, 96000.0 })
    {
        PM69AudioProcessor p; p.setPlayConfigDetails (2, 2, r2, bs); p.prepareToPlay (r2, bs); p.applyGenre (gHouse);
        auto o = play (p, drumLoop (r2, 3.0, 0.3f));
        check (o.finite && o.peak <= ceilLin + 1e-6f && o.peak > 0.1f, juce::String (r2 / 1000.0, 1) + " kHz works");
    }

    std::cout << "\nSCREEN\n";
    {
        proc.applyGenre (gTechHouse); proc.engine.reset();
        std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
        auto* e = dynamic_cast<PM69AudioProcessorEditor*> (ed.get());
        ed->setVisible (true);
        auto loop = drumLoop (sr, 10.0, 0.25f);
        juce::AudioBuffer<float> b (2, bs);
        for (size_t pos = 0; pos + (size_t) bs <= loop.size(); pos += (size_t) bs)
        { for (int c = 0; c < 2; ++c) b.copyFrom (c, 0, loop.data() + pos, bs); juce::MidiBuffer m; proc.processBlock (b, m); if (pos % (bs * 8) == 0) e->tick(); }
        pump (100); e->tick();
        e->helpText = "LEARN: press it, then play your drums. 8 bars to set INPUT, then 8 bars to set LOUDER so you hit the genre's target.";
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.5f);
        juce::File out ("/home/claude/PM69_screenshot.png"); out.deleteFile();
        { juce::FileOutputStream os (out); juce::PNGImageFormat png; png.writeImageToStream (img, os); }
        check (out.getSize() > 10000, "screenshot saved");
        check (e->genreBox.getSelectedItemIndex() == gTechHouse, "GENRE menu shows the genre");
        e->genreBox.setSelectedItemIndex (gDnB, juce::sendNotificationSync); pump (20); e->tick();
        check ((int) getP (proc, "genre") == gDnB && proc.presetName == "DnB Drums", "picking DRUM & BASS in the menu loads it");
        e->learnBtn.triggerClick(); pump (20);
        check (proc.engine.learnPhase.load() == 1, "LEARN button starts listening");
        e->learnBtn.triggerClick(); pump (20);
        check (proc.engine.learnPhase.load() == 0, "clicking again stops it");
        const float before = getP (proc, "drive2"); int diff = 0;
        for (int k = 0; k < 3; ++k) { e->randBtn.triggerClick(); pump (10); if (getP (proc, "drive2") != before) ++diff; }
        check (diff > 0, "RANDOMIZE button changes the saturation");
        const juce::Font tf (juce::FontOptions (16.0f, juce::Font::bold));
        check (648 + 12 + juce::GlyphArrangement::getStringWidth (tf, "4. GLUE") < (float) e->glueOnBtn.getX() - 8.0f, "box titles never run into the buttons");
        ed->setSize (768, 456); pump (50);
        check (ed->getWidth() == 768, "window can be made smaller (scales)");
    }

    licenceTests<PM69AudioProcessor, PM69AudioProcessorEditor> ("PM69", sr, bs, check);
    userDir.deleteRecursively();
    pm::Licence::testFolder = {};
    std::cout << (failures == 0 ? "\nALL TESTS PASSED\n" : "\nSOME TESTS FAILED\n");
    return failures == 0 ? 0 : 1;
}
