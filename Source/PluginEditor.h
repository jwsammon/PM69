#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include "LicencePanel.h"
#include "PMLook.h"

// the last 10 seconds: input loudness (grey), output loudness (yellow) and the genre's target (dashed)
class LoudView : public juce::Component
{
public:
    explicit LoudView (PM69AudioProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
private:
    PM69AudioProcessor& proc;
};

class PM69AudioProcessorEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit PM69AudioProcessorEditor (PM69AudioProcessor&);
    ~PM69AudioProcessorEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseEnter (const juce::MouseEvent&) override;
    static constexpr int W = 1280, H = 760;

    juce::TextButton licBtn;
    std::unique_ptr<pm::LicencePanel> licPanel;
    bool licShownOnce = false; int licTicks = 0;
    void showLicence (bool show);
    void updateLicence();

    struct Main : juce::Component
    {
        PM69AudioProcessorEditor& ed;
        explicit Main (PM69AudioProcessorEditor& e) : ed (e) {}
        void paint (juce::Graphics& g) override { ed.paintMain (g); }
    } main { *this };
    juce::String helpText;
    juce::TextButton presetBtn, prevBtn { "<" }, nextBtn { ">" }, saveBtn { "SAVE" }, bypassBtn { "BYPASS" }, compareBtn { "COMPARE" };
    juce::TextButton learnBtn { "LEARN" }, randBtn { "RANDOMIZE" }, subBtn { "SUB SAFE" }, glueOnBtn { "ON" };
    std::array<juce::TextButton, 3> lockBtns;
    juce::ComboBox genreBox;
    LoudView view;
    juce::String learnMsg;
    void stepPreset (int dir);
    void showPresetMenu();
    void refreshPreset();
    void tick() { timerCallback(); }

private:
    void timerCallback() override;
    void paintMain (juce::Graphics&);
    void layout();
    PM69AudioProcessor& proc;
    // PM69 uses its own built-in font (Inter), so it looks the same on Windows and Mac
    struct Look : pm::PMLookAndFeel
    {
        Look();
        juce::Typeface::Ptr getTypefaceForFont (const juce::Font&) override;
        juce::Typeface::Ptr regular, bold;
    };
    Look lnf;
    static int openEditors;
    juce::Image logo;
    using SA = juce::AudioProcessorValueTreeState::SliderAttachment;
    using BA = juce::AudioProcessorValueTreeState::ButtonAttachment;
    using CA = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    std::vector<std::unique_ptr<SA>> sa; std::vector<std::unique_ptr<BA>> ba; std::vector<std::unique_ptr<CA>> ca;
    void knob (pm::KnobBox& k, const char* id);
    void combo (juce::ComboBox& c, const char* id, const juce::String& help);
    void toggle (juce::TextButton& b, const char* id, const juce::String& help);
    float val (const juce::String& id) const { return proc.apvts.getRawParameterValue (id)->load(); }
    bool syncingGenre = false; int lastLearn = 0;

    std::array<juce::ComboBox, 3> typeBoxes;
    pm::KnobBox inK { "INPUT", "INPUT: level into PM69. LEARN sets it for you, so the drums go in at the same level every time." },
                lowCutK { "LOW CUT", "LOW CUT: removes rumble below this, before anything else." },
                kickK { "KICK PUNCH", "KICK PUNCH: more (or less) of the kick's low thump." },
                kickHzK { "KICK FREQ", "KICK FREQ: where the kick's thump sits. Set it to your kick's note (most sit between 45 and 70 Hz)." },
                crackK { "SNARE CRACK", "SNARE CRACK: the crack of snares and claps (around 3 kHz)." },
                airK { "AIR", "AIR: the shine on hats and cymbals (above 10 kHz)." },
                atkK { "ATTACK", "ATTACK: more punch on every hit (right) or softer hits (left)." },
                susK { "SUSTAIN", "SUSTAIN: longer tails and more room (right) or tighter, drier drums (left)." },
                d1K { "DRIVE", "LOW DRIVE: saturation on the low band (kick body). With SUB SAFE the deep sub stays clean." },
                d2K { "DRIVE", "MID DRIVE: saturation on the mid band (snares, claps, toms). Most of the loudness comes from here." },
                d3K { "DRIVE", "HIGH DRIVE: saturation on the high band (hats, cymbals). Keep it lower for smooth tops." },
                mixK { "MIX", "MIX: how much of the saturated sound you hear. Lower it for parallel saturation." },
                xLowK { "LOW SPLIT", "LOW SPLIT: where the low band ends and the mid band starts." },
                xHighK { "HIGH SPLIT", "HIGH SPLIT: where the mid band ends and the high band starts." },
                thrK { "THRESHOLD", "THRESHOLD: the glue compressor starts working above this. Watch the GR meter: 1 to 4 dB is classic bus glue." },
                ratioK { "RATIO", "RATIO: how hard it compresses. 2:1 gentle glue, 4:1 punchy, 10:1 squashed." },
                gAtkK { "ATTACK", "GLUE ATTACK: slower lets the hit's punch through before it compresses." },
                gRelK { "RELEASE", "GLUE RELEASE: how fast it lets go. Set it so the meter moves in time with the groove." },
                scK { "LOW CUT", "GLUE LOW CUT: the compressor ignores the sub below this, so the kick doesn't make everything pump." },
                makeK { "MAKEUP", "MAKEUP: level back after compression." },
                smashK { "SMASH", "SMASH: heavy parallel compression blended in. Fuller, louder, more room." },
                louderK { "LOUDER", "LOUDER: pushes the drums into the soft clip and limiter. LEARN sets it to the genre's target." },
                clipK { "SOFT CLIP", "SOFT CLIP: rounds off the peaks before the limiter, so it gets louder without squashing." },
                ceilK { "CEILING", "CEILING: the limiter never lets anything go over this." };
    std::array<juce::Rectangle<int>, 7> boxes;
};
