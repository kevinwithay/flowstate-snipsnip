#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <array>

#include "DSP/SnipSnipEngine.h"

//==============================================================================
class SnipSnipAudioProcessor : public juce::AudioProcessor
{
public:
    SnipSnipAudioProcessor();
    ~SnipSnipAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "SNIPSNIP"; }
    bool acceptsMidi()  const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.2; }

    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    //==========================================================================
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    juce::AudioProcessorValueTreeState apvts;

    snipsnip::Engine engine;

    //==========================================================================
    int getNumPresets() const;
    juce::String getPresetName (int index) const;
    void applyPreset (int index);

    juce::String getCurrentPresetName() const;
    void setCurrentPresetName (const juce::String& name);
    int findPresetIndex (const juce::String& name) const;

    snipsnip::MeterValues getMeterValues() const { return engine.getMeters(); }

private:
    static constexpr int kNumParamsInPreset = 14;

    struct Preset
    {
        const char* name;
        std::array<float, kNumParamsInPreset> values;  // in kPresetParamIds order
    };

    static const char* const kPresetParamIds[kNumParamsInPreset];
    static const Preset kPresets[];
    static constexpr int kNumPresets = 14;

    void cacheParameterPointers();

    juce::AudioParameterChoice* modeParam   = nullptr;
    juce::AudioParameterFloat*  thresholdParam = nullptr;
    juce::AudioParameterFloat*  shapeParam  = nullptr;
    juce::AudioParameterFloat*  outputParam = nullptr;
    juce::AudioParameterFloat*  releaseParam = nullptr;
    juce::AudioParameterFloat*  envelopeParam = nullptr;
    juce::AudioParameterFloat*  mixParam    = nullptr;
    juce::AudioParameterFloat*  linkParam   = nullptr;
    juce::AudioParameterChoice* osParam     = nullptr;
    juce::AudioParameterBool*   deltaParam  = nullptr;
    juce::AudioParameterBool*   safeParam   = nullptr;
    juce::AudioParameterBool*   autoGainParam = nullptr;
    juce::AudioParameterBool*   dcParam     = nullptr;
    juce::AudioParameterChoice* ditherParam = nullptr;

    int currentProgram = 0;
    int lastReportedLatency = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SnipSnipAudioProcessor)
};
