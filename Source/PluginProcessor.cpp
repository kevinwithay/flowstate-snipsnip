#include "PluginProcessor.h"
#include "PluginEditor.h"

//==============================================================================
const char* const SnipSnipAudioProcessor::kPresetParamIds[kNumParamsInPreset] = {
    "mode", "threshold", "shape", "output", "release", "envelope",
    "mix", "link", "os", "delta", "safe", "autogain", "dc", "dither"
};

const SnipSnipAudioProcessor::Preset SnipSnipAudioProcessor::kPresets[kNumPresets] = {
    //  mode thr   shape  out   rel   env   mix  link  os  delta safe auto dc  dith
    { "INIT",                { 0,  -6.0f, 25.0f,  0.0f, 120.0f, 50.0f, 100.0f, 100.0f, 2, 0, 1, 0, 1, 0 } },
    { "MASTER CLEAN",        { 0,  -3.0f,  8.0f,  0.0f, 120.0f, 50.0f, 100.0f, 100.0f, 4, 0, 1, 0, 1, 0 } },
    { "MASTER LOUD",         { 0,  -8.0f, 30.0f,  2.0f, 120.0f, 50.0f, 100.0f, 100.0f, 4, 0, 1, 0, 1, 0 } },
    { "WARM GLUE",           { 0,  -4.0f, 55.0f,  0.5f, 120.0f, 50.0f, 100.0f, 100.0f, 4, 0, 1, 0, 1, 0 } },
    { "RADIO 2000",          { 0, -10.0f, 70.0f,  2.5f, 120.0f, 50.0f, 100.0f, 100.0f, 4, 0, 1, 0, 1, 0 } },
    { "DRUM CRUSH",          { 0, -14.0f,  4.0f,  0.0f,  90.0f, 50.0f, 100.0f, 100.0f, 2, 0, 1, 0, 1, 0 } },
    { "VOCAL SNIP",          { 0,  -7.0f, 40.0f,  1.0f, 120.0f, 50.0f, 100.0f, 100.0f, 4, 0, 1, 0, 1, 0 } },
    { "BASS TIGHT",          { 0, -12.0f, 35.0f,  0.0f, 100.0f, 50.0f, 100.0f, 100.0f, 4, 0, 1, 0, 1, 0 } },
    { "TRANSPARENT LIMIT",   { 1,  -1.5f, 20.0f,  0.0f, 250.0f, 50.0f, 100.0f, 100.0f, 4, 0, 1, 0, 1, 0 } },
    { "LOUD LIMIT",          { 1,  -4.0f, 20.0f,  2.0f, 120.0f, 50.0f, 100.0f, 100.0f, 4, 0, 1, 0, 1, 0 } },
    { "HYBRID PUNCH",        { 2,  -5.0f, 30.0f,  1.5f, 150.0f, 55.0f, 100.0f, 100.0f, 4, 0, 1, 0, 1, 0 } },
    { "HYBRID CLEAN",        { 2,  -2.0f, 12.0f,  0.0f, 300.0f, 70.0f, 100.0f, 100.0f, 4, 0, 1, 0, 1, 0 } },
    { "SAFE STREAM",         { 0,  -1.0f, 10.0f, -0.5f, 120.0f, 50.0f, 100.0f, 100.0f, 5, 0, 1, 1, 1, 0 } },
    { "DELTA CHECK",         { 0,  -6.0f, 25.0f,  0.0f, 120.0f, 50.0f, 100.0f, 100.0f, 2, 1, 1, 0, 1, 0 } }
};

