#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace snipsnip::brand
{

/** Archivo Black (embedded, SIL OFL) — the house display face. */
juce::Font display (float height);

/** The Flowstate Core mark: a diamond with a five-bar waveform cut out of it.
    Drawn from the vector geometry in Brand/LOGOS/flowstate-mark-acid.svg, so it
    stays sharp at any size and needs no image asset. */
void drawMark (juce::Graphics& g, juce::Rectangle<float> area, juce::Colour markColour);



} // namespace snipsnip::brand
