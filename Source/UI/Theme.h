#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace snipsnip::theme
{

// Flowstate Core house tokens — Brand/tokens.css, direction "Petrol Room".
// Field: near-black. Signature: petrol cyan. Acid belongs to the mark only.
// Signal red is reserved for clipping.
inline const juce::Colour bg           { 0xff05090a };   // ink
inline const juce::Colour bgRadial     { 0xff071112 };   // ink-2
inline const juce::Colour panel        { 0xff0a1416 };   // panel
inline const juce::Colour panelRaised  { 0xff0e1d1f };   // panel-2
inline const juce::Colour edge         { 0xff1b2b2d };   // line
inline const juce::Colour edgeSoft     { 0xff14262a };   // hairlines inside panels
inline const juce::Colour edgeStrong   { 0xff24403f };   // line-strong
inline const juce::Colour text         { 0xffe6efec };   // bone
inline const juce::Colour dim          { 0xff8aa0a1 };   // muted
inline const juce::Colour dimmer       { 0xff6b8485 };   // dim
inline const juce::Colour accent       { 0xff58c3be };   // petrol cyan
inline const juce::Colour accentHi     { 0xff8fddd7 };
inline const juce::Colour accentDeep   { 0xff2e7a78 };
inline const juce::Colour mark         { 0xffbef23c };   // acid — the house mark only
inline const juce::Colour hot          { 0xffd2604f };   // signal — clipping
inline const juce::Colour ok           { 0xff8fddd7 };   // on target (accent-hi)
inline const juce::Colour copper       { 0xffd18b4c };   // kit slot, not used in the UI

/** UI sans: Archivo is the house face; system sans is the sanctioned fallback. */
inline juce::Font ui (float height, bool bold = false, float tracking = 0.0f)
{
    auto f = juce::Font (juce::FontOptions (juce::Font::getDefaultSansSerifFontName(), height,
                                            bold ? juce::Font::bold : juce::Font::plain));
    if (tracking > 0.0f)
        f = f.withExtraKerningFactor (tracking);
    return f;
}

/** Numbers and readouts. */
inline juce::Font mono (float height, bool bold = false)
{
    return juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), height,
                                          bold ? juce::Font::bold : juce::Font::plain));
}

inline void drawTracked (juce::Graphics& g, const juce::String& s, juce::Rectangle<int> area,
                         juce::Justification just, float tracking = 0.16f)
{
    g.setFont (ui ((float) juce::jmax (8, area.getHeight()), true, tracking));
    g.drawText (s, area, just, false);
}

} // namespace snipsnip::theme