//==============================================================================
juce::AudioProcessorValueTreeState::ParameterLayout SnipSnipAudioProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    params.push_back (std::make_unique<juce::AudioParameterChoice> (
        "mode", "Mode", juce::StringArray { "CLIP", "LIMIT", "HYBRID" }, 0));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        "threshold", "Threshold",
        juce::NormalisableRange<float> (-36.0f, 0.0f, 0.01f), -6.0f,
        juce::AudioParameterFloatAttributes().withLabel ("dB")));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        "shape", "Shape",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 25.0f,
        juce::AudioParameterFloatAttributes().withLabel ("%")));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        "output", "Output",
        juce::NormalisableRange<float> (-18.0f, 18.0f, 0.01f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel ("dB")));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        "release", "Release",
        juce::NormalisableRange<float> (5.0f, 1000.0f, 0.5f, 0.4f), 120.0f,
        juce::AudioParameterFloatAttributes().withLabel ("ms")));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        "envelope", "Envelope",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 50.0f,
        juce::AudioParameterFloatAttributes().withLabel ("%")));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        "mix", "Mix",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 100.0f,
        juce::AudioParameterFloatAttributes().withLabel ("%")));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        "link", "Link",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 100.0f,
        juce::AudioParameterFloatAttributes().withLabel ("%")));

    params.push_back (std::make_unique<juce::AudioParameterChoice> (
        "os", "Oversampling", juce::StringArray { "1x", "2x", "4x", "8x", "16x", "32x", "64x", "128x" }, 2));

    params.push_back (std::make_unique<juce::AudioParameterBool> ("delta", "Delta", false));
    params.push_back (std::make_unique<juce::AudioParameterBool> ("safe", "SafeClip", true));
    params.push_back (std::make_unique<juce::AudioParameterBool> ("autogain", "Auto Gain", false));
    params.push_back (std::make_unique<juce::AudioParameterBool> ("dc", "DC Filter", true));

    params.push_back (std::make_unique<juce::AudioParameterChoice> (
        "dither", "Dither", juce::StringArray { "OFF", "16 BIT", "24 BIT" }, 0));

    return { params.begin(), params.end() };
}

//==============================================================================
SnipSnipAudioProcessor::SnipSnipAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "SNIPSNIP", createParameterLayout())
{
    cacheParameterPointers();
    setCurrentPresetName ("INIT");
}

void SnipSnipAudioProcessor::cacheParameterPointers()
{
    modeParam      = dynamic_cast<juce::AudioParameterChoice*> (apvts.getParameter ("mode"));
    thresholdParam = dynamic_cast<juce::AudioParameterFloat*>  (apvts.getParameter ("threshold"));
    shapeParam     = dynamic_cast<juce::AudioParameterFloat*>  (apvts.getParameter ("shape"));
    outputParam    = dynamic_cast<juce::AudioParameterFloat*>  (apvts.getParameter ("output"));
    releaseParam   = dynamic_cast<juce::AudioParameterFloat*>  (apvts.getParameter ("release"));
    envelopeParam  = dynamic_cast<juce::AudioParameterFloat*>  (apvts.getParameter ("envelope"));
    mixParam       = dynamic_cast<juce::AudioParameterFloat*>  (apvts.getParameter ("mix"));
    linkParam      = dynamic_cast<juce::AudioParameterFloat*>  (apvts.getParameter ("link"));
    osParam        = dynamic_cast<juce::AudioParameterChoice*> (apvts.getParameter ("os"));
    deltaParam     = dynamic_cast<juce::AudioParameterBool*>   (apvts.getParameter ("delta"));
    safeParam      = dynamic_cast<juce::AudioParameterBool*>   (apvts.getParameter ("safe"));
    autoGainParam  = dynamic_cast<juce::AudioParameterBool*>   (apvts.getParameter ("autogain"));
    dcParam        = dynamic_cast<juce::AudioParameterBool*>   (apvts.getParameter ("dc"));
    ditherParam    = dynamic_cast<juce::AudioParameterChoice*> (apvts.getParameter ("dither"));
}

//==============================================================================
void SnipSnipAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    const int channels = juce::jmax (1, getTotalNumOutputChannels());
    engine.prepare (sampleRate, juce::jmax (32, samplesPerBlock), channels);

    lastReportedLatency = (int) engine.getLatencySamples();
    setLatencySamples (lastReportedLatency);
}

bool SnipSnipAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& mainOut = layouts.getMainOutputChannelSet();
    if (mainOut != juce::AudioChannelSet::mono() && mainOut != juce::AudioChannelSet::stereo())
        return false;

    const auto& mainIn = layouts.getMainInputChannelSet();
    return mainIn == mainOut || mainIn == juce::AudioChannelSet::disabled();
}

void SnipSnipAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    juce::ignoreUnused (midi);

    const int numIn = getTotalNumInputChannels();
    const int numOut = getTotalNumOutputChannels();

    for (int c = numIn; c < numOut; ++c)
        buffer.clear (c, 0, buffer.getNumSamples());

    snipsnip::Settings s;
    s.mode        = modeParam != nullptr ? modeParam->getIndex() : 0;
    s.thresholdDb = thresholdParam != nullptr ? thresholdParam->get() : -6.0f;
    s.shapePct    = shapeParam != nullptr ? shapeParam->get() : 25.0f;
    s.outputDb    = outputParam != nullptr ? outputParam->get() : 0.0f;
    s.releaseMs   = releaseParam != nullptr ? releaseParam->get() : 120.0f;
    s.envelopePct = envelopeParam != nullptr ? envelopeParam->get() : 50.0f;
    s.mixPct      = mixParam != nullptr ? mixParam->get() : 100.0f;
    s.linkPct     = linkParam != nullptr ? linkParam->get() : 100.0f;
    s.osIndex     = osParam != nullptr ? osParam->getIndex() : 2;
    s.delta       = deltaParam != nullptr && deltaParam->get();
    s.safeClip    = safeParam == nullptr || safeParam->get();
    s.autoGain    = autoGainParam != nullptr && autoGainParam->get();
    s.dcFilter    = dcParam == nullptr || dcParam->get();
    s.ditherBits  = 0;

    // dither choice -> bit depth
    if (ditherParam != nullptr)
    {
        const int idx = ditherParam->getIndex();
        s.ditherBits = idx == 0 ? 0 : (idx == 1 ? 16 : 24);
    }

    engine.process (buffer, numOut, s);

    const int latency = (int) engine.getLatencySamples();
    if (latency != lastReportedLatency)
    {
        lastReportedLatency = latency;
        setLatencySamples (latency);
    }
}

//==============================================================================
int SnipSnipAudioProcessor::getNumPrograms() { return kNumPresets; }

int SnipSnipAudioProcessor::getCurrentProgram()
{
    return juce::jlimit (0, kNumPresets - 1, currentProgram);
}

void SnipSnipAudioProcessor::setCurrentProgram (int index)
{
    applyPreset (index);
}

const juce::String SnipSnipAudioProcessor::getProgramName (int index)
{
    if (! juce::isPositiveAndBelow (index, kNumPresets)) return {};
    return kPresets[index].name;
}

int SnipSnipAudioProcessor::getNumPresets() const { return kNumPresets; }

juce::String SnipSnipAudioProcessor::getPresetName (int index) const
{
    if (! juce::isPositiveAndBelow (index, kNumPresets)) return {};
    return kPresets[index].name;
}

void SnipSnipAudioProcessor::applyPreset (int index)
{
    if (! juce::isPositiveAndBelow (index, kNumPresets)) return;

    const auto& preset = kPresets[index];

    for (int i = 0; i < kNumParamsInPreset; ++i)
    {
        if (auto* param = apvts.getParameter (kPresetParamIds[i]))
        {
            const float actual = preset.values[(size_t) i];
            param->setValueNotifyingHost (param->convertTo0to1 (actual));
        }
    }

    currentProgram = index;
    setCurrentPresetName (preset.name);
}

juce::String SnipSnipAudioProcessor::getCurrentPresetName() const
{
    return apvts.state.getProperty ("presetName", "INIT").toString();
}

void SnipSnipAudioProcessor::setCurrentPresetName (const juce::String& name)
{
    apvts.state.setProperty ("presetName", name, nullptr);
}

int SnipSnipAudioProcessor::findPresetIndex (const juce::String& name) const
{
    for (int i = 0; i < kNumPresets; ++i)
        if (name == kPresets[i].name)
            return i;

    return -1;
}

//==============================================================================
void SnipSnipAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("presetName", getCurrentPresetName(), nullptr);

    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void SnipSnipAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
    {
        if (xml->hasTagName (apvts.state.getType()))
        {
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
            currentProgram = juce::jmax (0, findPresetIndex (getCurrentPresetName()));
        }
    }
}

//==============================================================================
juce::AudioProcessorEditor* SnipSnipAudioProcessor::createEditor()
{
    return new SnipSnipAudioProcessorEditor (*this);
}

//==============================================================================
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new SnipSnipAudioProcessor();
}
