#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace snipsnip
{

/** Dark mastering-console look: flat panels, thin arcs, one citron accent. */
class SnipLookAndFeel : public juce::LookAndFeel_V4
{
public:
    SnipLookAndFeel();

    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float sliderPos,
                           float rotStartAngle, float rotEndAngle, juce::Slider&) override;

    void drawComboBox (juce::Graphics&, int width, int height, bool isButtonDown,
                       int buttonX, int buttonY, int buttonW, int buttonH,
                       juce::ComboBox&) override;

    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;

    void drawPopupMenuBackground (juce::Graphics&, int width, int height) override;

    juce::Font getPopupMenuFont() override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;

    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&,
                               bool highlighted, bool down) override;

    void drawButtonText (juce::Graphics&, juce::TextButton&, bool, bool) override;
};

} // namespace snipsnip
