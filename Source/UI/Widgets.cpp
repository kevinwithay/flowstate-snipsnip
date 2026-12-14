#include "Widgets.h"
#include "Theme.h"
#include "LookAndFeel.h"

namespace snipsnip
{

namespace
{
    juce::String dbText (float db, int decimals = 1, bool alwaysSign = true)
    {
        if (db <= -60.0f)
            return juce::String::fromUTF8 ("\xe2\x80\x94");

        const juce::String s (db, decimals);
        return (alwaysSign && db > 0.0f) ? "+" + s : s;
    }

    void drawLabel (juce::Graphics& g, const juce::String& s, juce::Rectangle<int> area,
                    float height, juce::Colour colour, juce::Justification just,
                    float tracking = 0.14f)
    {
        g.setFont (theme::ui (height, true, tracking));
        g.setColour (colour);
        g.drawText (s, area, just, false);
    }

    const char* const kLufsTargets[] = {
        "SPOTIFY   -14", "APPLE   -16", "YOUTUBE   -14",
        "CLUB   -8", "CD   -9", "BROADCAST   -23"
    };
    const float kLufsValues[] = { -14.0f, -16.0f, -14.0f, -8.0f, -9.0f, -23.0f };
    constexpr int kNumLufsTargets = 6;
}

//==============================================================================
SegmentedControl::SegmentedControl (const juce::StringArray& itemsToUse)
    : items (itemsToUse)
{
    enabled.assign ((size_t) items.size(), true);
    setRepaintsOnMouseActivity (false);
}

void SegmentedControl::setSelected (int index, bool sendChange)
{
    index = juce::jlimit (0, items.size() - 1, index);
    if (index == selected) return;

    selected = index;
    repaint();

    if (sendChange && onChange != nullptr)
        onChange (selected);
}

void SegmentedControl::setItemEnabled (int index, bool shouldBeEnabled)
{
    if (juce::isPositiveAndBelow (index, (int) enabled.size()))
    {
        enabled[(size_t) index] = shouldBeEnabled;
        repaint();
    }
}

int SegmentedControl::cellWidth (int index) const
{
    const int n = juce::jmax (1, items.size());
    const int w = getWidth();
    return (index == n - 1) ? (w - (w / n) * (n - 1)) : (w / n);
}

void SegmentedControl::paint (juce::Graphics& g)
{
    auto full = getLocalBounds().toFloat().reduced (0.5f);

    g.setColour (theme::panel);
    g.fillRoundedRectangle (full, 6.0f);
    g.setColour (theme::edge);
    g.drawRoundedRectangle (full, 6.0f, 1.0f);

    int x = 0;
    for (int i = 0; i < items.size(); ++i)
    {
        const int cw = cellWidth (i);
        auto cell = juce::Rectangle<int> (x, 0, cw, getHeight()).reduced (3, 3);
        const bool on = (i == selected);

        if (on)
        {
            g.setColour (theme::accent);
            g.fillRoundedRectangle (cell.toFloat(), 4.0f);
        }
        else if (i == hovered && enabled[(size_t) i])
        {
            g.setColour (juce::Colours::white.withAlpha (0.035f));
            g.fillRoundedRectangle (cell.toFloat(), 4.0f);
        }

        const auto col = on ? theme::bg
                            : (enabled[(size_t) i] ? theme::dim : theme::dimmer);

        g.setColour (col);
        g.setFont (theme::ui (10.0f, true, 0.08f));
        g.drawText (items[i], cell, juce::Justification::centred, false);

        x += cw;
    }
}

void SegmentedControl::mouseDown (const juce::MouseEvent& e)
{
    int x = 0;
    for (int i = 0; i < items.size(); ++i)
    {
        const int cw = cellWidth (i);
        if (e.x >= x && e.x < x + cw)
        {
            if (enabled[(size_t) i])
                setSelected (i, true);
            return;
        }
        x += cw;
    }
}

void SegmentedControl::mouseMove (const juce::MouseEvent& e)
{
    int x = 0;
    int found = -1;
    for (int i = 0; i < items.size(); ++i)
    {
        const int cw = cellWidth (i);
        if (e.x >= x && e.x < x + cw) { found = i; break; }
        x += cw;
    }

    if (found != hovered)
    {
        hovered = found;
        repaint();
    }
}

void SegmentedControl::mouseExit (const juce::MouseEvent&)
{
    if (hovered != -1) { hovered = -1; repaint(); }
}

//==============================================================================
PillButton::PillButton (const juce::String& buttonText) : juce::Button (buttonText)
{
    setClickingTogglesState (true);
}

void PillButton::paintButton (juce::Graphics& g, bool highlighted, bool down)
{
    auto b = getLocalBounds().toFloat().reduced (0.5f);
    const bool on = getToggleState();

    juce::Colour fill = on ? theme::accent
                           : (down ? theme::panelRaised.brighter (0.14f)
                                   : (highlighted ? theme::panelRaised : theme::panel));

    g.setColour (fill);
    g.fillRoundedRectangle (b, 5.0f);

    g.setColour (on ? theme::accent : theme::edge);
    g.drawRoundedRectangle (b, 5.0f, 1.0f);

    auto dot = juce::Rectangle<float> (4.0f, 4.0f)
                   .withCentre ({ b.getX() + 11.0f, b.getCentreY() });

    g.setColour (on ? theme::bg : theme::dimmer);
    g.fillEllipse (dot);

    g.setColour (on ? theme::bg : (highlighted ? theme::text : theme::dim));
    g.setFont (theme::ui (9.5f, true, 0.10f));
    g.drawText (getButtonText(), getLocalBounds().withTrimmedLeft (18),
                juce::Justification::centredLeft, false);
}

//==============================================================================
Knob::Knob (const juce::String& nameAndUnit, bool isBipolar)
    : caption (nameAndUnit), bipolar (isBipolar)
{
    slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.2f,
                                juce::MathConstants<float>::pi * 2.8f, true);
    slider.getProperties().set ("bipolar", isBipolar);
    slider.setRepaintsOnMouseActivity (true);

