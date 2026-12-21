// PM69 DRUM MASTER - engine tests
#include "../Source/Engine.h"
#include <juce_audio_basics/juce_audio_basics.h>
#include <iostream>
#include <cmath>

using namespace pm69;
static int failures = 0;
static void check (bool ok, const juce::String& what) { std::cout << (ok ? "  PASS  " : "  FAIL  ") << what << "\n"; if (! ok) ++failures; }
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
static std::vector<float> sine (double sr, double secs, double hz, float amp) { std::vector<float> x ((size_t) (secs * sr)); for (size_t i = 0; i < x.size(); ++i) x[i] = amp * (float) std::sin (2 * PI * hz * i / sr); return x; }

struct Out { std::vector<float> L, R; };
static Out run (Engine& e, const std::vector<float>& in, const Params& p, int bs = 512)
{
    Out o { in, in };
    for (size_t i = 0; i < in.size(); i += (size_t) bs) { const int n = (int) std::min ((size_t) bs, in.size() - i); e.process (o.L.data() + i, o.R.data() + i, n, p); }
    return o;
}
static double rms (const std::vector<float>& x, size_t a, size_t b) { double s = 0; b = std::min (b, x.size()); for (size_t i = a; i < b; ++i) s += (double) x[i] * x[i]; return std::sqrt (s / (double) std::max ((size_t) 1, b - a)); }
static float peak (const std::vector<float>& x, size_t a, size_t b) { float m = 0; b = std::min (b, x.size()); for (size_t i = a; i < b; ++i) m = std::max (m, std::abs (x[i])); return m; }
static double tone (const std::vector<float>& x, size_t a, size_t b, double f, double sr)
{
    double re = 0, im = 0; const size_t n = b - a;
    for (size_t i = a; i < b; ++i) { const double w = 0.5 - 0.5 * std::cos (2 * PI * (double) (i - a) / (double) n); re += x[i] * w * std::cos (2 * PI * f * (double) i / sr); im += x[i] * w * std::sin (2 * PI * f * (double) i / sr); }
    return 4.0 * std::sqrt (re * re + im * im) / (double) n;
}
static Params neutral() { Params p; p.lowCut = 10; p.glueOn = false; p.clip = 0; p.smash = 0; p.drive = { 0, 0, 0 }; return p; }

