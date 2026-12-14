#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "PluginProcessor.h"
#include "UI/LookAndFeel.h"
#include "UI/Widgets.h"
#include "UI/Theme.h"

//==============================================================================
class SnipSnipAudioProcessorEditor : public juce::AudioProcessorEditor,
                                    private juce::Timer
{
public:
    explicit SnipSnipAudioProcessorEditor (SnipSnipAudioProcessor&);
    ~SnipSnipAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void buildBackground();
    void refreshModeState();

    // Design-space layout (1040 x 700), scaled uniformly to the window.
    struct LayoutRects
    {
        juce::Rectangle<int> wordmark, mode, presetPrev, presetBox, presetNext;
        juce::Rectangle<int> scopeHeader, scopeBody, stats;
        juce::Rectangle<int> rightPanel;
        juce::Rectangle<int> threshold, shape, output, release, envelope, mix, link;
        juce::Rectangle<int> lufs;
        juce::Rectangle<int> osLabel, osControl, latencyText;
        juce::Rectangle<int> ditherLabel, ditherControl;
        juce::Rectangle<int> pillDelta, pillSafe, pillAuto, pillDc;
        juce::Rectangle<int> divider;
    };

    static LayoutRects makeDesignLayout();

    SnipSnipAudioProcessor& processor;
    snipsnip::SnipLookAndFeel lookAndFeel;

    // top bar
    snipsnip::SegmentedControl modeControl { juce::StringArray { "CLIP", "LIMIT", "HYBRID" } };
    juce::ComboBox presetBox;
    juce::TextButton prevButton { "<" }, nextButton { ">" };

    // knobs
    snipsnip::Knob thresholdKnob { "THRESHOLD", false };
    snipsnip::Knob shapeKnob     { "SHAPE", false };
    snipsnip::Knob outputKnob    { "OUTPUT", true };
    snipsnip::Knob releaseKnob   { "RELEASE", false };
    snipsnip::Knob envelopeKnob  { "ENVELOPE", false };
    snipsnip::Knob mixKnob       { "MIX", false };
    snipsnip::Knob linkKnob      { "LINK", false };

    // displays
    snipsnip::ScopeDisplay scope;
    snipsnip::StatsBar stats;
    snipsnip::LoudnessPanel loudness;

    // bottom row
    snipsnip::SegmentedControl osControl { juce::StringArray { "1x", "2x", "4x", "8x", "16x", "32x", "64x", "128x" } };
    snipsnip::SegmentedControl ditherControl { juce::StringArray { "OFF", "16", "24" } };
    snipsnip::PillButton deltaButton { "DELTA" };
    snipsnip::PillButton safeButton  { "SAFECLIP" };
    snipsnip::PillButton autoButton  { "AUTO GAIN" };
    snipsnip::PillButton dcButton    { "DC FILTER" };

    // attachments
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> thresholdAtt, shapeAtt, outputAtt,
                                                                          releaseAtt, envelopeAtt, mixAtt, linkAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> deltaAtt, safeAtt, autoAtt, dcAtt;
    std::unique_ptr<juce::ParameterAttachment> modeAtt, osAtt, ditherAtt;

    juce::Image background;
    LayoutRects L;
    int lastMode = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SnipSnipAudioProcessorEditor)
};