    addAndMakeVisible (slider);

    slider.onValueChange = [this] { repaint(); };
}

void Knob::setFormatter (std::function<juce::String (double)> f)
{
    formatter = std::move (f);
    repaint();
}

void Knob::setBigDisplay (bool shouldBeBig)
{
    bigDisplay = shouldBeBig;
    resized();
    repaint();
}

void Knob::resized()
{
    auto area = getLocalBounds();
    area.removeFromTop (bigDisplay ? 20 : 16);
    area.removeFromBottom (bigDisplay ? 26 : 18);

    const int size = juce::jmin (area.getWidth(), area.getHeight());
    slider.setBounds (area.withSizeKeepingCentre (size, size));
}

void Knob::paint (juce::Graphics& g)
{
    auto area = getLocalBounds();
    auto nameArea = area.removeFromTop (bigDisplay ? 20 : 16);
    auto valueArea = area.removeFromBottom (bigDisplay ? 26 : 18);

    drawLabel (g, caption, nameArea, bigDisplay ? 10.5f : 9.5f, theme::dim,
               juce::Justification::centred, 0.18f);

    const auto valueText = formatter != nullptr
                             ? formatter (slider.getValue())
                             : juce::String (slider.getValue(), 1);

    g.setFont (theme::mono (bigDisplay ? 20.0f : 12.0f, true));
    g.setColour (bigDisplay ? theme::accent : theme::text);
    g.drawText (valueText, valueArea, juce::Justification::centred, false);
}

//==============================================================================
ScopeDisplay::ScopeDisplay (Engine& engineToUse) : engine (engineToUse)
{
    setInterceptsMouseClicks (false, false);
    setOpaque (true);
    startTimerHz (30);
}

void ScopeDisplay::resized()
{
    rebuildGrid();
}

void ScopeDisplay::timerCallback()
{
    // Nothing new in the history buffer (transport stopped): don't burn a frame.
    const int writePos = engine.getScope().getWritePosition();
    if (writePos == lastWritePosition)
        return;

    lastWritePosition = writePos;
    repaint();
}

