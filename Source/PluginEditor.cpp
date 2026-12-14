#include "PluginEditor.h"
#include "UI/Branding.h"

namespace
{
    constexpr float kDesignW = 1040.0f;
    constexpr float kDesignH = 700.0f;
}

//==============================================================================
SnipSnipAudioProcessorEditor::SnipSnipAudioProcessorEditor (SnipSnipAudioProcessor& p)
    : juce::AudioProcessorEditor (&p),
      processor (p),
      scope (p.engine),
      stats (p.engine, p.apvts),
      loudness (p.engine, p.apvts)
{
    setLookAndFeel (&lookAndFeel);
    L = makeDesignLayout();

    //---- wordmark area is painted, the rest are child components -------------
    addAndMakeVisible (modeControl);
    addAndMakeVisible (presetBox);
    addAndMakeVisible (prevButton);
    addAndMakeVisible (nextButton);

    addAndMakeVisible (scope);
    addAndMakeVisible (stats);
    addAndMakeVisible (loudness);

    addAndMakeVisible (osControl);
    addAndMakeVisible (ditherControl);
    addAndMakeVisible (deltaButton);
    addAndMakeVisible (safeButton);
    addAndMakeVisible (autoButton);
    addAndMakeVisible (dcButton);

    for (auto* k : { &thresholdKnob, &shapeKnob, &outputKnob, &releaseKnob,
                     &envelopeKnob, &mixKnob, &linkKnob })
        addAndMakeVisible (*k);

    thresholdKnob.setBigDisplay (true);

    //---- formatters ----------------------------------------------------------
    thresholdKnob.setFormatter ([] (double v) { return juce::String (v, 1) + " dB"; });
    shapeKnob.setFormatter     ([] (double v) { return juce::String (juce::roundToInt (v)) + " %"; });
    outputKnob.setFormatter    ([] (double v) { return (v > 0.0 ? "+" : "") + juce::String (v, 1) + " dB"; });
    releaseKnob.setFormatter   ([] (double v) { return juce::String (juce::roundToInt (v)) + " ms"; });
    envelopeKnob.setFormatter  ([] (double v) { return juce::String (juce::roundToInt (v)); });
    mixKnob.setFormatter       ([] (double v) { return juce::String (juce::roundToInt (v)) + " %"; });
    linkKnob.setFormatter      ([] (double v) { return juce::String (juce::roundToInt (v)) + " %"; });

    //---- preset selector -----------------------------------------------------
    for (int i = 0; i < processor.getNumPresets(); ++i)
        presetBox.addItem (processor.getPresetName (i), i + 1);

    presetBox.setSelectedId (1, juce::dontSendNotification);
    presetBox.onChange = [this]
    {
        const int index = presetBox.getSelectedId() - 1;
        if (index >= 0) processor.applyPreset (index);
    };

    prevButton.onClick = [this]
    {
        const int index = juce::jmax (0, presetBox.getSelectedId() - 2);
        processor.applyPreset (index);
        presetBox.setSelectedId (index + 1, juce::dontSendNotification);
    };

    nextButton.onClick = [this]
    {
        const int index = juce::jmin (processor.getNumPresets() - 1, presetBox.getSelectedId());
        processor.applyPreset (index);
        presetBox.setSelectedId (index + 1, juce::dontSendNotification);
    };

    //---- attachments ---------------------------------------------------------
    using SA = juce::AudioProcessorValueTreeState::SliderAttachment;
    using BA = juce::AudioProcessorValueTreeState::ButtonAttachment;

    thresholdAtt = std::make_unique<SA> (processor.apvts, "threshold", thresholdKnob.slider);
    shapeAtt     = std::make_unique<SA> (processor.apvts, "shape",     shapeKnob.slider);
    outputAtt    = std::make_unique<SA> (processor.apvts, "output",    outputKnob.slider);
    releaseAtt   = std::make_unique<SA> (processor.apvts, "release",   releaseKnob.slider);
    envelopeAtt  = std::make_unique<SA> (processor.apvts, "envelope",  envelopeKnob.slider);
    mixAtt       = std::make_unique<SA> (processor.apvts, "mix",       mixKnob.slider);
    linkAtt      = std::make_unique<SA> (processor.apvts, "link",      linkKnob.slider);

    deltaAtt = std::make_unique<BA> (processor.apvts, "delta",    deltaButton);
    safeAtt  = std::make_unique<BA> (processor.apvts, "safe",     safeButton);
    autoAtt  = std::make_unique<BA> (processor.apvts, "autogain", autoButton);
    dcAtt    = std::make_unique<BA> (processor.apvts, "dc",       dcButton);

    // ParameterAttachment converts back to the parameter's own units, so for a
    // choice parameter the value here is already the item index.
    auto* modeParam = processor.apvts.getParameter ("mode");
    modeAtt = std::make_unique<juce::ParameterAttachment> (
        *modeParam,
        [this] (float v) { modeControl.setSelected ((int) std::lround (v), false); refreshModeState(); });
    modeAtt->sendInitialUpdate();

    modeControl.onChange = [this] (int index)
    {
        modeAtt->setValueAsCompleteGesture ((float) index);
        refreshModeState();
    };

    auto* osParam = processor.apvts.getParameter ("os");
    osAtt = std::make_unique<juce::ParameterAttachment> (
        *osParam,
        [this] (float v) { osControl.setSelected ((int) std::lround (v), false); });
    osAtt->sendInitialUpdate();

    osControl.onChange = [this] (int index) { osAtt->setValueAsCompleteGesture ((float) index); };

    auto* ditherParam = processor.apvts.getParameter ("dither");
    ditherAtt = std::make_unique<juce::ParameterAttachment> (
        *ditherParam,
        [this] (float v) { ditherControl.setSelected ((int) std::lround (v), false); });
    ditherAtt->sendInitialUpdate();

    ditherControl.onChange = [this] (int index) { ditherAtt->setValueAsCompleteGesture ((float) index); };

    // double-click returns to default
    thresholdKnob.slider.setDoubleClickReturnValue (true, -6.0);
    shapeKnob.slider.setDoubleClickReturnValue (true, 25.0);
    outputKnob.slider.setDoubleClickReturnValue (true, 0.0);
    releaseKnob.slider.setDoubleClickReturnValue (true, 120.0);
    envelopeKnob.slider.setDoubleClickReturnValue (true, 50.0);
    mixKnob.slider.setDoubleClickReturnValue (true, 100.0);
    linkKnob.slider.setDoubleClickReturnValue (true, 100.0);

    //---- window --------------------------------------------------------------
    setResizable (true, true);
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio ((double) kDesignW / (double) kDesignH);

    setResizeLimits (880, 592, 1560, 1050);
    setSize ((int) kDesignW, (int) kDesignH);

    refreshModeState();

    if (auto* p = processor.apvts.getParameter ("threshold"))
        scope.setThresholdDb (p->convertFrom0to1 (p->getValue()));

    startTimerHz (30);
}

