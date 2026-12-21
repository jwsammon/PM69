#pragma once
// The unlock screen: email + serial, UNLOCK, BUY, CLOSE. Covers the whole plug-in window.
#include <juce_gui_basics/juce_gui_basics.h>
#include "Licence.h"

namespace pm
{
class LicencePanel : public juce::Component
{
public:
    explicit LicencePanel (Licence& l);
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override {}   // clicks don't reach the plug-in behind
    juce::TextEditor email, serial;
    juce::TextButton unlockBtn { "UNLOCK" }, buyBtn, closeBtn { "CLOSE" };
    juce::String message;
    std::function<void()> onClose;
    static juce::String trialButtonText (const Licence& l);    // "TRIAL: 9 DAYS LEFT" / "TRIAL ENDED - UNLOCK"
private:
    Licence& lic;
};
} // namespace pm