void ScopeDisplay::rebuildGrid()
{
    // Only the dB labels are cached - they are static text, and blitting this narrow
    // strip costs a fraction of compositing a full-panel background image per frame.
    const int w = juce::jmax (1, getWidth());
    const int h = juce::jmax (1, getHeight());
    const int stripW = 46;

    labelStrip = juce::Image (juce::Image::ARGB, stripW, h, true);
    juce::Graphics g (labelStrip);

    const auto plot = juce::Rectangle<float> (14.0f, 14.0f, (float) w - 28.0f, (float) h - 28.0f);
    const float centreY = plot.getCentreY();
    const float halfH = plot.getHeight() * 0.5f;

    const float levels[] = { 1.0f, 0.5f, 0.25f, 0.125f };
    const char* labels[] = { "0", "-6", "-12", "-18" };

    g.setFont (theme::mono (8.5f));

    for (int i = 0; i < 4; ++i)
    {
        const float y = centreY - levels[i] * halfH;
        g.setColour (theme::dimmer);
        g.drawText (labels[i], 16, (int) y - 11, stripW - 18, 10,
                    juce::Justification::centredRight, false);
    }
}

void ScopeDisplay::paint (juce::Graphics& g)
{
    if (labelStrip.isNull() || labelStrip.getHeight() != getHeight())
        rebuildGrid();

    const int cw = getWidth();
    const int chh = getHeight();

    g.setColour (theme::panel);
    g.fillRect (0, 0, cw, chh);

    const auto plot = juce::Rectangle<float> (14.0f, 14.0f,
                                              (float) cw - 28.0f,
                                              (float) chh - 28.0f);
    if (plot.getWidth() < 20.0f || plot.getHeight() < 20.0f)
        return;

    const float centreY = plot.getCentreY();
    const float halfH = plot.getHeight() * 0.5f;

    auto toY = [centreY, halfH] (float v)
    {
        return centreY - juce::jlimit (-1.0f, 1.0f, v) * halfH;
    };

    // ---- grid
    for (float level : { 1.0f, 0.5f, 0.25f, 0.125f, 0.0f })
    {
        const int y = juce::roundToInt (centreY - level * halfH);
        g.setColour (level == 0.0f ? theme::edge : theme::edgeSoft);
        g.drawHorizontalLine (y, plot.getX(), plot.getRight());
    }

    g.drawImageAt (labelStrip, 0, 0);

    // ---- the zone above the ceiling: everything up here gets cut
    const float thrLin = std::pow (10.0f, thresholdDb / 20.0f);
    const float topY = centreY - juce::jmin (1.0f, thrLin) * halfH;
    const float bottomY = centreY + juce::jmin (1.0f, thrLin) * halfH;

    if (topY > plot.getY() + 2.0f)
    {
        g.setColour (juce::Colours::black.withAlpha (0.26f));
        g.fillRect (juce::Rectangle<float> (plot.getX(), plot.getY(),
                                            plot.getWidth(), topY - plot.getY()));
        g.fillRect (juce::Rectangle<float> (plot.getX(), bottomY,
                                            plot.getWidth(), plot.getBottom() - bottomY));
    }

    const int count = engine.getScope().snapshot (columns.data(), (int) columns.size());

    if (count >= 2)
    {
        const int plotW = (int) plot.getWidth();

        std::vector<float> inMax ((size_t) plotW), inMin ((size_t) plotW);
        std::vector<float> outMax ((size_t) plotW), outMin ((size_t) plotW);

        const int totalSlots = ScopeFeed::kColumns;
        const int firstSlot = totalSlots - count;

        for (int x = 0; x < plotW; ++x)
        {
            const int s0 = (int) ((double) x * totalSlots / plotW) - firstSlot;
            const int s1 = (int) ((double) (x + 1) * totalSlots / plotW) - firstSlot;

            float iHi = -2.0f, iLo = 2.0f, oHi = -2.0f, oLo = 2.0f;

            for (int s = juce::jmax (0, s0); s < juce::jmin (count, juce::jmax (s1, s0 + 1)); ++s)
            {
                const auto& c = columns[(size_t) s];
                iHi = juce::jmax (iHi, c.inHi);
                iLo = juce::jmin (iLo, c.inLo);
                oHi = juce::jmax (oHi, c.outHi);
                oLo = juce::jmin (oLo, c.outLo);
            }

            if (iLo > iHi) { iLo = iHi = 0.0f; }
            if (oLo > oHi) { oLo = oHi = 0.0f; }

            inMax[(size_t) x] = iHi;
            inMin[(size_t) x] = iLo;
            outMax[(size_t) x] = oHi;
            outMin[(size_t) x] = oLo;
        }

        auto buildEnvelope = [&] (const std::vector<float>& hi, const std::vector<float>& lo)
        {
            juce::Path path;
            path.startNewSubPath (plot.getX(), toY (hi[0]));
            for (int x = 1; x < plotW; ++x)
                path.lineTo (plot.getX() + (float) x, toY (hi[(size_t) x]));
            for (int x = plotW - 1; x >= 0; --x)
                path.lineTo (plot.getX() + (float) x, toY (lo[(size_t) x]));
            path.closeSubPath();
            return path;
        };

        // Pixel-snapped min/max columns. Snapping matters: fractional rect edges
        // force CoreGraphics through its antialiasing path, which is ~10x slower.
        const int plotXi = juce::roundToInt (plot.getX());

        constexpr int colStep = 2;

        auto fillColumns = [&] (const std::vector<float>& hi, const std::vector<float>& lo)
        {
            for (int x = 0; x < plotW; x += colStep)
            {
                const int x2 = juce::jmin (plotW - 1, x + colStep - 1);
                const int y1 = juce::roundToInt (toY (juce::jmax (hi[(size_t) x], hi[(size_t) x2])));
                const int y2 = juce::roundToInt (toY (juce::jmin (lo[(size_t) x], lo[(size_t) x2])));
                g.fillRect (plotXi + x, y1, colStep, juce::jmax (1, y2 - y1));
            }
        };

        g.setColour (juce::Colours::white.withAlpha (0.09f));
        fillColumns (inMax, inMin);

        g.setColour (theme::accent.withAlpha (0.30f));
        fillColumns (outMax, outMin);

        // clipped edges, marked hot
        {
            g.setColour (theme::hot);

            auto drawRuns = [&] (bool isTop)
            {
                int runStart = -1;

                for (int x = 0; x <= plotW; ++x)
                {
                    const bool on = x < plotW
                        && (isTop ? outMax[(size_t) x] >= thrLin * 0.985f
                                  : outMin[(size_t) x] <= -thrLin * 0.985f);

                    if (on && runStart < 0)
                        runStart = x;

                    if (! on && runStart >= 0)
                    {
                        const float x0 = plot.getX() + (float) runStart;
                        const float x1 = plot.getX() + (float) x;
                        const float y = isTop ? topY : bottomY - 2.2f;
                        g.fillRect (juce::Rectangle<float> (x0, y, x1 - x0, 2.2f));
                        runStart = -1;
                    }
                }
            };

            drawRuns (true);
            drawRuns (false);
        }
    }

    // ---- ceiling line + label
    {
        g.setColour (theme::accent.withAlpha (0.55f));
        g.drawHorizontalLine (juce::roundToInt (topY), plot.getX(), plot.getRight());
        g.drawHorizontalLine (juce::roundToInt (bottomY), plot.getX(), plot.getRight());

        g.setFont (theme::mono (8.5f));
        g.setColour (theme::accent.withAlpha (0.85f));
        g.drawText (juce::String (thresholdDb, 1) + " dB",
                    (int) plot.getRight() - 56, (int) topY - 12, 54, 10,
                    juce::Justification::centredRight, false);
    }
}