int main()
{
    const double sr = 48000;
    Engine e; e.prepare (sr, 512);

    std::cout << "CLEAN PATH\n";
    {
        check (e.latency() == 127, "latency 127 samples at 48 kHz (31 oversampling + 96 limiter look-ahead): " + juce::String (e.latency()));
        Params p = neutral();
        std::vector<float> imp ((size_t) sr, 0.0f); imp[1000] = 0.5f;
        e.reset(); auto o = run (e, imp, p);
        size_t at = 0; float mx = 0; for (size_t i = 0; i < o.L.size(); ++i) if (std::abs (o.L[i]) > mx) { mx = std::abs (o.L[i]); at = i; }
        check (at == 1000 + 127, "everything at zero: a click comes out exactly 127 samples later (" + juce::String ((int) at - 1000) + ")");
        bool flat = true; juce::String r;
        for (double f : { 40.0, 100.0, 1000.0, 5000.0, 12000.0, 18000.0 })
        {
            auto s = sine (sr, 1.0, f, 0.25f); e.reset(); auto os = run (e, s, p);
            const double db = juce::Decibels::gainToDecibels (tone (os.L, 12000, 48000, f, sr) / 0.25);
            if (std::abs (db) > 0.3) flat = false; r << juce::String ((int) f) << " Hz " << juce::String (db, 2) << "  ";
        }
        check (flat, "everything at zero: flat within 0.3 dB, 40 Hz to 18 kHz: " + r);
        // drive 0 = clean even when loud
        Params pd = p; pd.drive = { 0, 0, 0 }; pd.type = { stHardClip, stHardClip, stHardClip };
        auto s = sine (sr, 1.0, 200, 0.9f); e.reset(); auto oc = run (e, s, pd);
        const double h3 = tone (oc.L, 12000, 48000, 600, sr) / tone (oc.L, 12000, 48000, 200, sr);
        check (juce::Decibels::gainToDecibels (h3) < -80, "DRIVE 0 = clean, even on a loud sine (3rd harmonic " + juce::String (juce::Decibels::gainToDecibels (h3), 0) + " dB)");
    }

    std::cout << "\nSATURATION\n";
    {
        bool ok = true; juce::String bad, lv;
        for (int t = 0; t < kNumTypes; ++t)
        {
            Params p = neutral(); p.drive = { 0, 60, 0 }; p.type = { t, t, t }; p.subSafe = false;
            auto s = sine (sr, 1.0, 1000, 0.3f); e.reset(); auto o = run (e, s, p);
            const double f = tone (o.L, 12000, 48000, 1000, sr);
            double h = 0; for (int k = 2; k <= 5; ++k) h += tone (o.L, 12000, 48000, 1000.0 * k, sr);
            const double thd = juce::Decibels::gainToDecibels (h / std::max (1e-9, f));
            const double gdb = juce::Decibels::gainToDecibels (rms (o.L, 12000, 48000) / rms (s, 12000, 48000));
            bool fin = true; for (auto v : o.L) if (! std::isfinite (v)) fin = false;
            if (! fin || thd < -40 || gdb < -12 || gdb > 12) { ok = false; bad << typeName (t) << " "; }
            lv << typeName (t) << " " << juce::roundToInt (thd) << "  ";
        }
        check (ok, "12 types all add harmonics (THD dB at DRIVE 60): " + lv + (bad.isEmpty() ? "" : " BAD: " + bad));
        // bands are separate: driving only HIGH leaves a 100 Hz sine clean
        Params ph = neutral(); ph.drive = { 0, 0, 100 }; ph.type = { stHardClip, stHardClip, stHardClip };
        auto s = sine (sr, 1.0, 100, 0.8f); e.reset(); auto o = run (e, s, ph);
        const double h3 = juce::Decibels::gainToDecibels (tone (o.L, 12000, 48000, 300, sr) / tone (o.L, 12000, 48000, 100, sr));
        check (h3 < -50, "3 bands: HIGH driven hard, a 100 Hz kick tone stays clean (3rd harmonic " + juce::String (h3, 0) + " dB)");
        // SUB SAFE
        Params pl = neutral(); pl.drive = { 100, 0, 0 }; pl.type = { stTape, stTape, stTape };
        auto s50 = sine (sr, 1.0, 50, 0.6f);
        pl.subSafe = false; e.reset(); auto of = run (e, s50, pl);
        pl.subSafe = true;  e.reset(); auto on = run (e, s50, pl);
        const double hOff = juce::Decibels::gainToDecibels (tone (of.L, 12000, 48000, 150, sr) / tone (of.L, 12000, 48000, 50, sr));
        const double hOn  = juce::Decibels::gainToDecibels (tone (on.L, 12000, 48000, 150, sr) / tone (on.L, 12000, 48000, 50, sr));
        check (hOn < hOff - 20, "SUB SAFE: a 50 Hz sub stays clean under full LOW drive (" + juce::String (hOn, 0) + " dB vs " + juce::String (hOff, 0) + " dB without)");
        // sub mono
        std::vector<float> l50 = sine (sr, 1.0, 30, 0.4f), r50 (l50.size()); for (size_t i = 0; i < r50.size(); ++i) r50[i] = -l50[i];
        Out ow { l50, r50 }; e.reset();
        for (size_t i = 0; i < l50.size(); i += 512) { const int n = (int) std::min ((size_t) 512, l50.size() - i); e.process (ow.L.data() + i, ow.R.data() + i, n, pl); }
        check (rms (ow.L, 24000, 48000) < 0.01, "SUB SAFE: the deep sub is made mono (out-of-phase 30 Hz cancels: " + juce::String (rms (ow.L, 24000, 48000), 4) + ")");
        // MIX 0
        Params pm = neutral(); pm.drive = { 80, 80, 80 }; pm.type = { stHardClip, stHardClip, stHardClip }; pm.satMix = 0; pm.subSafe = false;
        auto s2 = sine (sr, 1.0, 200, 0.8f); e.reset(); auto om = run (e, s2, pm);
        check (juce::Decibels::gainToDecibels (tone (om.L, 12000, 48000, 600, sr) / tone (om.L, 12000, 48000, 200, sr)) < -60, "MIX 0 % = clean");
    }

    std::cout << "\nPUNCH\n";
    {
        Params p = neutral(); p.kickHz = 60; p.kickDb = 6;
        auto s = sine (sr, 1.0, 60, 0.1f); e.reset(); auto o = run (e, s, p);
        const double db = juce::Decibels::gainToDecibels (tone (o.L, 12000, 48000, 60, sr) / 0.1);
        check (std::abs (db - 6.0) < 0.5, "KICK PUNCH +6 dB at 60 Hz: " + juce::String (db, 2) + " dB");
        Params pa = neutral(); pa.crackDb = 6; auto s3 = sine (sr, 1.0, 3000, 0.1f); e.reset(); auto oa = run (e, s3, pa);
        check (std::abs (juce::Decibels::gainToDecibels (tone (oa.L, 12000, 48000, 3000, sr) / 0.1) - 6.0) < 0.5, "SNARE CRACK +6 dB at 3 kHz");
        // transient shaper
        auto loop = drumLoop (sr, 4.0, 0.3f);
        Params t0 = neutral(); e.reset(); auto o0 = run (e, loop, t0);
        Params t1 = t0; t1.attack = 100; e.reset(); auto o1 = run (e, loop, t1);
        Params t2 = t0; t2.sustain = 100; e.reset(); auto o2 = run (e, loop, t2);
        const size_t hitStart = 127, att = hitStart + (size_t) (0.004 * sr), tailA = hitStart + (size_t) (0.12 * sr), tailB = hitStart + (size_t) (0.25 * sr);
        double pkGain = 0, tailGain = 0, tailGainS = 0;
        for (int b = 1; b < 7; ++b)
        {
            const size_t o = (size_t) (b * 0.5 * sr);
            pkGain += peak (o1.L, o + hitStart, o + att) / peak (o0.L, o + hitStart, o + att);
            tailGain += rms (o1.L, o + tailA, o + tailB) / rms (o0.L, o + tailA, o + tailB);
            tailGainS += rms (o2.L, o + tailA, o + tailB) / rms (o0.L, o + tailA, o + tailB);
        }
        pkGain /= 6; tailGain /= 6; tailGainS /= 6;
        check (juce::Decibels::gainToDecibels (pkGain) > 2.0 && std::abs (juce::Decibels::gainToDecibels (tailGain)) < 1.5,
               "ATTACK +100: hits " + juce::String (juce::Decibels::gainToDecibels (pkGain), 1) + " dB punchier, tails left alone (" + juce::String (juce::Decibels::gainToDecibels (tailGain), 1) + " dB)");
        check (juce::Decibels::gainToDecibels (tailGainS) > 2.0, "SUSTAIN +100: tails " + juce::String (juce::Decibels::gainToDecibels (tailGainS), 1) + " dB louder");
    }

    std::cout << "\nGLUE + SMASH\n";
    {
        auto loop = drumLoop (sr, 4.0, 0.6f);
        Params p = neutral(); p.glueOn = true; p.thr = -24; p.ratio = 4; p.atkMs = 10; p.relMs = 100;
        e.reset(); run (e, loop, p);
        float maxGr = 0; e.reset();
        { Out o { loop, loop }; for (size_t i = 0; i < loop.size(); i += 512) { e.process (o.L.data() + i, o.R.data() + i, (int) std::min ((size_t) 512, loop.size() - i), p); maxGr = std::max (maxGr, e.glueGr.load()); } }
        check (maxGr > 4.0f, "GLUE: loud drums get compressed (" + juce::String (maxGr, 1) + " dB)");
        Params q = p; q.thr = 0; maxGr = 0; e.reset();
        { Out o { loop, loop }; for (size_t i = 0; i < loop.size(); i += 512) { e.process (o.L.data() + i, o.R.data() + i, (int) std::min ((size_t) 512, loop.size() - i), q); maxGr = std::max (maxGr, e.glueGr.load()); } }
        check (maxGr < 1.0f, "GLUE: nothing happens below the threshold (" + juce::String (maxGr, 2) + " dB)");
        // sidechain low cut: a pure 40 Hz sub hardly triggers it
        Params sc = p; sc.scHp = 150; auto sub = sine (sr, 2.0, 40, 0.5f); maxGr = 0; e.reset();
        { Out o { sub, sub }; for (size_t i = 0; i < sub.size(); i += 512) { e.process (o.L.data() + i, o.R.data() + i, (int) std::min ((size_t) 512, sub.size() - i), sc); maxGr = std::max (maxGr, e.glueGr.load()); } }
        check (maxGr < 2.0f, "GLUE low cut 150 Hz: the sub doesn't make it pump (" + juce::String (maxGr, 1) + " dB)");
        Params s0 = neutral(), s1 = neutral(); s1.smash = 60;
        auto quiet = drumLoop (sr, 4.0, 0.2f);
        e.reset(); auto a = run (e, quiet, s0); e.reset(); auto b = run (e, quiet, s1);
        check (juce::Decibels::gainToDecibels (rms (b.L, 24000, quiet.size()) / rms (a.L, 24000, quiet.size())) > 2.0, "SMASH 60 %: drums fuller and louder (" + juce::String (juce::Decibels::gainToDecibels (rms (b.L, 24000, quiet.size()) / rms (a.L, 24000, quiet.size())), 1) + " dB)");
    }

    std::cout << "\nLOUDNESS + CEILING\n";
    {
        auto loop = drumLoop (sr, 4.0, 0.5f);
        Params p = neutral(); p.louder = 18; p.clip = 0;
        e.reset(); auto o = run (e, loop, p);
        check (peak (o.L, 0, o.L.size()) <= juce::Decibels::decibelsToGain (-0.3f) + 1e-6f, "LOUDER +18: never over the -0.3 dB ceiling (peak " + juce::String (juce::Decibels::gainToDecibels (peak (o.L, 0, o.L.size())), 2) + " dB)");
        Params p6 = p; p6.ceiling = -6; e.reset(); auto o6 = run (e, loop, p6);
        check (peak (o6.L, 0, o6.L.size()) <= juce::Decibels::decibelsToGain (-6.0f) + 1e-6f, "CEILING -6 dB holds");
        // clipper takes peaks off before the limiter: less limiting for the same loudness
        Params c0 = neutral(); c0.louder = 12; c0.clip = 0;
        Params c1 = c0; c1.clip = 100;
        auto maxLim = [&] (const Params& q)
        {
            e.reset(); float worst = 0; Out o { loop, loop };
            for (size_t i = 0; i < loop.size(); i += 512) { e.process (o.L.data() + i, o.R.data() + i, (int) std::min ((size_t) 512, loop.size() - i), q); worst = std::min (worst, e.limGr.load()); }
            return worst;
        };
        const float g0 = maxLim (c0), g1 = maxLim (c1);
        check (g1 > g0 + 1.0f, "SOFT CLIP 100 %: the limiter works " + juce::String (g1 - g0, 1) + " dB less (" + juce::String (g0, 1) + " > " + juce::String (g1, 1) + " dB)");
        // LUFS meter: a -20 dBFS 1 kHz sine on both sides reads -20 LUFS (BS.1770)
        Params pz = neutral(); auto s = sine (sr, 4.0, 1000, juce::Decibels::decibelsToGain (-20.0f));
        e.reset(); run (e, s, pz);
        check (std::abs (e.inLufs.load() + 20.0f) < 0.3f && std::abs (e.outLufs.load() + 20.0f) < 0.3f, "LUFS meters: -20 dBFS 1 kHz sine = " + juce::String (e.inLufs.load(), 2) + " / " + juce::String (e.outLufs.load(), 2) + " LUFS");
    }

    std::cout << "\nLEARN\n";
    {
        bool ok = true; juce::String rep;
        for (int g : { (int) gHouse, (int) gHardTechno, (int) gDnB })
        {
            for (float lvl : { 0.08f, 0.6f })
            {
                Params p; p.genre = g; p.drive = { 25, 30, 25 }; p.glueOn = true; p.thr = -14; p.ratio = 2; p.smash = 20; p.clip = 40;
                auto loop = drumLoop (sr, 40.0, lvl);
                e.reset(); e.startLearn (120.0);
                Out o { loop, loop };
                double tDone = -1;
                for (size_t i = 0; i < loop.size(); i += 512)
                {
                    e.process (o.L.data() + i, o.R.data() + i, (int) std::min ((size_t) 512, loop.size() - i), p);
                    if (tDone < 0 && e.learnPhase.load() == 3) tDone = (double) i / sr;
                }
                const float out = e.outLufs.load(), tgt = genreTargetLufs (g);
                const bool good = tDone > 0 && std::abs (out - tgt) < 1.5f;
                if (! good) ok = false;
                rep << genreName (g) << " " << juce::String (juce::Decibels::gainToDecibels (lvl), 0) << " dB in > " << juce::String (out, 1) << " (" << juce::String (tgt, 0) << ")  ";
                e.clearLearn();
            }
        }
        check (ok, "LEARN hits the genre's target from quiet or loud drums, within 1.5 LU: " + rep);
    }

    std::cout << "\nCOMPARE (same loudness)\n";
    {
        Params p; p.genre = gTechno; p.drive = { 30, 40, 30 }; p.louder = 10; p.clip = 50; p.smash = 30;
        auto loop = drumLoop (sr, 12.0, 0.2f);
        e.reset(); run (e, loop, p);
        const float proc = e.outLufs.load();
        Params pc = p; pc.compare = true; auto o = run (e, drumLoop (sr, 4.0, 0.2f), pc);
        const float cmp = e.outLufs.load();
        check (std::abs (cmp - proc) < 1.0f, "COMPARE plays the untouched drums at the same loudness (" + juce::String (proc, 1) + " vs " + juce::String (cmp, 1) + " LUFS)");
        check (peak (o.L, 0, o.L.size()) <= juce::Decibels::decibelsToGain (-0.3f) + 1e-6f, "COMPARE stays under the ceiling too");
    }

    std::cout << "\nSAFETY + RATES\n";
    {
        juce::Random rr (7); bool ok = true;
        auto loop = drumLoop (sr, 1.0, 0.7f);
        for (int k = 0; k < 150; ++k)
        {
            Params p; p.genre = rr.nextInt (kNumGenres); p.inDb = rr.nextFloat() * 48 - 24; p.kickDb = rr.nextFloat() * 15 - 6; p.crackDb = rr.nextFloat() * 15 - 6; p.airDb = rr.nextFloat() * 15 - 6;
            p.attack = rr.nextFloat() * 200 - 100; p.sustain = rr.nextFloat() * 200 - 100;
            for (int b = 0; b < 3; ++b) { p.type[(size_t) b] = rr.nextInt (kNumTypes); p.drive[(size_t) b] = rr.nextFloat() * 100; }
            p.subSafe = rr.nextBool(); p.satMix = rr.nextFloat() * 100; p.glueOn = rr.nextBool(); p.thr = -40 + rr.nextFloat() * 40; p.ratio = 1 + rr.nextFloat() * 9;
            p.smash = rr.nextFloat() * 100; p.louder = rr.nextFloat() * 18; p.clip = rr.nextFloat() * 100; p.ceiling = -rr.nextFloat() * 12; p.compare = rr.nextFloat() < 0.2f;
            e.reset(); auto o = run (e, loop, p);
            const float c = juce::Decibels::decibelsToGain (p.ceiling) + 1e-6f;
            for (size_t i = 0; i < o.L.size(); ++i) if (! std::isfinite (o.L[i]) || std::abs (o.L[i]) > c || std::abs (o.R[i]) > c) { ok = false; break; }
        }
        check (ok, "150 random settings: no blow-ups, never over the ceiling");
        for (double r2 : { 44100.0, 96000.0 })
        {
            Engine e2; e2.prepare (r2, 512); Params p; p.drive = { 30, 30, 30 }; p.louder = 6;
            auto o = run (e2, drumLoop (r2, 2.0, 0.5f), p);
            bool fin = true; for (auto v : o.L) if (! std::isfinite (v)) fin = false;
            check (fin && peak (o.L, 0, o.L.size()) <= juce::Decibels::decibelsToGain (-0.3f) + 1e-6f && e2.latency() == 31 + (int) std::lround (0.002 * r2),
                   juce::String (r2 / 1000.0, 1) + " kHz works, latency " + juce::String (e2.latency()));
        }
        Params p; p.drive = { 40, 40, 40 }; p.attack = 30; p.kickDb = 3; p.smash = 30; p.louder = 6;
        auto loop10 = drumLoop (sr, 10.0, 0.5f);
        const auto t0 = juce::Time::getMillisecondCounterHiRes();
        e.reset(); run (e, loop10, p);
        const double cpu = (juce::Time::getMillisecondCounterHiRes() - t0) / 10000.0 * 100.0;
        check (cpu < 20.0, "CPU: " + juce::String (cpu, 1) + " % of one core (everything on, 48 kHz)");
    }

    std::cout << (failures == 0 ? "\nALL ENGINE TESTS PASSED\n" : "\nSOME ENGINE TESTS FAILED\n");
    return failures == 0 ? 0 : 1;
}
