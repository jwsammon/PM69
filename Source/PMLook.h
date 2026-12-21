#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

namespace pm
{
const juce::Colour yellow { 0xfff5ff00 };
const juce::Colour black  { 0xff000000 };
const juce::Colour panel  { 0xff121212 };
const juce::Colour grey   { 0xff8a8a8a };

class PMLookAndFeel : public juce::LookAndFeel_V4
{
public:
    PMLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&) override;
    void drawLinearSlider (juce::Graphics&, int x, int y, int w, int h, float pos, float minPos, float maxPos, juce::Slider::SliderStyle, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
    juce::Font getTextButtonFont (juce::TextButton&, int h) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    juce::Font getPopupMenuFont() override;
    juce::Label* createSliderTextBox (juce::Slider&) override;
};

// a knob with its name above and its value below
class KnobBox : public juce::Component
{
public:
    KnobBox (const juce::String& name, const juce::String& help, bool big = false);
    void paint (juce::Graphics&) override;
    void resized() override;
    juce::Slider s;
    juce::String name;
    bool big;
};

void setHelp (juce::Component& c, const juce::String& help);
} // namespace pm