//==============================================================================
StatsBar::StatsBar (Engine& engineToUse, juce::AudioProcessorValueTreeState& stateToUse)
    : engine (engineToUse), state (stateToUse)
{
    setInterceptsMouseClicks (false, false);
    m = engine.getMeters();
    startTimerHz (20);
}

void StatsBar::timerCallback()
{
    m = engine.getMeters();

    if (m.clipping)
        clipHold = 10;          // 20 Hz timer -> 500 ms flash
    else if (clipHold > 0)
        --clipHold;

    clipFlash = clipHold > 0;
    repaint();
}

void StatsBar::paint (juce::Graphics& g)
{
    auto area = getLocalBounds();
    auto ledArea = area.removeFromRight (54);

    const int colW = area.getWidth() / 5;

    const struct { const char* label; juce::String value; juce::Colour colour; } items[] = {
        { "INPUT",     dbText (m.inPeakDb),                     theme::dim  },
        { "OUTPUT",    dbText (m.outPeakDb),                    theme::text },
        { "TRUE PEAK", dbText (m.truePeakDb),                   m.truePeakDb > -0.3f ? theme::hot : theme::dim },
        { "REDUCTION", juce::String (m.grDb, 1) + " dB",        m.grDb > 0.2f ? theme::accent : theme::dim },
        { "LATENCY",   juce::String (m.latencyMs, 1) + " ms",   theme::dimmer }
    };

    for (int i = 0; i < 5; ++i)
    {
        auto cell = area.withX (area.getX() + i * colW).withWidth (colW);

        drawLabel (g, items[i].label, cell.removeFromTop (11), 8.0f, theme::dimmer,
                   juce::Justification::centredLeft, 0.16f);

        g.setFont (theme::mono (11.5f, true));
        g.setColour (items[i].colour);
        g.drawText (items[i].value, cell.removeFromTop (15),
                    juce::Justification::centredLeft, false);
    }

    // clip indicator
    auto dot = ledArea.withSizeKeepingCentre (8, 8).toFloat();
    g.setColour (clipFlash ? theme::hot : theme::hot.withAlpha (0.16f));
    g.fillEllipse (dot);

    if (clipFlash)
    {
        g.setColour (theme::hot.withAlpha (0.35f));
        g.fillEllipse (dot.expanded (4.0f));
    }

    drawLabel (g, "CLIP", ledArea.withTrimmedRight (14), 8.0f, theme::dimmer,
               juce::Justification::centredRight, 0.16f);
}