SnipSnipAudioProcessorEditor::~SnipSnipAudioProcessorEditor()
{
    setLookAndFeel (nullptr);
}

//==============================================================================
SnipSnipAudioProcessorEditor::LayoutRects SnipSnipAudioProcessorEditor::makeDesignLayout()
{
    LayoutRects r;

    r.wordmark    = { 24, 14, 240, 44 };
    r.mode        = { 300, 20, 300, 32 };
    r.presetPrev  = { 700, 20, 30, 32 };
    r.presetBox   = { 736, 20, 246, 32 };
    r.presetNext  = { 988, 20, 28, 32 };

    r.scopeHeader = { 24, 84, 688, 40 };
    r.scopeBody   = { 24, 124, 688, 388 };
    r.stats       = { 40, 514, 656, 34 };

    r.rightPanel  = { 728, 84, 288, 476 };
    r.threshold   = { 728, 84, 288, 148 };
    r.shape       = { 728, 240, 144, 100 };
    r.output      = { 872, 240, 144, 100 };
    r.release     = { 728, 344, 144, 100 };
    r.envelope    = { 872, 344, 144, 100 };
    r.mix         = { 728, 448, 144, 100 };
    r.link        = { 872, 448, 144, 100 };

    r.divider     = { 24, 584, 992, 1 };

    r.lufs        = { 24, 596, 372, 88 };
    r.osLabel     = { 412, 596, 300, 12 };
    r.osControl   = { 412, 612, 300, 28 };
    r.latencyText = { 412, 644, 300, 12 };
    r.ditherLabel = { 412, 660, 60, 22 };
    r.ditherControl = { 478, 660, 234, 22 };

    r.pillDelta   = { 728, 596, 140, 32 };
    r.pillSafe    = { 876, 596, 140, 32 };
    r.pillAuto    = { 728, 636, 140, 32 };
    r.pillDc      = { 876, 636, 140, 32 };

    return r;
}

