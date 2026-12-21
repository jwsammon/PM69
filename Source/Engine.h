#pragma once
// PM69 DRUM MASTER - engine
// INPUT > PUNCH (EQ + transient shaper) > SATURATE (3 bands, 12 types, 2x oversampled) > GLUE compressor
// > SMASH (parallel compression) > LOUDER > SOFT CLIP > LIMITER (ceiling). LUFS meters, LEARN, equal-loudness COMPARE.
#include <juce_core/juce_core.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <atomic>
#include <vector>

namespace pm69
{
enum Genre { gHouse, gTechHouse, gTechno, gHardTechno, gDnB, gBreaks, gUKG, gBassline, gDubstep, gTrance, gHipHop, kNumGenres };
enum SatType { stTape, stTube, stConsole, stTransistor, stWarm, stSoftClip, stHardClip, stDiode, stFuzz, stFold, stCrush, stRectify, kNumTypes };

const char* genreName (int);
const char* typeName (int);
float genreTargetLufs (int);     // PM69's starting point for a drum bus in that genre (short-term LUFS)
float satCurve (int type, float x);  // the raw curve, for tests

struct Params
{
    int genre = gHouse;
    float inDb = 0;
    float lowCut = 25;
    float kickHz = 55, kickDb = 0, crackDb = 0, airDb = 0;
    float attack = 0, sustain = 0;          // -100 .. +100 %
    std::array<int, 3> type { stTape, stTube, stTape };
    std::array<float, 3> drive { 0, 0, 0 };  // 0 .. 100
    float xLow = 150, xHigh = 4000;
    bool subSafe = true;
    float satMix = 100;
    bool glueOn = true; float thr = -14, ratio = 2, atkMs = 10, relMs = 150, scHp = 90, makeup = 0;
    float smash = 0;                        // %
    float louder = 0;                       // dB into the clipper / limiter
    float clip = 30;                        // %
    float ceiling = -0.3f;
    bool compare = false;
    double bpm = 120;
};

class Engine
{
public:
    void prepare (double sampleRate, int maxBlock);
    void reset();
    void process (float* L, float* R, int n, const Params&);
    int latency() const { return osLat + limLen; }

    // LEARN: listen for 8 bars (sets INPUT), then 8 bars to bring the output to the genre's target (sets LOUDER)
    void startLearn (double bpm);
    void cancelLearn() { learnPhase.store (0); }
    std::atomic<int> learnPhase { 0 };          // 0 idle, 1 listening, 2 matching, 3 finished (offsets waiting)
    std::atomic<float> learnProgress { 0 };
    float learnInOffset = 0, learnLouderOffset = 0;   // read + cleared by the processor when phase == 3
    void clearLearn() { learnInOffset = learnLouderOffset = 0; learnPhase.store (0); }

    // meters
    std::atomic<float> inLufs { -100 }, outLufs { -100 }, glueGr { 0 }, limGr { 0 }, clipDb { 0 }, matchDb { 0 };
    static constexpr int kHist = 100;               // 10 s, one point every 100 ms
    std::array<std::atomic<float>, kHist> histIn {}, histOut {};
    std::atomic<int> histPos { 0 };

private:
    double sr = 48000;
    struct Bq { double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
                inline double p (double x) { const double y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return y; }
                void clear() { z1 = z2 = 0; }
                void lp (double f, double fs, double q); void hp (double f, double fs, double q);
                void peak (double f, double fs, double q, double db); void shelf (double f, double fs, double db, bool high);
                void kShelf (double fs); void kHp (double fs); };
    // input stage
    std::array<Bq, 2> lowCutF, kickF, crackF, airF;
    float tFast = 0, tSlow = 0, sFast = 0, sSlow = 0, tGainDb = 0;
    // 2x oversampling (63-tap FIR up and down: 31 samples latency at the base rate)
    static constexpr int kTaps = 63;
    std::array<double, kTaps> fir {};
    std::array<std::array<double, kTaps>, 2> upHist {}, dnHist {};
    std::array<int, 2> upPos { 0, 0 }, dnPos { 0, 0 };
    int osLat = 31;
    void upsample (int ch, double x, double& y0, double& y1);
    double downsample (int ch, double y0, double y1);
    // crossovers at 2x (Linkwitz-Riley 24 dB)
    struct LR4 { Bq a, b; void lp (double f, double fs) { a.lp (f, fs, 0.70710678); b = a; } void hp (double f, double fs) { a.hp (f, fs, 0.70710678); b = a; }
                 double p (double x) { return b.p (a.p (x)); } void clear() { a.clear(); b.clear(); } };
    std::array<LR4, 2> x1lp, x1hp, x2lp, x2hp, apLp, apHp, subLpDry, subHpDry;
    float lastXL = -1, lastXH = -1;
    std::array<double, 2> crushHold { 0, 0 }, subMono { 0, 0 };
    std::array<Bq, 2> dcF;
    // glue + smash
    Bq scF; double glueEnv = 0, glueG = 0, smashEnv = 0, smashG = 0;
    // clip + limiter
    std::vector<float> limBufL, limBufR, limGainRing; int limLen = 0, limPos = 0, gPos = 0; float limG = 1;
    // compare (equal loudness): dry, delayed by the whole latency
    std::vector<float> dryL, dryR; int dryPos = 0; float matchG = 1;
    // LUFS (K-weighted): 100 ms blocks, short-term = last 30 blocks
    struct Meter { std::array<Bq, 2> s1, s2; double acc = 0; int cnt = 0; std::array<double, 30> blocks {}; int bpos = 0, filled = 0; float st = -100;
                   void prepare (double fs); void add (double l, double r); bool block (int blockLen); float shortTerm() const; };
    Meter mIn, mOut; int blockLen = 4800, blockCount = 0;
    // learn
    double learnLenSamples = 0, learnT = 0; double learnAcc = 0; int learnBlocks = 0; double lastAdjust = 0;
    void learnBlock (const Params&);
    float limRelCoef = 0.0f;
};
} // namespace pm69
