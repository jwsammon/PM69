#pragma once
// PIANOMAN licensing: serials tied to the buyer's email, a 14-day trial.
// The plug-in only holds the PUBLIC key: it can check serials but can't make them.
#include <juce_core/juce_core.h>
#include <juce_data_structures/juce_data_structures.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <atomic>

namespace pm
{
class Licence
{
public:
    static constexpr int trialDays = 14;
    Licence (const char* productCode, const char* publicKeyHex);

    bool verify (const juce::String& email, const juce::String& serial) const;
    void check();                                                   // reads the licence files
    bool unlock (const juce::String& email, const juce::String& serial);   // true = saved and unlocked

    bool isLicensed() const noexcept { return licensed.load(); }
    bool trialOver() const noexcept  { return ended.load(); }
    int  daysLeft() const noexcept   { return left.load(); }
    bool locked() const noexcept     { return ! licensed.load() && ended.load(); }   // trial over, not bought
    juce::String email() const       { const juce::ScopedLock sl (lock); return licEmail; }
    const juce::String& product() const noexcept { return code; }

    juce::PropertiesFile::Options settings (bool backup) const;
    static juce::String testFolder;    // tests only: keeps test licences away from real ones

private:
    juce::String code, keyHex;
    std::atomic<bool> licensed { false }, ended { false };
    std::atomic<int> left { trialDays };
    juce::CriticalSection lock;
    juce::String licEmail;
};

// When the trial is over the sound passes straight through. This keeps it in time with
// what the plug-in tells the DAW (its latency), so nothing jumps when it locks.
class BypassDelay
{
public:
    void prepare (int numChannels, int maxLatency, int blockSize);
    void process (juce::AudioBuffer<float>& buffer, int latency);
private:
    juce::AudioBuffer<float> ring;
    int size = 0, pos = 0;
};
} // namespace pm
