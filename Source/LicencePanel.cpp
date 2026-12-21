#include "LicencePanel.h"

namespace pm
{
namespace
{
    const juce::Colour yellow (0xfff5ff00), panelBg (0xff141414), greyText (0xff8a8a8a);
}

juce::String LicencePanel::trialButtonText (const Licence& l)
{
    const int d = l.daysLeft();
    return l.trialOver() ? juce::String ("TRIAL ENDED - UNLOCK") : "TRIAL: " + juce::String (d) + (d == 1 ? " DAY LEFT" : " DAYS LEFT");
}

LicencePanel::LicencePanel (Licence& l) : lic (l)
{
    for (auto* t : { &email, &serial })
    {
        t->setFont (juce::FontOptions (15.0f));
        t->setColour (juce::TextEditor::backgroundColourId, juce::Colour (0xff0a0a0a));
        t->setColour (juce::TextEditor::outlineColourId, yellow.withAlpha (0.6f));
        t->setColour (juce::TextEditor::focusedOutlineColourId, yellow);
        t->setColour (juce::TextEditor::textColourId, juce::Colours::white);
        addAndMakeVisible (t);
    }
    email.setTextToShowWhenEmpty ("Your email (the one you bought with)", greyText);
    serial.setMultiLine (true, true);
    serial.setReturnKeyStartsNewLine (false);
    serial.setTextToShowWhenEmpty ("Paste your serial here (" + lic.product() + "-...)", greyText);
    buyBtn.setButtonText ("BUY " + lic.product());
    unlockBtn.onClick = [this]
    {
        if (lic.unlock (email.getText(), serial.getText()))
            message = "Thank you! " + lic.product() + " is unlocked on this computer.";
        else
            message = "That serial doesn't match that email. Check both and try again.";
        repaint();
    };
    buyBtn.onClick = [] { juce::URL ("https://castaspell.biz").launchInDefaultBrowser(); };
    closeBtn.onClick = [this] { message.clear(); if (onClose) onClose(); };
    for (auto* b : { &unlockBtn, &buyBtn, &closeBtn }) addAndMakeVisible (b);
}

void LicencePanel::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colours::black.withAlpha (0.82f));
    auto box = getLocalBounds().withSizeKeepingCentre (560, 380).toFloat();
    g.setColour (panelBg); g.fillRoundedRectangle (box, 12.0f);
    g.setColour (yellow); g.drawRoundedRectangle (box.reduced (0.5f), 12.0f, 2.0f);
    auto r = box.reduced (28.0f);
    g.setFont (juce::FontOptions (26.0f, juce::Font::bold)); g.setColour (yellow);
    g.drawText (lic.isLicensed() ? lic.product() + " IS UNLOCKED" : "UNLOCK " + lic.product(), r.removeFromTop (34.0f), juce::Justification::centredLeft);
    g.setFont (juce::FontOptions (14.0f)); g.setColour (juce::Colours::white);
    const juce::String info = lic.isLicensed() ? "Licensed to " + lic.email()
                            : (lic.trialOver() ? "Your 14-day trial has ended. " + lic.product() + " is passing your sound through untouched until you unlock it."
                                               : "You have " + juce::String (lic.daysLeft()) + " days of the free trial left. Everything works during the trial.");
    g.drawFittedText (info, r.removeFromTop (44.0f).toNearestInt(), juce::Justification::topLeft, 2);
    if (message.isNotEmpty())
    {
        g.setColour (lic.isLicensed() ? yellow : juce::Colour (0xffff6b6b)); g.setFont (juce::FontOptions (14.0f, juce::Font::bold));
        g.drawFittedText (message, box.reduced (28.0f).removeFromBottom (82.0f).removeFromTop (20.0f).toNearestInt(), juce::Justification::centredLeft, 1);
    }
}

void LicencePanel::resized()
{
    auto box = getLocalBounds().withSizeKeepingCentre (560, 380).reduced (28);
    box.removeFromTop (88);
    email.setBounds (box.removeFromTop (34)); box.removeFromTop (10);
    serial.setBounds (box.removeFromTop (96)); box.removeFromTop (34);
    auto row = box.removeFromTop (38);
    unlockBtn.setBounds (row.removeFromLeft (180)); row.removeFromLeft (12);
    buyBtn.setBounds (row.removeFromLeft (160));
    closeBtn.setBounds (row.removeFromRight (100));
}
} // namespace pm
