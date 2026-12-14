#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <array>
#include <functional>

#include "../DSP/SnipSnipEngine.h"

namespace snipsnip
{

//==============================================================================
/** A compact horizontal radio strip. */
class SegmentedControl : public juce::Component
{
public:
    explicit SegmentedControl (const juce::StringArray& itemsToUse);

    void setSelected (int index, bool sendChange);
    int getSelected() const noexcept { return selected; }

    void setItemEnabled (int index, bool shouldBeEnabled);

    std::function<void (int)> onChange;

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;

private:
    juce::StringArray items;
    std::vector<bool> enabled;
    int selected = 0;
    int hovered = -1;
    int cellWidth (int i) const;
};

//==============================================================================
/** Toggle pill with a small LED dot. */
class PillButton : public juce::Button
{
public:
    explicit PillButton (const juce::String& buttonText);

    void paintButton (juce::Graphics&, bool highlighted, bool down) override;
};

//==============================================================================
/** Labelled knob: name on top, formatted value underneath. */
class Knob : public juce::Component
{
public:
    Knob (const juce::String& nameAndUnit, bool isBipolar);

    void paint (juce::Graphics&) override;
    void resized() override;

    void setFormatter (std::function<juce::String (double)> f);
    void setBigDisplay (bool shouldBeBig);

    juce::Slider slider { juce::Slider::RotaryVerticalDrag, juce::Slider::NoTextBox };

    juce::String caption;

private:
    bool bipolar = false;
    bool bigDisplay = false;
    std::function<juce::String (double)> formatter;
};

//==============================================================================
/** Live input/output envelope scope. Grid is cached; only the waveform redraws. */
class ScopeDisplay : public juce::Component, private juce::Timer
{
public:
    explicit ScopeDisplay (Engine& engineToUse);

    void setThresholdDb (float db) noexcept
    {
        if (std::abs (db - thresholdDb) > 0.001f)
        {
            thresholdDb = db;
            repaint();
        }
    }
    void setCeilingDb (float db) noexcept   { ceilingDb = db; }

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void rebuildGrid();

    Engine& engine;
    juce::Image labelStrip;
    float thresholdDb = -6.0f;
    float ceilingDb = -6.0f;
    int lastWritePosition = -1;
    std::array<ScopeFeed::Column, ScopeFeed::kColumns> columns {};
};

//==============================================================================
/** Peak / true-peak / gain reduction / latency readout row. */
class StatsBar : public juce::Component, private juce::Timer
{
public:
    StatsBar (Engine& engineToUse, juce::AudioProcessorValueTreeState& stateToUse);

    void paint (juce::Graphics&) override;

private:
    void timerCallback() override;

    Engine& engine;
    juce::AudioProcessorValueTreeState& state;
    MeterValues m;
    bool clipFlash = false;
    int clipHold = 0;
};

//==============================================================================
/** Integrated / short-term / momentary loudness with a streaming target. */
class LoudnessPanel : public juce::Component, private juce::Timer
{
public:
    LoudnessPanel (Engine& engineToUse, juce::AudioProcessorValueTreeState& stateToUse);

    std::function<void()> onTargetChanged;

    static juce::String targetName (int index);
    static float targetLufs (int index);

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    void timerCallback() override;

    Engine& engine;
    juce::AudioProcessorValueTreeState& state;
    MeterValues m;
    juce::Rectangle<int> targetArea;
};

} // namespace snipsnip
