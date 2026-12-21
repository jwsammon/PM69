#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "Licence.h"
#include "Engine.h"
#include "Presets.h"

class PM69AudioProcessor : public juce::AudioProcessor
{
public:
    pm::Licence licence { "PM69", "b977ca7c44734d88a1e38a128f6e15ebf4d19ff9fed87353cc9163dac3ee45cb4b5e0e7c15733e899ec55586be89a1becff3b4cc9f3ea7dbf6805b3ed080717ae9ca6f69eba02460f879650c46f2d3faf1fd9813edc6f953c4d16d51297a1785" };
    pm::BypassDelay licBypass;

    PM69AudioProcessor();
    ~PM69AudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "PM69 Drum Master"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.5; }

    int getNumPrograms() override { return (int) pm69::factoryPresets().size(); }
    int getCurrentProgram() override { return juce::jmax (0, currentFactory); }
    void setCurrentProgram (int i) override { loadFactory (i); }
    const juce::String getProgramName (int i) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    // presets
    void loadFactory (int index);
    bool loadUser (const juce::File& f);
    bool saveUser (const juce::String& name);
    static juce::File userFolder();
    juce::Array<juce::File> userPresets() const;
    juce::String presetName { "House Drums" };
    int currentFactory = 1;
    std::function<void()> onPresetChanged;
    void applyValues (const juce::String& values);
    static juce::String userFolderOverride;

    // GENRE menu: loads that genre's starting point
    void applyGenre (int genre);
    // RANDOMIZE: new saturation for the bands that aren't locked
    void randomizeDrive();
    // LEARN: 8 bars to set INPUT, 8 bars to set LOUDER for the genre's target
    void startLearn() { engine.startLearn (bpm.load()); }
    void cancelLearn() { engine.cancelLearn(); }

    pm69::Engine engine;
    pm69::Params snapshot() const;
    void setValue (const juce::String& id, float v);
    double currentBpm() const { return bpm.load(); }

private:
    std::vector<std::atomic<float>*> ptr;
    juce::Random rnd;
    std::atomic<double> bpm { 120.0 };
    juce::AudioBuffer<float> monoR;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PM69AudioProcessor)
};
