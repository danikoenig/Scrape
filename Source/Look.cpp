#include "Look.h"
#include "Colours.h"
#include <cmath>



//==============================================================================
// LookAndFeel
ScrapeLookAndFeel::ScrapeLookAndFeel() { setTheme (0); }

void ScrapeLookAndFeel::setTheme (int index)
{
    th = &ScrapeTheme::get (index);
    SCRAPE_THEME (*th)
    setColour (juce::Slider::textBoxTextColourId, text);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxHighlightColourId, accent.withAlpha (0.4f));
    setColour (juce::Label::textColourId, text);
    setColour (juce::TextButton::textColourOffId, text);
    setColour (juce::TextButton::textColourOnId, text);
    setColour (juce::TextEditor::highlightColourId, accent.withAlpha (0.35f));
    setColour (juce::CaretComponent::caretColourId, accent);
    setColour (juce::PopupMenu::backgroundColourId, card);
    setColour (juce::PopupMenu::textColourId, text);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, cardBorder.brighter (0.2f));
    setColour (juce::PopupMenu::highlightedTextColourId, text);
    setColour (juce::ComboBox::textColourId, text);
}

void ScrapeLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                        float startAngle, float endAngle, juce::Slider& s)
{
    SCRAPE_THEME (*th)
    const auto col = TH.role (s.getProperties().getWithDefault ("accent", ShooterColours::accent.toString()).toString());
    auto bounds = juce::Rectangle<int> (x, y, w, h).toFloat();
    const float size = juce::jmin (bounds.getWidth(), bounds.getHeight()) - 6.0f;
    auto r = juce::Rectangle<float> (size, size).withCentre (bounds.getCentre());
    const auto c = r.getCentre();
    const float radius = size * 0.5f;
    const float lineW = juce::jmax (3.0f, size * 0.075f);
    const float arcR = radius - lineW * 0.5f;
    const float angle = startAngle + pos * (endAngle - startAngle);
    const bool hover = s.isMouseOverOrDragging();

    // Track
    juce::Path track;
    track.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, startAngle, endAngle, true);
    g.setColour (knobTrack);
    g.strokePath (track, juce::PathStrokeType (lineW, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // Wert (bipolar von der Mitte)
    const bool bipolar = (bool) s.getProperties().getWithDefault ("bipolar", false);
    const float from = bipolar ? (startAngle + endAngle) * 0.5f : startAngle;
    if (std::abs (angle - from) > 0.001f)
    {
        juce::Path val;
        val.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, juce::jmin (from, angle), juce::jmax (from, angle), true);
        g.setColour (col.withAlpha (0.25f));
        g.strokePath (val, juce::PathStrokeType (lineW * 2.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (col);
        g.strokePath (val, juce::PathStrokeType (lineW, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // Body
    const float bodyR = arcR - lineW * 1.6f;
    auto body = juce::Rectangle<float> (bodyR * 2.0f, bodyR * 2.0f).withCentre (c);
    g.setGradientFill (juce::ColourGradient (knobBody.brighter (hover ? 0.25f : 0.15f), body.getX(), body.getY(),
                                             knobBody.darker (0.3f), body.getRight(), body.getBottom(), false));
    g.fillEllipse (body);
    g.setColour (juce::Colours::white.withAlpha (0.06f));
    g.drawEllipse (body.reduced (0.5f), 1.0f);

    // Zeiger
    const float px = c.x + std::sin (angle) * bodyR * 0.72f;
    const float py = c.y - std::cos (angle) * bodyR * 0.72f;
    const float qx = c.x + std::sin (angle) * bodyR * 0.25f;
    const float qy = c.y - std::cos (angle) * bodyR * 0.25f;
    g.setColour (text);
    g.drawLine (qx, qy, px, py, 2.2f);
}

juce::Label* ScrapeLookAndFeel::createSliderTextBox (juce::Slider& s)
{
    SCRAPE_THEME (*th)
    auto* l = LookAndFeel_V4::createSliderTextBox (s);
    l->setFont (F (11.5f));
    l->setColour (juce::Label::textColourId, text.withAlpha (0.9f));
    l->setColour (juce::Label::backgroundColourId, juce::Colours::transparentBlack);
    l->setColour (juce::Label::outlineColourId, juce::Colours::transparentBlack);
    l->setColour (juce::TextEditor::backgroundColourId, inset);
    l->setColour (juce::TextEditor::textColourId, text);
    l->setColour (juce::TextEditor::outlineColourId, accent);
    return l;
}

void ScrapeLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&,
                                            bool highlighted, bool down)
{
    SCRAPE_THEME (*th)
    auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    const bool primary = (bool) b.getProperties().getWithDefault ("primary", false);
    if ((bool) b.getProperties().getWithDefault ("block", false))
    {
        // Eckiger Aktionsblock (PLAY): gedrueckt = gefuellt
        g.setColour (down ? accent : highlighted ? cardBorder : inset);
        g.fillRect (r);
        g.setColour (down ? accent : (highlighted ? textDim : cardBorder.brighter (0.2f)));
        g.drawRect (r, 1.2f);
        return;
    }
    if (b.getProperties().contains ("fill"))
    {
        // Farbiger Schalter (Lead A..D, Mute): an = gefuellt, aus = Rahmen
        const auto col = TH.role (b.getProperties()["fill"].toString());
        const bool on = b.getToggleState();
        g.setColour (on ? col : inset);
        g.fillRoundedRectangle (r, 5.0f);
        g.setColour (on ? col : (highlighted ? col.withAlpha (0.8f) : col.withAlpha (0.35f)));
        g.drawRoundedRectangle (r, 5.0f, 1.2f);
        if (down)
        {
            g.setColour (juce::Colours::white.withAlpha (0.15f));
            g.fillRoundedRectangle (r, 5.0f);
        }
        return;
    }
    if (primary)
    {
        g.setGradientFill (juce::ColourGradient (accent2, r.getX(), r.getY(), accent, r.getRight(), r.getBottom(), false));
        g.fillRoundedRectangle (r, 6.0f);
        if (highlighted || down)
        {
            g.setColour (juce::Colours::white.withAlpha (down ? 0.2f : 0.1f));
            g.fillRoundedRectangle (r, 6.0f);
        }
        b.setColour (juce::TextButton::textColourOffId, onAccent);
        return;
    }
    g.setColour (down ? cardBorder.brighter (0.2f) : highlighted ? cardBorder : inset);
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (cardBorder.brighter (0.15f));
    g.drawRoundedRectangle (r, 6.0f, 1.0f);
}

void ScrapeLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool highlighted, bool)
{
    SCRAPE_THEME (*th)
    auto r = b.getLocalBounds().toFloat().reduced (1.0f);
    const auto col = TH.role (b.getProperties().getWithDefault ("accent", ShooterColours::accent.toString()).toString());
    const auto style = b.getProperties().getWithDefault ("style", "power").toString();
    const bool on = b.getToggleState();

    if (style == "segment")
    {
        // SOFT | HARD
        g.setColour (inset);
        g.fillRoundedRectangle (r, 6.0f);
        g.setColour (cardBorder);
        g.drawRoundedRectangle (r, 6.0f, 1.0f);
        auto left = r.withWidth (r.getWidth() * 0.5f).reduced (2.0f);
        auto right = left.withX (r.getCentreX() + 2.0f);
        g.setColour (col.withAlpha (0.9f));
        g.fillRoundedRectangle (on ? right : left, 4.0f);
        g.setFont (F (11.0f, juce::Font::bold));
        g.setColour (on ? textDim : onAccent);
        g.setFont (F (10.0f, juce::Font::bold));
        g.drawFittedText (b.getProperties().getWithDefault ("left", "SOFT").toString(), left.toNearestInt(), juce::Justification::centred, 1, 0.7f);
        g.setColour (on ? onAccent : textDim);
        g.drawFittedText (b.getProperties().getWithDefault ("right", "HARD").toString(), right.toNearestInt(), juce::Justification::centred, 1, 0.7f);
        return;
    }

    if (style == "sidebar")
    {
        g.setColour (on ? col.withAlpha (0.18f) : inset);
        g.fillRoundedRectangle (r, 6.0f);
        g.setColour (on ? col : (highlighted ? textDim : cardBorder.brighter (0.2f)));
        g.drawRoundedRectangle (r, 6.0f, 1.2f);
        auto ic = juce::Rectangle<float> (18.0f, 14.0f).withCentre (r.getCentre());
        g.setColour (on ? text : textDim);
        g.drawRoundedRectangle (ic, 2.0f, 1.5f);
        g.fillRoundedRectangle (ic.withWidth (6.0f), 2.0f);
        return;
    }

    if (style == "keys")
    {
        // Mini-Keyboard wie in Bitwig
        g.setColour (on ? col.withAlpha (0.2f) : inset);
        g.fillRoundedRectangle (r, 5.0f);
        g.setColour (on ? col : (highlighted ? textDim : cardBorder.brighter (0.2f)));
        g.drawRoundedRectangle (r, 5.0f, 1.2f);

        auto kb = juce::Rectangle<float> (26.0f, 14.0f).withCentre ({ r.getX() + 19.0f, r.getCentreY() });
        const float kw = kb.getWidth() / 5.0f;
        for (int i = 0; i < 5; ++i)
        {
            g.setColour (on ? text : textDim);
            g.fillRect (kb.getX() + (float) i * kw + 0.5f, kb.getY(), kw - 1.0f, kb.getHeight());
        }
        g.setColour (on ? onAccent : inset);
        for (int i : { 1, 2, 4 })
            g.fillRect (kb.getX() + (float) i * kw - kw * 0.3f, kb.getY(), kw * 0.6f, kb.getHeight() * 0.6f);

        g.setColour (on ? text : textDim);
        g.setFont (F (10.5f, juce::Font::bold));
        g.drawText (on ? "CHROMATIC" : "ONE KEY", r.withTrimmedLeft (36.0f), juce::Justification::centredLeft);
        return;
    }

    if (style == "block")
    {
        // Eckiger Schalter in voller Breite: an = gefuellt, aus = Rahmen
        g.setColour (on ? col : (highlighted ? cardBorder : inset));
        g.fillRect (r);
        g.setColour (on ? col : (highlighted ? textDim : cardBorder.brighter (0.2f)));
        g.drawRect (r, 1.2f);
        g.setColour (on ? onAccent : text);
        g.setFont (F (13.0f, juce::Font::bold));
        g.drawText (b.getButtonText(), r.toNearestInt(), juce::Justification::centred);
        return;
    }

    if (style == "labelled")
    {
        // Pill mit Punkt und eigenem Text (z.B. KEY SYNC)
        g.setColour (on ? col.withAlpha (0.18f) : inset);
        g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
        g.setColour (on ? col : (highlighted ? textDim : cardBorder.brighter (0.2f)));
        g.drawRoundedRectangle (r, r.getHeight() * 0.5f, 1.2f);
        auto dot = juce::Rectangle<float> (8.0f, 8.0f).withCentre ({ r.getX() + 13.0f, r.getCentreY() });
        g.setColour (on ? col : textDim.withAlpha (0.5f));
        g.fillEllipse (dot);
        g.setColour (on ? text : textDim);
        g.setFont (F (10.5f, juce::Font::bold));
        g.drawFittedText (b.getButtonText(), r.withTrimmedLeft (22.0f).withTrimmedRight (6.0f).toNearestInt(), juce::Justification::centred, 1, 0.7f);
        return;
    }

    // Power-Pill
    g.setColour (on ? col.withAlpha (0.18f) : inset);
    g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
    g.setColour (on ? col : (highlighted ? textDim : cardBorder.brighter (0.2f)));
    g.drawRoundedRectangle (r, r.getHeight() * 0.5f, 1.2f);
    auto dot = juce::Rectangle<float> (8.0f, 8.0f).withCentre ({ r.getX() + 14.0f, r.getCentreY() });
    g.setColour (on ? col : textDim.withAlpha (0.5f));
    g.fillEllipse (dot);
    g.setColour (on ? text : textDim);
    g.setFont (F (11.0f, juce::Font::bold));
    g.drawText (on ? "ON" : "OFF", r.withTrimmedLeft (22.0f), juce::Justification::centred);
}

void ScrapeLookAndFeel::drawScrollbar (juce::Graphics& g, juce::ScrollBar&, int x, int y, int w, int h, bool vertical,
                                     int thumbStart, int thumbSize, bool over, bool down)
{
    SCRAPE_THEME (*th)
    auto thumb = vertical ? juce::Rectangle<int> (x, thumbStart, w, thumbSize)
                          : juce::Rectangle<int> (thumbStart, y, thumbSize, h);
    g.setColour (textDim.withAlpha (over || down ? 0.6f : 0.3f));
    g.fillRoundedRectangle (thumb.reduced (1).toFloat(), 3.0f);
}

//==============================================================================
void Meter::paint (juce::Graphics& g)
{
    SCRAPE_THEME (ScrapeLookAndFeel::of (*this))
    auto r = getLocalBounds().toFloat();
    g.setColour (textDim);
    g.setFont (F (9.5f, juce::Font::bold));
    g.drawText (isReduction ? "GR" : "OUT", r.withHeight (12.0f).expanded (10.0f, 0.0f), juce::Justification::centred);
    auto bar = r.withTrimmedTop (16.0f).withTrimmedBottom (16.0f);
    g.setColour (inset);
    g.fillRoundedRectangle (bar, 3.0f);

    float frac;
    juce::String label;
    if (isReduction)
    {
        frac = juce::jlimit (0.0f, 1.0f, value / 12.0f);
        label = value > 0.05f ? "-" + juce::String (value, 1) : "0.0";
        // von oben nach unten
        auto fill = bar.withHeight (bar.getHeight() * frac);
        g.setColour (colour);
        g.fillRoundedRectangle (fill, 3.0f);
    }
    else
    {
        const float db = juce::Decibels::gainToDecibels (value, -60.0f);
        frac = juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 66.0f);
        label = value > 0.0001f ? juce::String (db, 1) : "-inf";
        auto fill = bar.withTrimmedTop (bar.getHeight() * (1.0f - frac));
        g.setGradientFill (juce::ColourGradient (value > 1.0f ? recRed : colour, 0.0f, bar.getY(),
                                                 colour.darker (0.4f), 0.0f, bar.getBottom(), false));
        g.fillRoundedRectangle (fill, 3.0f);
        // 0-dB-Linie
        const float y0 = bar.getBottom() - bar.getHeight() * (60.0f / 66.0f);
        g.setColour (juce::Colours::white.withAlpha (0.3f));
        g.drawHorizontalLine ((int) y0, bar.getX(), bar.getRight());
    }

    g.setColour (textDim);
    g.setFont (F (10.0f));
    g.drawText (label, r.withTop (r.getBottom() - 14.0f).expanded (12.0f, 0.0f), juce::Justification::centred);
}


void ScrapeLookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool)
{
    SCRAPE_THEME (*th)
    juce::Colour c = text;
    if (b.getProperties().contains ("fill"))
        c = b.getToggleState() ? onAccent : TH.role (b.getProperties()["fill"].toString());
    else if ((bool) b.getProperties().getWithDefault ("block", false))
        c = b.isDown() ? onAccent : text;
    else if ((bool) b.getProperties().getWithDefault ("primary", false))
        c = onAccent;
    if (! b.isEnabled())
        c = c.withAlpha (0.35f);
    g.setColour (c);
    g.setFont (F ((float) juce::jmin (13, b.getHeight() - 8), juce::Font::bold));
    g.drawText (b.getButtonText(), b.getLocalBounds(), juce::Justification::centred);
}

void ScrapeLookAndFeel::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box)
{
    SCRAPE_THEME (*th)
    auto r = juce::Rectangle<float> (0.0f, 0.0f, (float) w, (float) h).reduced (0.5f);
    const auto col = TH.role (box.getProperties().getWithDefault ("accent", ShooterColours::accent.toString()).toString());
    g.setColour (inset);
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (box.isMouseOver (true) ? col : cardBorder.brighter (0.15f));
    g.drawRoundedRectangle (r, 6.0f, 1.0f);
    juce::Path arrow;
    const float ax = (float) w - 16.0f, ay = (float) h * 0.5f;
    arrow.addTriangle (ax - 4.0f, ay - 2.0f, ax + 4.0f, ay - 2.0f, ax, ay + 3.0f);
    g.setColour (col);
    g.fillPath (arrow);
}