//==============================================================================
void SnipSnipAudioProcessorEditor::resized()
{
    const float sc = (float) getWidth() / kDesignW;

    auto S = [sc] (juce::Rectangle<int> r)
    {
        return juce::Rectangle<int> (juce::roundToInt ((float) r.getX() * sc),
                                     juce::roundToInt ((float) r.getY() * sc),
                                     juce::roundToInt ((float) r.getWidth() * sc),
                                     juce::roundToInt ((float) r.getHeight() * sc));
    };

    buildBackground();

    modeControl.setBounds (S (L.mode));
    prevButton.setBounds (S (L.presetPrev));
    presetBox.setBounds (S (L.presetBox));
    nextButton.setBounds (S (L.presetNext));

    scope.setBounds (S (L.scopeBody));
    stats.setBounds (S (L.stats));
    loudness.setBounds (S (L.lufs));

    osControl.setBounds (S (L.osControl));
    ditherControl.setBounds (S (L.ditherControl));

    deltaButton.setBounds (S (L.pillDelta));
    safeButton.setBounds (S (L.pillSafe));
    autoButton.setBounds (S (L.pillAuto));
    dcButton.setBounds (S (L.pillDc));

    thresholdKnob.setBounds (S (L.threshold));
    shapeKnob.setBounds (S (L.shape));
    outputKnob.setBounds (S (L.output));
    releaseKnob.setBounds (S (L.release));
    envelopeKnob.setBounds (S (L.envelope));
    mixKnob.setBounds (S (L.mix));
    linkKnob.setBounds (S (L.link));
}

//==============================================================================
void SnipSnipAudioProcessorEditor::buildBackground()
{
    const int w = juce::jmax (1, getWidth());
    const int h = juce::jmax (1, getHeight());
    const float sc = (float) w / kDesignW;

    background = juce::Image (juce::Image::ARGB, w, h, true);
    juce::Graphics g (background);

    g.addTransform (juce::AffineTransform::scale (sc));

    // ---- base
    g.setColour (snipsnip::theme::bg);
    g.fillRect (0.0f, 0.0f, kDesignW, kDesignH);

    // subtle central glow
    {
        juce::ColourGradient glow (snipsnip::theme::accent.withAlpha (0.045f), kDesignW * 0.42f, -120.0f,
                                   juce::Colours::transparentBlack, kDesignW * 0.42f, 520.0f, true);
        g.setGradientFill (glow);
        g.fillRect (0.0f, 0.0f, kDesignW, kDesignH);
    }

    // ---- top bar
    g.setColour (snipsnip::theme::edgeSoft);
    g.fillRect (0.0f, 71.0f, kDesignW, 1.0f);

    // wordmark — house mark, product name, house line
    {
        snipsnip::brand::drawMark (g, juce::Rectangle<float> (24.0f, 17.0f, 29.0f, 29.0f),
                                   snipsnip::theme::mark);

        g.setFont (snipsnip::brand::display (21.0f));
        g.setColour (snipsnip::theme::text);
        g.drawText ("SNIPSNIP", 64, 9, 210, 28, juce::Justification::centredLeft, false);

        g.setFont (snipsnip::theme::ui (6.8f, true, 0.30f));
        g.setColour (snipsnip::theme::dimmer);
        g.drawText (juce::String::fromUTF8 ("FLOWSTATE \xe2\x97\x86 CORE"), 65, 36, 210, 10,
                    juce::Justification::centredLeft, false);
    }

    // mode section label
    {
        g.setFont (snipsnip::theme::ui (8.0f, true, 0.24f));
        g.setColour (snipsnip::theme::dimmer);
        g.drawText ("MODE", 300, 6, 120, 12, juce::Justification::centredLeft, false);
        g.drawText ("PRESET", 700, 6, 120, 12, juce::Justification::centredLeft, false);
    }

    // ---- scope panel
    {
        juce::Rectangle<float> panel ((float) L.scopeHeader.getX(), (float) L.scopeHeader.getY(),
                                      (float) L.scopeHeader.getWidth(),
                                      (float) (L.stats.getBottom() + 12 - L.scopeHeader.getY()));

        juce::Path p;
        p.addRoundedRectangle (panel, 10.0f);
        g.setColour (snipsnip::theme::panel);
        g.fillPath (p);
        g.setColour (snipsnip::theme::edgeSoft.brighter (0.25f));
        g.strokePath (p, juce::PathStrokeType (1.0f));

        // header
        g.setFont (snipsnip::theme::ui (8.0f, true, 0.24f));
        g.setColour (snipsnip::theme::dimmer);
        g.drawText ("WAVEFORM", 40, 94, 120, 12, juce::Justification::centredLeft, false);

        // legend
        {
            const float ly = 99.0f;
            g.setColour (juce::Colours::white.withAlpha (0.35f));
            g.fillRect (560.0f, ly, 16.0f, 1.0f);
            g.setFont (snipsnip::theme::ui (8.0f, true, 0.16f));
            g.setColour (snipsnip::theme::dim);
            g.drawText ("IN", 580, 93, 24, 12, juce::Justification::centredLeft, false);

            g.setColour (snipsnip::theme::accent);
            g.fillRect (614.0f, ly, 16.0f, 1.0f);
            g.setColour (snipsnip::theme::dim);
            g.drawText ("OUT", 634, 93, 28, 12, juce::Justification::centredLeft, false);
        }
    }

    // ---- right panel
    {
        juce::Rectangle<float> panel ((float) L.rightPanel.getX(), (float) L.rightPanel.getY(),
                                      (float) L.rightPanel.getWidth(), (float) L.rightPanel.getHeight());
        juce::Path p;
        p.addRoundedRectangle (panel, 10.0f);
        g.setColour (snipsnip::theme::panel.brighter (0.012f));
        g.fillPath (p);
        g.setColour (snipsnip::theme::edgeSoft.brighter (0.22f));
        g.strokePath (p, juce::PathStrokeType (1.0f));
    }

    // ---- divider above the bottom strip
    g.setColour (snipsnip::theme::edgeSoft);
    g.fillRect (L.divider.toFloat());

    // ---- bottom labels
    {
        g.setFont (snipsnip::theme::ui (8.0f, true, 0.22f));
        g.setColour (snipsnip::theme::dimmer);
        g.drawText ("OVERSAMPLING", L.osLabel, juce::Justification::centredLeft, false);
        g.drawText ("DITHER", L.ditherLabel, juce::Justification::centredLeft, false);

        g.setFont (snipsnip::theme::ui (7.0f, true, 0.20f));
        g.setColour (snipsnip::theme::dimmer);
        g.drawText (juce::String::fromUTF8 ("FLOWSTATE CORE  \xc2\xb7  v")
                        + juce::String (JucePlugin_VersionString),
                    826, 681, 190, 10, juce::Justification::centredRight, false);
    }
}

