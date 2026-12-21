#include "PMLook.h"
using namespace juce;

namespace pm
{
PMLookAndFeel::PMLookAndFeel()
{
    setColour (ComboBox::backgroundColourId, Colour (0xff181818));
    setColour (ComboBox::outlineColourId, yellow.withAlpha (0.5f));
    setColour (ComboBox::textColourId, Colours::white);
    setColour (ComboBox::arrowColourId, yellow);
    setColour (PopupMenu::backgroundColourId, Colour (0xff0d0d0d));
    setColour (PopupMenu::highlightedBackgroundColourId, yellow);
    setColour (PopupMenu::highlightedTextColourId, black);
    setColour (PopupMenu::textColourId, Colours::white);
    setColour (PopupMenu::headerTextColourId, yellow);
    setColour (Slider::textBoxTextColourId, Colours::white);
    setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
    setColour (Slider::textBoxBackgroundColourId, Colours::transparentBlack);
    setColour (Label::textColourId, Colours::white);
    setColour (TooltipWindow::backgroundColourId, Colour (0xff1e1e1e));
    setColour (TooltipWindow::textColourId, Colours::white);
    setColour (AlertWindow::backgroundColourId, Colour (0xff141414));
    setColour (AlertWindow::textColourId, Colours::white);
    setColour (TextEditor::backgroundColourId, Colour (0xff1c1c1c));
    setColour (TextEditor::outlineColourId, yellow.withAlpha (0.5f));
}

void PMLookAndFeel::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos, float start, float end, Slider& s)
{
    const auto bounds = Rectangle<int> (x, y, w, h).toFloat().reduced (3.0f);
    const float r = std::min (bounds.getWidth(), bounds.getHeight()) / 2.0f;
    const auto c = bounds.getCentre();
    const float angle = start + pos * (end - start);
    const float th = r > 30 ? 4.0f : 3.0f;
    Path track, val;
    track.addCentredArc (c.x, c.y, r - th, r - th, 0.0f, start, end, true);
    g.setColour (Colour (0xff2a2a2a));
    g.strokePath (track, PathStrokeType (th, PathStrokeType::curved, PathStrokeType::rounded));
    const bool bipolar = s.getMinimum() < 0.0 && s.getMaximum() > 0.0;
    const float from = bipolar ? start + (float) s.valueToProportionOfLength (0.0) * (end - start) : start;
    val.addCentredArc (c.x, c.y, r - th, r - th, 0.0f, std::min (from, angle), std::max (from, angle), true);
    g.setColour (s.isEnabled() ? yellow : grey.withAlpha (0.5f));
    g.strokePath (val, PathStrokeType (th, PathStrokeType::curved, PathStrokeType::rounded));
    g.setColour (Colour (0xff1c1c1c));
    g.fillEllipse (Rectangle<float> (r * 1.25f, r * 1.25f).withCentre (c));
    Path ptr;
    ptr.addRoundedRectangle (-1.5f, -r * 0.6f, 3.0f, r * 0.32f, 1.5f);
    g.setColour (s.isEnabled() ? Colours::white : grey);
    g.fillPath (ptr, AffineTransform::rotation (angle).translated (c));
}

void PMLookAndFeel::drawLinearSlider (Graphics& g, int x, int y, int w, int h, float pos, float, float, Slider::SliderStyle, Slider& s)
{
    // horizontal, bipolar (0 in the middle) - the MOD MATRIX amounts
    const float cy = y + h * 0.5f;
    g.setColour (Colour (0xff2a2a2a));
    g.fillRoundedRectangle ((float) x, cy - 3.0f, (float) w, 6.0f, 3.0f);
    const float zero = x + (float) s.valueToProportionOfLength (0.0) * w;
    g.setColour (exactlyEqual (s.getValue(), 0.0) ? grey : yellow);
    g.fillRect (std::min (pos, zero), cy - 3.0f, std::abs (pos - zero), 6.0f);
    g.setColour (Colour (0xff555555)); g.fillRect (zero - 0.5f, cy - 6.0f, 1.0f, 12.0f);
    g.setColour (Colours::white);
    g.fillRoundedRectangle (pos - 3.0f, cy - 7.0f, 6.0f, 14.0f, 2.0f);
    g.setFont (Font (FontOptions (11.0f, Font::bold)));
    g.setColour (exactlyEqual (s.getValue(), 0.0) ? grey : Colours::white);
    const bool left = s.getValue() > 0.0;
    g.drawText (s.getTextFromValue (s.getValue()), x, y, w, (int) (cy - 7.0f) - y + 1, left ? Justification::bottomLeft : Justification::bottomRight);
}

void PMLookAndFeel::drawButtonBackground (Graphics& g, Button& b, const Colour&, bool over, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (1.0f);
    const bool on = b.getToggleState();
    Colour fill = on ? yellow : Colour (0xff1c1c1c);
    if (down) fill = fill.darker (0.25f); else if (over) fill = fill.brighter (0.12f);
    g.setColour (fill);
    g.fillRoundedRectangle (r, 5.0f);
    if (! on) { g.setColour (yellow.withAlpha (0.45f)); g.drawRoundedRectangle (r, 5.0f, 1.2f); }
    b.setColour (TextButton::textColourOffId, on ? black : Colours::white);
    b.setColour (TextButton::textColourOnId, black);
}

Font PMLookAndFeel::getTextButtonFont (TextButton&, int h) { return Font (FontOptions (std::min (16.0f, h * 0.5f), Font::bold)); }
Font PMLookAndFeel::getComboBoxFont (ComboBox& c) { return Font (FontOptions (std::min (15.0f, c.getHeight() * 0.6f), Font::bold)); }
Font PMLookAndFeel::getPopupMenuFont() { return Font (FontOptions (15.0f)); }
Label* PMLookAndFeel::createSliderTextBox (Slider& s)
{
    auto* l = LookAndFeel_V4::createSliderTextBox (s);
    l->setFont (Font (FontOptions (12.5f)));
    l->setColour (Label::outlineColourId, Colours::transparentBlack);
    l->setColour (Label::backgroundColourId, Colours::transparentBlack);
    return l;
}

void setHelp (Component& c, const String& help) { c.getProperties().set ("help", help); }

KnobBox::KnobBox (const String& n, const String& help, bool b) : name (n), big (b)
{
    s.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
    s.setTextBoxStyle (Slider::TextBoxBelow, false, 1, 16);   // real width set in resized(), which rebuilds the box in the right style
    s.setScrollWheelEnabled (true);
    setHelp (*this, help); setHelp (s, help);
    addAndMakeVisible (s);
}
void KnobBox::paint (Graphics& g)
{
    g.setColour (grey);
    g.setFont (Font (FontOptions (big ? 14.0f : 11.5f, Font::bold)));
    g.drawText (name, getLocalBounds().removeFromTop (14), Justification::centred);
}
void KnobBox::resized()
{
    s.setTextBoxStyle (Slider::TextBoxBelow, false, getWidth(), 16);
    s.setBounds (getLocalBounds().withTrimmedTop (14));
}
} // namespace pm