//==============================================================================
LoudnessPanel::LoudnessPanel (Engine& engineToUse, juce::AudioProcessorValueTreeState& stateToUse)
    : engine (engineToUse), state (stateToUse)
{
    m = engine.getMeters();
    startTimerHz (10);
}

juce::String LoudnessPanel::targetName (int index)
{
    return juce::String (kLufsTargets[juce::jlimit (0, kNumLufsTargets - 1, index)]);
}

float LoudnessPanel::targetLufs (int index)
{
    return kLufsValues[juce::jlimit (0, kNumLufsTargets - 1, index)];
}

void LoudnessPanel::timerCallback()
{
    m = engine.getMeters();
    repaint();
}

void LoudnessPanel::paint (juce::Graphics& g)
{
    const int targetIndex = (int) state.state.getProperty ("lufsTarget", 0);
    const float target = targetLufs (targetIndex);

    auto area = getLocalBounds();

    auto topRow = area.removeFromTop (14);
    targetArea = topRow.removeFromRight (122);

    drawLabel (g, "LOUDNESS", topRow, 8.5f, theme::dimmer,
               juce::Justification::centredLeft, 0.20f);

    g.setFont (theme::ui (8.5f, true, 0.10f));
    g.setColour (theme::accent.withAlpha (0.75f));
    g.drawText (juce::String::fromUTF8 ("\xe2\x96\xbe ") + targetName (targetIndex),
                targetArea, juce::Justification::centredRight, false);

    auto barArea = juce::Rectangle<int> (area.getX(), area.getY() + 56, area.getWidth(), 8);
    auto content = area.withHeight (52);

    auto bigArea = content.removeFromLeft (96);
    auto smallArea = content.removeFromRight (118);

    // ---- integrated
    const bool hasSignal = m.lufsI > -60.0f;
    const float delta = m.lufsI - target;
    const juce::Colour bigCol = ! hasSignal ? theme::dimmer
                                            : (std::abs (delta) < 0.6f ? theme::ok
                                                                       : (m.lufsI > target + 2.0f ? theme::hot : theme::text));

    g.setFont (theme::mono (31.0f, true));
    g.setColour (bigCol);
    g.drawText (hasSignal ? juce::String (m.lufsI, 1) : juce::String::fromUTF8 ("\xe2\x80\x94"),
                bigArea.removeFromTop (40), juce::Justification::centredLeft, false);

    drawLabel (g, "LUFS  I", bigArea.removeFromTop (12), 8.0f,
               theme::dimmer, juce::Justification::centredLeft, 0.16f);

    // ---- short / momentary
    auto drawSmall = [&] (const char* label, float value, int y)
    {
        auto row = juce::Rectangle<int> (smallArea.getX(), y, smallArea.getWidth(), 16);
        drawLabel (g, label, row, 8.0f, theme::dimmer, juce::Justification::centredLeft, 0.16f);
        g.setFont (theme::mono (12.0f, true));
        g.setColour (value > -60.0f ? theme::text : theme::dimmer);
        g.drawText (value > -60.0f ? juce::String (value, 1) : juce::String::fromUTF8 ("\xe2\x80\x94"),
                    row.withTrimmedLeft (52), juce::Justification::centredLeft, false);
    };

    drawSmall ("SHORT", m.lufsS, content.getY() + 4);
    drawSmall ("MOMENT", m.lufsM, content.getY() + 24);

    // ---- scale
    {
        const float lo = -32.0f, hi = -4.0f;
        auto toX = [&] (float v)
        {
            return (float) barArea.getX() + juce::jmap (juce::jlimit (lo, hi, v), lo, hi,
                                                        0.0f, (float) barArea.getWidth());
        };

        g.setColour (theme::edgeSoft);
        g.fillRoundedRectangle (barArea.toFloat(), 2.0f);

        if (m.lufsS > -60.0f)
        {
            const float x0 = (float) barArea.getX();
            const float x1 = toX (m.lufsS);
            const float xt = toX (target);

            // cool while under target, copper once it approaches, red only over it
            const float cyanEnd = juce::jmin (x1, xt);

            g.setColour (theme::accent.withAlpha (0.85f));
            g.fillRoundedRectangle (juce::Rectangle<float> (x0, (float) barArea.getY(),
                                                            juce::jmax (0.0f, cyanEnd - x0),
                                                            (float) barArea.getHeight()), 2.0f);

            if (x1 > xt)
            {
                // copper = running hot past the streaming target; red stays for clipping
                g.setColour (theme::copper.withAlpha (0.9f));
                g.fillRoundedRectangle (juce::Rectangle<float> (xt, (float) barArea.getY(),
                                                                x1 - xt,
                                                                (float) barArea.getHeight()), 2.0f);
            }
        }

        const float tx = toX (target);
        g.setColour (theme::text.withAlpha (0.85f));
        g.fillRect (juce::Rectangle<float> (tx - 0.75f, (float) barArea.getY() - 1.5f, 1.5f,
                                            (float) barArea.getHeight() + 3.0f));

        for (int t : { -14, -16, -8, -9, -23 })
        {
            const float x = toX ((float) t);
            g.setColour (theme::dimmer);
            g.fillRect (juce::Rectangle<float> (x, (float) barArea.getBottom(), 0.75f, 1.5f));
        }
    }
}

void LoudnessPanel::mouseDown (const juce::MouseEvent& e)
{
    if (! targetArea.contains (e.getPosition())) return;

    const int current = (int) state.state.getProperty ("lufsTarget", 0);

    juce::PopupMenu menu;
    for (int i = 0; i < kNumLufsTargets; ++i)
        menu.addItem (i + 1, juce::String (kLufsTargets[i]), true, i == current);

    menu.showMenuAsync (juce::PopupMenu::Options()
                            .withTargetScreenArea (localAreaToGlobal (targetArea)),
                        [this] (int result)
                        {
                            if (result > 0)
                            {
                                state.state.setProperty ("lufsTarget", result - 1, nullptr);
                                repaint();
                                if (onTargetChanged != nullptr) onTargetChanged();
                            }
                        });
}

} // namespace snipsnip
