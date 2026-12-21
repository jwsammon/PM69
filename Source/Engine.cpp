#include "Engine.h"
#include <cmath>

using namespace juce;

namespace pm69
{
static constexpr double kPi = 3.14159265358979323846;

const char* genreName (int g)
{
    static const char* n[] = { "HOUSE", "TECH HOUSE", "TECHNO", "HARD TECHNO", "DRUM & BASS", "BREAKS", "UK GARAGE", "BASSLINE", "DUBSTEP", "TRANCE", "HIP HOP" };
    return n[jlimit (0, kNumGenres - 1, g)];
}
const char* typeName (int t)
{
    static const char* n[] = { "TAPE", "TUBE", "CONSOLE", "TRANSISTOR", "WARM", "SOFT CLIP", "HARD CLIP", "DIODE", "FUZZ", "FOLD", "CRUSH", "RECTIFY" };
    return n[jlimit (0, kNumTypes - 1, t)];
}
float genreTargetLufs (int g)
{
    // PM69's own starting points for a drum bus (not a mastering standard)
    static const float t[] = { -10.0f, -9.0f, -9.0f, -7.0f, -8.0f, -9.0f, -9.0f, -8.0f, -8.0f, -9.0f, -9.0f };
    return t[jlimit (0, kNumGenres - 1, g)];
}

// every curve: slope 1 around zero (except FUZZ / RECTIFY by design), never runs away
float satCurve (int type, float x)
{
    switch (type)
    {
        case stTape:       return std::tanh (x + 0.08f) - std::tanh (0.08f);
        case stTube:       return x >= 0 ? std::tanh (x) : std::tanh (1.6f * x) / 1.6f;
        case stConsole:    return (float) (2.0 / kPi * std::atan (kPi / 2.0 * x));
        case stTransistor: return x / std::sqrt (1.0f + x * x);
        case stWarm:       { const float a = std::abs (x); return a < 1.5f ? x - (4.0f / 27.0f) * x * x * x : (x < 0 ? -1.0f : 1.0f); }
        case stSoftClip:   { const float a = std::abs (x); return a <= 0.6f ? x : (x < 0 ? -1.0f : 1.0f) * (0.6f + 0.4f * std::tanh ((a - 0.6f) / 0.4f)); }
        case stHardClip:   return jlimit (-1.0f, 1.0f, x);
        case stDiode:      return x >= 0 ? 1.0f - std::exp (-x) : -(1.0f - std::exp (0.6f * x)) / 0.6f;
        case stFuzz:       return x >= 0 ? std::tanh (2.5f * x) : 0.8f * std::tanh (1.8f * x);
        case stFold:       return std::sin (jlimit (-12.0f, 12.0f, x));
        case stCrush:      return std::round (std::tanh (x) * 24.0f) / 24.0f;
        case stRectify:    { const float t = std::tanh (x); return 0.55f * t + 0.45f * std::abs (t); }
        default:           return x;
    }
}

// ---- biquads ---------------------------------------------------------------------------------
void Engine::Bq::lp (double f, double fs, double q)
{
    f = jlimit (5.0, fs * 0.45, f);
    const double w = 2 * kPi * f / fs, c = std::cos (w), al = std::sin (w) / (2 * q), a0 = 1 + al;
    b0 = (1 - c) / 2 / a0; b1 = (1 - c) / a0; b2 = b0; a1 = -2 * c / a0; a2 = (1 - al) / a0;
}
void Engine::Bq::hp (double f, double fs, double q)
{
    f = jlimit (5.0, fs * 0.45, f);
    const double w = 2 * kPi * f / fs, c = std::cos (w), al = std::sin (w) / (2 * q), a0 = 1 + al;
    b0 = (1 + c) / 2 / a0; b1 = -(1 + c) / a0; b2 = b0; a1 = -2 * c / a0; a2 = (1 - al) / a0;
}
void Engine::Bq::peak (double f, double fs, double q, double db)
{
    f = jlimit (5.0, fs * 0.45, f);
    const double A = std::pow (10.0, db / 40), w = 2 * kPi * f / fs, c = std::cos (w), al = std::sin (w) / (2 * q), a0 = 1 + al / A;
    b0 = (1 + al * A) / a0; b1 = -2 * c / a0; b2 = (1 - al * A) / a0; a1 = -2 * c / a0; a2 = (1 - al / A) / a0;
}
void Engine::Bq::shelf (double f, double fs, double db, bool high)
{
    f = jlimit (5.0, fs * 0.45, f);
    const double A = std::pow (10.0, db / 40), w = 2 * kPi * f / fs, c = std::cos (w), s = std::sin (w), al = s / 2 * std::sqrt (2.0), sa = 2 * std::sqrt (A) * al;
    double a0;
    if (high) { a0 = (A + 1) - (A - 1) * c + sa; b0 = A * ((A + 1) + (A - 1) * c + sa); b1 = -2 * A * ((A - 1) + (A + 1) * c); b2 = A * ((A + 1) + (A - 1) * c - sa); a1 = 2 * ((A - 1) - (A + 1) * c); a2 = (A + 1) - (A - 1) * c - sa; }
    else      { a0 = (A + 1) + (A - 1) * c + sa; b0 = A * ((A + 1) - (A - 1) * c + sa); b1 = 2 * A * ((A - 1) - (A + 1) * c); b2 = A * ((A + 1) - (A - 1) * c - sa); a1 = -2 * ((A - 1) + (A + 1) * c); a2 = (A + 1) + (A - 1) * c - sa; }
    b0 /= a0; b1 /= a0; b2 /= a0; a1 /= a0; a2 /= a0;
}
// ITU-R BS.1770 K-weighting, for any sample rate
void Engine::Bq::kShelf (double fs)
{
    const double f0 = 1681.974450955533, G = 3.999843853973347, Q = 0.7071752369554196;
    const double K = std::tan (kPi * f0 / fs), Vh = std::pow (10.0, G / 20.0), Vb = std::pow (Vh, 0.4996667741545416);
    const double a0 = 1.0 + K / Q + K * K;
    b0 = (Vh + Vb * K / Q + K * K) / a0; b1 = 2.0 * (K * K - Vh) / a0; b2 = (Vh - Vb * K / Q + K * K) / a0;
    a1 = 2.0 * (K * K - 1.0) / a0; a2 = (1.0 - K / Q + K * K) / a0;
}
void Engine::Bq::kHp (double fs)
{
    const double f0 = 38.13547087602444, Q = 0.5003270373238773, K = std::tan (kPi * f0 / fs), a0 = 1.0 + K / Q + K * K;
    b0 = 1.0; b1 = -2.0; b2 = 1.0; a1 = 2.0 * (K * K - 1.0) / a0; a2 = (1.0 - K / Q + K * K) / a0;
}

void Engine::Meter::prepare (double fs) { for (auto& b : s1) b.kShelf (fs); for (auto& b : s2) b.kHp (fs); acc = 0; cnt = 0; blocks.fill (0); bpos = filled = 0; st = -100; }
void Engine::Meter::add (double l, double r) { const double a = s2[0].p (s1[0].p (l)), b = s2[1].p (s1[1].p (r)); acc += a * a + b * b; ++cnt; }
bool Engine::Meter::block (int len)
{
    if (cnt < len) return false;
    blocks[(size_t) bpos] = acc / cnt; bpos = (bpos + 1) % 30; filled = std::min (30, filled + 1); acc = 0; cnt = 0;
    double s = 0; for (int i = 0; i < filled; ++i) s += blocks[(size_t) i];
    const double ms = s / std::max (1, filled);
    st = ms > 1e-12 ? (float) (-0.691 + 10.0 * std::log10 (ms)) : -100.0f;
    return true;
}
float Engine::Meter::shortTerm() const { return st; }

// ---- oversampling ----------------------------------------------------------------------------
void Engine::upsample (int ch, double x, double& y0, double& y1)
{
    // zero-stuffed input through the half-band FIR (gain 2), done as two phases
    auto& h = upHist[(size_t) ch]; int& p = upPos[(size_t) ch];
    auto push = [&] (double v) { p = (p + kTaps - 1) % kTaps; h[(size_t) p] = v; };
    auto out = [&]() { double s = 0; for (int k = 0; k < kTaps; ++k) s += fir[(size_t) k] * h[(size_t) ((p + k) % kTaps)]; return 2.0 * s; };
    push (x); y0 = out();
    push (0.0); y1 = out();
}
double Engine::downsample (int ch, double y0, double y1)
{
    auto& h = dnHist[(size_t) ch]; int& p = dnPos[(size_t) ch];
    // keep the even samples: a whole number of samples of delay (31)
    p = (p + kTaps - 1) % kTaps; h[(size_t) p] = y0;
    double s = 0; for (int k = 0; k < kTaps; ++k) s += fir[(size_t) k] * h[(size_t) ((p + k) % kTaps)];
    p = (p + kTaps - 1) % kTaps; h[(size_t) p] = y1;
    return s;
}

void Engine::prepare (double sampleRate, int)
{
    sr = sampleRate;
    // half-band low-pass for 2x: windowed sinc, cutoff at a quarter of the 2x rate
    double sum = 0;
    for (int k = 0; k < kTaps; ++k)
    {
        const double m = k - (kTaps - 1) / 2.0, x = 0.5 * m;
        const double sinc = m == 0 ? 0.5 : std::sin (kPi * x) / (kPi * m);
        const double w = 0.42 - 0.5 * std::cos (2 * kPi * k / (kTaps - 1)) + 0.08 * std::cos (4 * kPi * k / (kTaps - 1));
        fir[(size_t) k] = sinc * w; sum += fir[(size_t) k];
    }
    for (auto& f : fir) f /= sum;
    osLat = (kTaps - 1) / 2;          // 31 at 2x in, 31 at 2x out = 31 at the base rate
    limLen = std::max (1, (int) std::lround (0.002 * sr));
    limBufL.assign ((size_t) limLen, 0.0f); limBufR.assign ((size_t) limLen, 0.0f); limGainRing.assign ((size_t) limLen + 1, 1.0f);
    dryL.assign ((size_t) (osLat + limLen), 0.0f); dryR.assign ((size_t) (osLat + limLen), 0.0f);
    blockLen = std::max (1, (int) std::lround (0.1 * sr));
    mIn.prepare (sr); mOut.prepare (sr);
    for (auto& b : dcF) b.hp (8.0, sr, 0.7071);
    reset();
}

void Engine::reset()
{
    for (auto* arr : { &lowCutF, &kickF, &crackF, &airF, &dcF }) for (auto& b : *arr) b.clear();
    for (auto* arr : { &x1lp, &x1hp, &x2lp, &x2hp, &apLp, &apHp, &subLpDry, &subHpDry }) for (auto& b : *arr) b.clear();
    for (auto& h : upHist) h.fill (0); for (auto& h : dnHist) h.fill (0); upPos = { 0, 0 }; dnPos = { 0, 0 };
    tFast = tSlow = sFast = sSlow = tGainDb = 0;
    scF.clear(); glueEnv = glueG = smashEnv = smashG = 0;
    std::fill (limBufL.begin(), limBufL.end(), 0.0f); std::fill (limBufR.begin(), limBufR.end(), 0.0f); std::fill (limGainRing.begin(), limGainRing.end(), 1.0f);
    limPos = gPos = 0; limG = 1;
    std::fill (dryL.begin(), dryL.end(), 0.0f); std::fill (dryR.begin(), dryR.end(), 0.0f); dryPos = 0; matchG = 1;
    mIn.prepare (sr); mOut.prepare (sr); blockCount = 0;
    lastXL = lastXH = -1; crushHold = { 0, 0 };
}

void Engine::startLearn (double bpm)
{
    const double barSec = 4.0 * 60.0 / jlimit (40.0, 300.0, bpm);
    learnLenSamples = std::max (6.0, 8.0 * barSec) * sr;    // 8 bars (at least 6 s)
    learnT = 0; learnAcc = 0; learnBlocks = 0; lastAdjust = 0;
    learnInOffset = learnLouderOffset = 0;
    learnProgress.store (0); learnPhase.store (1);
}

void Engine::learnBlock (const Params& p)
{
    const int ph = learnPhase.load();
    if (ph == 1)
    {
        const double ms = mIn.blocks[(size_t) ((mIn.bpos + 29) % 30)];
        if (ms > 1e-7) { learnAcc += ms; ++learnBlocks; }     // gate: ignore silence (below -70 LUFS)
        learnProgress.store ((float) jlimit (0.0, 0.5, 0.5 * learnT / learnLenSamples));
        if (learnT >= learnLenSamples)
        {
            if (learnBlocks > 0)
            {
                const float measured = (float) (-0.691 + 10.0 * std::log10 (learnAcc / learnBlocks)) + p.inDb;
                learnInOffset = jlimit (-24.0f - p.inDb, 24.0f - p.inDb, -18.0f - measured);   // drums in at -18 LUFS
            }
            learnT = 0; lastAdjust = 0; learnPhase.store (2);
        }
    }
    else if (ph == 2)
    {
        learnProgress.store ((float) jlimit (0.5, 1.0, 0.5 + 0.5 * learnT / learnLenSamples));
        // let the 3 s short-term window fill with the new input level, then nudge LOUDER every 400 ms
        if (learnT > 3.0 * sr && learnT - lastAdjust >= 0.4 * sr && mOut.shortTerm() > -70.0f)
        {
            lastAdjust = learnT;
            const float err = genreTargetLufs (p.genre) - mOut.shortTerm();
            learnLouderOffset = jlimit (-p.louder, 18.0f - p.louder, learnLouderOffset + jlimit (-1.5f, 1.5f, err * 0.5f));
        }
        if (learnT >= learnLenSamples) { learnProgress.store (1.0f); learnPhase.store (3); }
    }
}

void Engine::process (float* L, float* R, int n, const Params& p)
{
    auto coef = [this] (double ms, double fs) { return (float) (1.0 - std::exp (-1.0 / (std::max (0.01, ms) * 0.001 * fs))); };
    const bool learning = learnPhase.load() == 1 || learnPhase.load() == 2;
    const float inG = Decibels::decibelsToGain (p.inDb + learnInOffset);
    for (auto& b : lowCutF) b.hp (jlimit (10.0f, 120.0f, p.lowCut), sr, 0.7071);
    for (auto& b : kickF) b.peak (p.kickHz, sr, 1.0, p.kickDb);
    for (auto& b : crackF) b.peak (3000.0, sr, 0.9, p.crackDb);
    for (auto& b : airF) b.shelf (10000.0, sr, p.airDb, true);
    const bool eqOn = std::abs (p.kickDb) > 0.01f || std::abs (p.crackDb) > 0.01f || std::abs (p.airDb) > 0.01f;
    const float fA = coef (1, sr), fR = coef (60, sr), sA = coef (25, sr), sR = coef (60, sr), qR = coef (300, sr);
    const float atkAmt = jlimit (-1.0f, 1.0f, p.attack / 100.0f), susAmt = jlimit (-1.0f, 1.0f, p.sustain / 100.0f);
    const float tSmooth = coef (2, sr);
    // crossovers at 2x
    const double fs2 = sr * 2.0;
    if (p.xLow != lastXL || p.xHigh != lastXH)
    {
        lastXL = p.xLow; lastXH = p.xHigh;
        const double xl = jlimit (60.0, 400.0, (double) p.xLow), xh = jlimit (1500.0, 9000.0, (double) p.xHigh);
        for (int c = 0; c < 2; ++c)
        {
            x1lp[(size_t) c].lp (xl, fs2); x1hp[(size_t) c].hp (xl, fs2);
            x2lp[(size_t) c].lp (xh, fs2); x2hp[(size_t) c].hp (xh, fs2);
            apLp[(size_t) c].lp (xh, fs2); apHp[(size_t) c].hp (xh, fs2);
            subLpDry[(size_t) c].lp (90, fs2); subHpDry[(size_t) c].hp (90, fs2);
        }
    }
    std::array<float, 3> g {}, wet {}, gc {};
    for (int b = 0; b < 3; ++b)
    {
        const float d = jlimit (0.0f, 100.0f, p.drive[(size_t) b]);
        g[(size_t) b] = Decibels::decibelsToGain (d * 0.3f);
        gc[(size_t) b] = std::pow (g[(size_t) b], 0.8f);
        wet[(size_t) b] = jlimit (0.0f, 1.0f, d / 8.0f);
    }
    const bool anyDrive = wet[0] > 0 || wet[1] > 0 || wet[2] > 0;
    const float mix = jlimit (0.0f, 1.0f, p.satMix / 100.0f);
    // glue
    scF.hp (jlimit (20.0f, 300.0f, p.scHp), sr, 0.7071);
    const float gDet = coef (2, sr), gA = coef (p.atkMs, sr), gR = coef (p.relMs, sr);
    const float ratio = std::max (1.0f, p.ratio), knee = 6.0f, makeG = Decibels::decibelsToGain (p.makeup);
    const float smashAmt = jlimit (0.0f, 1.0f, p.smash / 100.0f), smA = coef (0.5, sr), smR = coef (120, sr);
    // loudness
    const float louderG = Decibels::decibelsToGain (jlimit (0.0f, 24.0f, p.louder + learnLouderOffset));
    const float clipAmt = jlimit (0.0f, 1.0f, p.clip / 100.0f), clipKnee = 1.0f - 0.5f * clipAmt;
    const float ceil = Decibels::decibelsToGain (jlimit (-12.0f, 0.0f, p.ceiling));
    const float limR = coef (60, sr), matchK = coef (500, sr);
    float glueMax = 0, limMin = 1, clipMax = 0;
    const int dlen = (int) dryL.size();

    for (int i = 0; i < n; ++i)
    {
        const float rawL = L[i], rawR = R[i];
        mIn.add (rawL, rawR);
        // ---- INPUT + PUNCH
        double l = rawL * inG, r = rawR * inG;
        l = lowCutF[0].p (l); r = lowCutF[1].p (r);
        if (eqOn) { l = airF[0].p (crackF[0].p (kickF[0].p (l))); r = airF[1].p (crackF[1].p (kickF[1].p (r))); }
        if (atkAmt != 0.0f || susAmt != 0.0f)
        {
            const float a = (float) std::max (std::abs (l), std::abs (r));
            tFast += (a > tFast ? fA : fR) * (a - tFast);
            tSlow += (a > tSlow ? sA : sR) * (a - tSlow);
            sFast += (a > sFast ? fA : fR) * (a - sFast);
            sSlow += (a > sSlow ? fA : qR) * (a - sSlow);
            const float e = 1e-6f;
            const float atkDiff = jlimit (0.0f, 24.0f, Decibels::gainToDecibels (tFast + e) - Decibels::gainToDecibels (tSlow + e));
            const float susDiff = jlimit (0.0f, 24.0f, Decibels::gainToDecibels (sSlow + e) - Decibels::gainToDecibels (sFast + e));
            const float target = jlimit (-12.0f, 12.0f, atkAmt * atkDiff * 0.6f + susAmt * susDiff * 0.5f);
            tGainDb += tSmooth * (target - tGainDb);
            const double tg = Decibels::decibelsToGain (tGainDb);
            l *= tg; r *= tg;
        }
        // ---- SATURATE at 2x: 3 bands, the sub kept clean (SUB SAFE)
        if (anyDrive)
        {
            double u[2][2];
            upsample (0, l, u[0][0], u[0][1]); upsample (1, r, u[1][0], u[1][1]);
            for (int k = 0; k < 2; ++k)
            {
                double outC[2];
                for (int c = 0; c < 2; ++c)
                {
                    const double x = u[c][k];
                    double lo = x1lp[(size_t) c].p (x), rest = x1hp[(size_t) c].p (x);
                    const double mid = x2lp[(size_t) c].p (rest), hi = x2hp[(size_t) c].p (rest);
                    lo = apLp[(size_t) c].p (lo) + apHp[(size_t) c].p (lo);        // keep the low band in phase with mid + high
                    auto sat = [&] (int b, double v)
                    {
                        if (wet[(size_t) b] <= 0) return v;
                        double y = satCurve (p.type[(size_t) b], (float) (v * g[(size_t) b])) / gc[(size_t) b];
                        if (p.type[(size_t) b] == stCrush) { if ((k & 1) == 0) crushHold[(size_t) c] = y; else y = crushHold[(size_t) c]; }
                        return v + (y - v) * wet[(size_t) b];
                    };
                    double loS, loDry = lo;
                    if (p.subSafe)
                    {
                        // below 90 Hz stays clean (and mono); only the low band above it is driven
                        const double sub = subLpDry[(size_t) c].p (lo), up90 = subHpDry[(size_t) c].p (lo);
                        subMono[(size_t) c] = sub;
                        loDry = sub + up90;
                        loS = up90 + (sat (0, up90) - up90);
                    }
                    else loS = sat (0, lo);
                    const double s = loS + sat (1, mid) + sat (2, hi);
                    const double dryAligned = loDry + mid + hi;
                    const double dryNoSub = p.subSafe ? dryAligned - subMono[(size_t) c] : dryAligned;
                    outC[c] = dryNoSub + (s - dryNoSub) * mix;
                }
                if (p.subSafe)
                {
                    const double m = 0.5 * (subMono[0] + subMono[1]);
                    outC[0] += m; outC[1] += m;
                }
                u[0][k] = outC[0]; u[1][k] = outC[1];
            }
            l = downsample (0, u[0][0], u[0][1]); r = downsample (1, u[1][0], u[1][1]);
            l = dcF[0].p (l); r = dcF[1].p (r);
        }
        else
        {
            // keep the same delay with no drive, so nothing jumps when you turn DRIVE up
            double y0, y1;
            upsample (0, l, y0, y1); l = downsample (0, y0, y1);
            upsample (1, r, y0, y1); r = downsample (1, y0, y1);
        }
        // ---- GLUE compressor (stereo-linked, its detector ignores the sub)
        if (p.glueOn)
        {
            const double sc = scF.p (0.5 * (l + r));
            glueEnv += gDet * (sc * sc * 2.0 - glueEnv);
            const float lvl = Decibels::gainToDecibels ((float) std::sqrt (std::max (glueEnv, 1e-12)));
            const float over = lvl - p.thr;
            float gr = 0;
            if (over > -knee * 0.5f) gr = over < knee * 0.5f ? (1.0f / ratio - 1.0f) * (over + knee * 0.5f) * (over + knee * 0.5f) / (2.0f * knee) : (1.0f / ratio - 1.0f) * over;
            glueG += (gr < glueG ? gA : gR) * (gr - glueG);
            const double gg = Decibels::decibelsToGain ((float) glueG) * makeG;
            l *= gg; r *= gg;
            glueMax = std::max (glueMax, (float) -glueG);
        }
        // ---- SMASH (parallel compression, blended in)
        if (smashAmt > 0)
        {
            const double a = std::max (std::abs (l), std::abs (r));
            smashEnv += (a > smashEnv ? smA : smR) * (a - smashEnv);
            const float lvl = Decibels::gainToDecibels ((float) smashEnv + 1e-9f);
            const float gr = lvl > -30.0f ? (lvl + 30.0f) * (1.0f / 20.0f - 1.0f) : 0.0f;
            const double sg = Decibels::decibelsToGain (gr + 16.0f) * smashAmt * 0.5;
            l += l * sg; r += r * sg;
        }
        // ---- LOUDER > SOFT CLIP > LIMITER
        l *= louderG; r *= louderG;
        if (clipAmt > 0)
        {
            auto sc = [clipKnee] (double v)
            {
                const double av = std::abs (v); if (av <= clipKnee) return v;
                return (v < 0 ? -1.0 : 1.0) * (clipKnee + (1.0 - clipKnee) * std::tanh ((av - clipKnee) / (1.0 - clipKnee)));
            };
            const double pre = std::max (std::abs (l), std::abs (r));
            l = sc (l); r = sc (r);
            const double post = std::max (std::abs (l), std::abs (r));
            if (pre > 1e-6 && post < pre) clipMax = std::max (clipMax, Decibels::gainToDecibels ((float) (pre / post)));
        }
        const float pk = (float) std::max (std::abs (l), std::abs (r));
        limGainRing[(size_t) gPos] = pk > ceil ? ceil / pk : 1.0f;
        gPos = (gPos + 1) % (limLen + 1);
        float gmin = 1; for (auto gv : limGainRing) gmin = std::min (gmin, gv);
        limG = gmin < limG ? gmin : limG + (gmin - limG) * limR;
        const float dl = limBufL[(size_t) limPos], dr = limBufR[(size_t) limPos];
        limBufL[(size_t) limPos] = (float) l; limBufR[(size_t) limPos] = (float) r;
        limPos = (limPos + 1) % limLen;
        float outL = jlimit (-ceil, ceil, dl * limG), outR = jlimit (-ceil, ceil, dr * limG);
        limMin = std::min (limMin, limG);
        mOut.add (outL, outR);
        // ---- COMPARE: the untouched drums, delayed to line up, at the same loudness
        const float drl = dryL[(size_t) dryPos], drr = dryR[(size_t) dryPos];
        dryL[(size_t) dryPos] = rawL; dryR[(size_t) dryPos] = rawR; dryPos = (dryPos + 1) % dlen;
        const float mt = Decibels::decibelsToGain (jlimit (-24.0f, 24.0f, matchDb.load()));
        matchG += matchK * (mt - matchG);
        if (p.compare)
        {
            auto sc = [] (float v) { const float av = std::abs (v); return av <= 0.7f ? v : (v < 0 ? -1.0f : 1.0f) * (0.7f + 0.3f * std::tanh ((av - 0.7f) / 0.3f)); };
            outL = jlimit (-ceil, ceil, sc (drl * matchG / ceil) * ceil); outR = jlimit (-ceil, ceil, sc (drr * matchG / ceil) * ceil);
        }
        L[i] = outL; R[i] = outR;

        // ---- meters, history, learn (every 100 ms)
        if (++blockCount >= blockLen)
        {
            blockCount = 0;
            mIn.block (1); mOut.block (1);
            const float a = mIn.shortTerm(), b = mOut.shortTerm();
            inLufs.store (a); outLufs.store (b);
            if (a > -60.0f && b > -60.0f) matchDb.store (matchDb.load() + 0.15f * ((b - a) - matchDb.load()));
            const int hp = histPos.load();
            histIn[(size_t) hp].store (a); histOut[(size_t) hp].store (b); histPos.store ((hp + 1) % kHist);
            if (learning) learnBlock (p);
        }
        if (learning) learnT += 1.0;
    }
    glueGr.store (glueMax); limGr.store (Decibels::gainToDecibels (limMin, -60.0f)); clipDb.store (clipMax);
}
} // namespace pm69
