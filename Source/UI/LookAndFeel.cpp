#include "LookAndFeel.h"
#include "Theme.h"

namespace snipsnip
{

SnipLookAndFeel::SnipLookAndFeel()
{
    setColour (juce::ComboBox::backgroundColourId, theme::panelRaised);
    setColour (juce::ComboBox::textColourId, theme::text);
    setColour (juce::ComboBox::outlineColourId, theme::edge);
    setColour (juce::ComboBox::arrowColourId, theme::dim);
    setColour (juce::PopupMenu::backgroundColourId, theme::panelRaised);
    setColour (juce::PopupMenu::textColourId, theme::text);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, theme::accent);
    setColour (juce::PopupMenu::highlightedTextColourId, theme::bg);
    setColour (juce::TextButton::buttonColourId, theme::panel);
    setColour (juce::TextButton::textColourOnId, theme::text);
    setColour (juce::TextButton::textColourOffId, theme::dim);
}

void SnipLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h,
                                        float sliderPos, float startAngle, float endAngle,
                                        juce::Slider& s)
{
    auto bounds = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (2.0f);
    const float size = juce::jmin (bounds.getWidth(), bounds.getHeight());
    if (size < 18.0f) return;

    const float radius = size * 0.5f - 4.0f;
    const auto centre = bounds.getCentre();
    const bool bipolar = (bool) s.getProperties().getWithDefault ("bipolar", false);
    const bool active = s.isMouseOverOrDragging() || s.isMouseButtonDown();

    const float angle = startAngle + (endAngle - startAngle) * juce::jlimit (0.0f, 1.0f, sliderPos);

    // ---- background arc
    {
        juce::Path track;
        track.addCentredArc (centre.x, centre.y, radius, radius, 0.0f,
                             startAngle, endAngle, true);
        g.setColour (theme::edgeSoft.brighter (0.35f));
        g.strokePath (track, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved,
                                                   juce::PathStrokeType::rounded));
    }

    // ---- value arc
    const float zeroAngle = bipolar ? (startAngle + endAngle) * 0.5f : startAngle;

    if (std::abs (angle - zeroAngle) > 0.004f)
    {
        juce::Path arc;
        arc.addCentredArc (centre.x, centre.y, radius, radius, 0.0f,
                           juce::jmin (zeroAngle, angle), juce::jmax (zeroAngle, angle), true);

        g.setColour (theme::accent.withAlpha (active ? 0.20f : 0.13f));
        g.strokePath (arc, juce::PathStrokeType (8.0f, juce::PathStrokeType::curved,
                                                 juce::PathStrokeType::rounded));

        g.setColour (theme::accent);
        g.strokePath (arc, juce::PathStrokeType (2.2f, juce::PathStrokeType::curved,
                                                 juce::PathStrokeType::rounded));
    }

    // ---- knob body
    const float bodyR = radius * 0.70f;
    const auto body = juce::Rectangle<float> (bodyR * 2.0f, bodyR * 2.0f).withCentre (centre);

    {
        juce::ColourGradient grad (juce::Colour (0xff2a2f37), centre.x, centre.y - bodyR,
                                   juce::Colour (0xff101317), centre.x, centre.y + bodyR, false);
        grad.addColour (0.62, juce::Colour (0xff191d22));
        g.setGradientFill (grad);
        g.fillEllipse (body);
    }

    g.setColour (juce::Colour (0xff343a43).withAlpha (0.9f));
    g.drawEllipse (body.reduced (0.5f), 1.0f);

    // inner rim highlight
    juce::Path rim;
    rim.addCentredArc (centre.x, centre.y, bodyR * 0.82f, bodyR * 0.82f, 0.0f,
                       juce::MathConstants<float>::pi, juce::MathConstants<float>::twoPi, true);
    g.setColour (juce::Colours::white.withAlpha (0.06f));
    g.strokePath (rim, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved,
                                             juce::PathStrokeType::butt));

    // ---- pointer
    const auto p1 = centre.getPointOnCircumference (bodyR * 0.30f, angle);
    const auto p2 = centre.getPointOnCircumference (bodyR * 0.92f, angle);

    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.drawLine (p1.x + 0.9f, p1.y + 0.9f, p2.x + 0.9f, p2.y + 0.9f, 3.0f);

    g.setColour (theme::text);
    g.drawLine (p1.x, p1.y, p2.x, p2.y, 2.4f);

    // centre dimple
    g.setColour (juce::Colour (0xff0a0c0f));
    g.fillEllipse (juce::Rectangle<float> (3.2f, 3.2f).withCentre (centre));
}

void SnipLookAndFeel::drawComboBox (juce::Graphics& g, int width, int height, bool isButtonDown,
                                    int, int, int, int, juce::ComboBox&)
{
    auto b = juce::Rectangle<float> (0.0f, 0.0f, (float) width, (float) height).reduced (0.5f);

    g.setColour (isButtonDown ? theme::panelRaised.brighter (0.12f) : theme::panelRaised);
    g.fillRoundedRectangle (b, 6.0f);

    g.setColour (isButtonDown ? theme::accent.withAlpha (0.55f) : theme::edge);
    g.drawRoundedRectangle (b, 6.0f, 1.0f);

    auto arrow = b.removeFromRight (26.0f);
    const auto c = arrow.getCentre();

    juce::Path p;
    p.startNewSubPath (c.x - 4.0f, c.y - 1.8f);
    p.lineTo (c.x, c.y + 2.2f);
    p.lineTo (c.x + 4.0f, c.y - 1.8f);

    g.setColour (theme::dim);
    g.strokePath (p, juce::PathStrokeType (1.5f, juce::PathStrokeType::curved,
                                           juce::PathStrokeType::rounded));
}

void SnipLookAndFeel::positionComboBoxText (juce::ComboBox& box, juce::Label& label)
{
    label.setBounds (12, 0, box.getWidth() - 34, box.getHeight());
    label.setFont (theme::ui (11.5f, true, 0.06f));
    label.setJustificationType (juce::Justification::centredLeft);
    label.setColour (juce::Label::textColourId, theme::text);
}

void SnipLookAndFeel::drawPopupMenuBackground (juce::Graphics& g, int width, int height)
{
    g.fillAll (theme::panelRaised);
    g.setColour (theme::edge);
    g.drawRect (0, 0, width, height, 1);
}

juce::Font SnipLookAndFeel::getPopupMenuFont()
{
    return theme::ui (13.0f);
}

juce::Font SnipLookAndFeel::getComboBoxFont (juce::ComboBox&)
{
    return theme::ui (11.5f, true, 0.06f);
}

void SnipLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b,
                                            const juce::Colour&, bool highlighted, bool down)
{
    auto bounds = b.getLocalBounds().toFloat().reduced (0.5f);
    const bool on = b.getToggleState();

    juce::Colour fill = on ? theme::accent : theme::panel;
    if (down && ! on) fill = theme::panelRaised.brighter (0.1f);
    else if (highlighted && ! on) fill = theme::panelRaised;

    g.setColour (fill);
    g.fillRoundedRectangle (bounds, 5.0f);

    g.setColour (on ? theme::accent : theme::edge);
    g.drawRoundedRectangle (bounds, 5.0f, 1.0f);
}

void SnipLookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool)
{
    const bool on = b.getToggleState();
    g.setFont (theme::ui (10.0f, true, 0.12f));
    g.setColour (on ? theme::bg : theme::dim);
    g.drawText (b.getButtonText(), b.getLocalBounds(), juce::Justification::centred, false);
}

} // namespace snipsnip