//==============================================================================
void SnipSnipAudioProcessorEditor::paint (juce::Graphics& g)
{
    if (background.isNull())
        buildBackground();

    g.drawImageAt (background, 0, 0);

    const float sc = (float) getWidth() / kDesignW;

    juce::Graphics::ScopedSaveState save (g);
    g.addTransform (juce::AffineTransform::scale (sc));

    const auto m = processor.engine.getMeters();

    g.setFont (snipsnip::theme::mono (8.5f));
    g.setColour (snipsnip::theme::dimmer);
    g.drawText ("LATENCY  " + juce::String (m.latencyMs, 2) + " ms",
                L.latencyText, juce::Justification::centredLeft, false);
}

//==============================================================================
void SnipSnipAudioProcessorEditor::timerCallback()
{
    // scope ceiling follows the parameter
    if (auto* p = processor.apvts.getParameter ("threshold"))
    {
        const float thr = p->convertFrom0to1 (p->getValue());
        auto* outParam = processor.apvts.getParameter ("output");
        const float outGain = outParam->convertFrom0to1 (outParam->getValue());
        scope.setThresholdDb (thr + outGain);
    }

    // keep the preset name in step with host state restores
    const auto name = processor.getCurrentPresetName();
    if (presetBox.getText() != name)
    {
        const int index = processor.findPresetIndex (name);
        if (index >= 0)
            presetBox.setSelectedId (index + 1, juce::dontSendNotification);
    }

    if (modeControl.getSelected() != lastMode)
    {
        lastMode = modeControl.getSelected();
        refreshModeState();
    }
}

void SnipSnipAudioProcessorEditor::refreshModeState()
{
    const int mode = modeControl.getSelected();

    const bool clipActive    = (mode == 0);
    const bool limitActive   = (mode == 1);
    const bool hybridActive  = (mode == 2);

    auto setActive = [] (snipsnip::Knob& k, bool active)
    {
        k.setAlpha (active ? 1.0f : 0.30f);
        k.slider.setEnabled (active);
    };

    setActive (shapeKnob,    ! limitActive);
    setActive (releaseKnob,  ! clipActive);
    setActive (envelopeKnob, hybridActive);

    juce::ignoreUnused (hybridActive);
}
