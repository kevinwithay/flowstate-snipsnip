#include "Branding.h"
#include "BinaryData.h"

namespace snipsnip::brand
{

juce::Font display (float height)
{
    static juce::Typeface::Ptr archivo = juce::Typeface::createSystemTypefaceFor (
        BinaryData::ArchivoBlackRegular_ttf, (size_t) BinaryData::ArchivoBlackRegular_ttfSize);

    if (archivo != nullptr)
        return juce::Font (juce::FontOptions (archivo)).withHeight (height);

    return juce::Font (juce::FontOptions ("Helvetica Neue", height, juce::Font::bold));
}

void drawMark (juce::Graphics& g, juce::Rectangle<float> area, juce::Colour markColour)
{
    // Geometry is the house SVG's own 1000 x 1000 space.
    const float s = juce::jmin (area.getWidth(), area.getHeight());
    if (s < 2.0f) return;

    const auto box = juce::Rectangle<float> (s, s).withCentre (area.getCentre());

    auto X = [&] (float u) { return box.getX() + u * s / 1000.0f; };
    auto Y = [&] (float v) { return box.getY() + v * s / 1000.0f; };
    auto L = [&] (float u) { return u * s / 1000.0f; };

    juce::Path p;

    // diamond
    p.startNewSubPath (X (500.0f), Y (40.0f));
    p.lineTo (X (960.0f), Y (500.0f));
    p.lineTo (X (500.0f), Y (960.0f));
    p.lineTo (X (40.0f),  Y (500.0f));
    p.closeSubPath();

    // five waveform bars, knocked out as holes
    const struct { float x, h; } bars[] = {
        { 237.80f, 165.60f },
        { 352.80f, 349.60f },
        { 467.80f, 570.40f },
        { 582.80f, 349.60f },
        { 697.80f, 165.60f }
    };

    for (const auto& b : bars)
        p.addRoundedRectangle (X (b.x), Y (500.0f - b.h * 0.5f),
                               L (64.40f), L (b.h), L (32.20f));

    p.setUsingNonZeroWinding (false);

    g.setColour (markColour);
    g.fillPath (p);
}

} // namespace snipsnip::brand
