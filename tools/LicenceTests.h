// v1.1 licence tests, shared by PM95, PM94, PM89 and PM81.
// The test serial is read from the private folder on this machine, never from the source.
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <iostream>

template <class Proc, class Editor>
void licenceTests (const juce::String& code, double sr, int bs, void (*checkFn) (bool, const juce::String&),
                   std::function<void (Proc&)> setup = {})
{
    auto check = checkFn;
    auto pumpMs = [] (int ms) { juce::MessageManager::getInstance()->runDispatchLoopUntil (ms); };
    std::cout << "\nLICENCE (v1.1)\n";
    const juce::File vec ("/home/claude/" + code.toLowerCase() + "lic/vector.json");
    if (! vec.existsAsFile()) { std::cout << "  (no test serial on this machine: licence tests skipped)\n"; return; }
    auto v = juce::JSON::parse (vec);
    const juce::String email = v["email"].toString(), serial = v["serial"].toString();

    pm::Licence::testFolder = "PM Licence Tests " + code;
    auto wipe = [&]
    {
        pm::Licence l (code.toRawUTF8(), "00");
        for (bool b : { false, true }) l.settings (b).getDefaultFile().deleteFile();
    };
    auto setFirst = [&] (double daysAgo)
    {
        pm::Licence l (code.toRawUTF8(), "00");
        const auto t = juce::Time::currentTimeMillis() - (juce::int64) (daysAgo * 24.0 * 3600.0 * 1000.0);
        for (bool b : { false, true }) { juce::PropertiesFile pf (l.settings (b)); pf.setValue ("first", juce::String (t)); pf.saveIfNeeded(); }
    };
    wipe();
    {
        Proc p;
        check (! p.licence.isLicensed() && p.licence.daysLeft() == 14 && ! p.licence.trialOver(), "first run: 14-day trial, everything works");
        check (p.licence.verify (email, serial), "a real serial works");
        check (p.licence.verify ("  " + email.toUpperCase() + " ", serial.toLowerCase().replace ("-", " ")), "capitals, spaces and dashes don't matter");
        check (! p.licence.verify ("someone@else.com", serial), "the serial fails for another email");
        auto bad = serial; const int at = bad.length() - 7; bad = bad.substring (0, at) + (bad[at] == 'X' ? "Y" : "X") + bad.substring (at + 1);
        check (! p.licence.verify (email, bad), "changing one character of the serial fails");
        const juce::String otherCode = code == "PM95" ? "PM94" : "PM95";
        const auto otherKey = juce::JSON::parse (juce::File ("/home/claude/" + otherCode.toLowerCase() + "lic/keys.json"))["n"].toString().substring (2);
        pm::Licence other (otherCode.toRawUTF8(), otherKey.toRawUTF8());
        check (otherKey.length() > 100 && ! other.verify (email, serial) && ! other.verify (email, serial.replace (code, otherCode)),
               "a " + code + " serial doesn't unlock " + otherCode);
    }
    setFirst (3.5);
    { Proc p; check (p.licence.daysLeft() == 11 && ! p.licence.locked(), "day 4: 11 days left, still working"); }

    // trial over: the sound passes through untouched, in time with the plug-in's latency
    setFirst (15.0);
    {
        Proc p; p.setPlayConfigDetails (2, 2, sr, bs); if (setup) setup (p); p.prepareToPlay (sr, bs);
        const int L = p.getLatencySamples();
        check (p.licence.trialOver() && p.licence.locked(), "day 15: trial ended, locked");
        const int blocks = (int) (sr / bs);
        std::vector<float> in, out;
        juce::AudioBuffer<float> buf (2, bs); juce::MidiBuffer midi;
        for (int b = 0; b < blocks; ++b)
        {
            for (int i = 0; i < bs; ++i)
            {
                const float x = 0.5f * (float) std::sin (2.0 * juce::MathConstants<double>::pi * 220.0 * (b * bs + i) / sr);
                buf.setSample (0, i, x); buf.setSample (1, i, -x); in.push_back (x);
            }
            p.processBlock (buf, midi);
            for (int i = 0; i < bs; ++i) out.push_back (buf.getSample (0, i));
        }
        double worst = 0;
        for (size_t i = (size_t) L; i < out.size(); ++i) worst = std::max (worst, (double) std::abs (out[i] - in[i - (size_t) L]));
        check (worst < 1e-6, "trial over: sound passes through untouched (delayed by the plug-in's own " + juce::String (L) + " samples, so it stays in time)");

        std::unique_ptr<Editor> ed (dynamic_cast<Editor*> (p.createEditor()));
        pumpMs (200);
        check (ed->licPanel->isVisible() && ed->licBtn.getButtonText() == "TRIAL ENDED - UNLOCK", "the unlock screen opens by itself, button says TRIAL ENDED - UNLOCK");
        ed->licPanel->email.setText ("wrong@example.com"); ed->licPanel->serial.setText (serial);
        ed->licPanel->unlockBtn.triggerClick(); pumpMs (100);
        check (p.licence.locked(), "wrong email: stays locked");
        ed->licPanel->email.setText (email);
        ed->licPanel->unlockBtn.triggerClick(); pumpMs (150);
        check (p.licence.isLicensed() && ! p.licence.locked() && ! ed->licBtn.isVisible(), "right email + serial: unlocked, TRIAL button gone");
        ed.reset();
    }
    { Proc p; check (p.licence.isLicensed() && p.licence.email() == email, "the next " + code + " opened is already unlocked"); }
    wipe();
    pm::Licence::testFolder = {};
}