void ScrapeLookAndFeel::positionComboBoxText (juce::ComboBox& box, juce::Label& label)
{
    SCRAPE_THEME (*th)
    label.setBounds (8, 0, box.getWidth() - 28, box.getHeight());
    label.setFont (getComboBoxFont (box));
    label.setColour (juce::Label::textColourId, text);
}

void ScrapeLookAndFeel::drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float minPos, float maxPos,
                                        juce::Slider::SliderStyle style, juce::Slider& s)
{
    SCRAPE_THEME (*th)
    if (style != juce::Slider::LinearBar)
        return LookAndFeel_V4::drawLinearSlider (g, x, y, w, h, pos, minPos, maxPos, style, s);

    const auto col = TH.role (s.getProperties().getWithDefault ("accent", ShooterColours::accent.toString()).toString());
    auto r = juce::Rectangle<int> (x, y, w, h).toFloat();
    g.setColour (knobTrack);
    g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
    g.setColour (col.withAlpha (s.isMouseOverOrDragging() ? 1.0f : 0.85f));
    if ((bool) s.getProperties().getWithDefault ("bipolar", false))
    {
        // Von der Mitte aus fuellen, Mittelstrich als 0-Marke
        const float c = r.getCentreX();
        auto fill = juce::Rectangle<float>::leftTopRightBottom (juce::jmin (c, pos), r.getY(), juce::jmax (c, pos), r.getBottom());
        if (fill.getWidth() > 0.5f)
            g.fillRoundedRectangle (fill, 2.0f);
        g.setColour (text.withAlpha (0.6f));
        g.fillRect (c - 0.5f, r.getY() - 2.0f, 1.0f, r.getHeight() + 4.0f);
        g.setColour (text);
        g.fillRoundedRectangle (juce::Rectangle<float> (3.0f, r.getHeight() + 4.0f).withCentre ({ pos, r.getCentreY() }), 1.5f);
        return;
    }
    auto fill = r.withRight (juce::jmax (r.getX() + r.getHeight(), pos));
    g.fillRoundedRectangle (fill, r.getHeight() * 0.5f);
}
