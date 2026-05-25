#include "PluginProcessor.h"
#include "PluginEditor.h"

#include <cmath>

namespace
{
constexpr auto amountId = "amount";
constexpr auto driftId  = "drift";
constexpr auto blurId   = "blur";
constexpr auto ghostId  = "ghost";
constexpr auto wearId   = "wear";
constexpr auto mixId    = "mix";

struct FactoryPreset
{
    const char* name;
    float amount;
    float drift;
    float blur;
    float ghost;
    float wear;
    float mix;
};

constexpr std::array<FactoryPreset, 5> factoryPresets
{{
    { "Default Drift", 0.65f, 0.00f, 0.00f, 0.00f, 0.00f, 1.00f },
    { "Soft Blur",     0.58f, 0.10f, 0.42f, 0.08f, 0.12f, 0.92f },
    { "Tape Ghost",    0.72f, 0.22f, 0.18f, 0.56f, 0.28f, 0.88f },
    { "Worn Memory",   0.78f, 0.16f, 0.34f, 0.22f, 0.64f, 0.86f },
    { "Broken Dream",  0.92f, 0.38f, 0.48f, 0.66f, 0.58f, 0.80f }
}};

float blend (float dry, float wet, float mix) noexcept
{
    return dry + (wet - dry) * mix;
}

float onePoleCoefficient (double sampleRate, float cutoffHz) noexcept
{
    const auto safeCutoff = juce::jlimit (10.0f, 20000.0f, cutoffHz);
    return 1.0f - std::exp (-juce::MathConstants<float>::twoPi * safeCutoff / static_cast<float> (sampleRate));
}

float softClip (float input, float drive) noexcept
{
    return std::tanh (input * drive) / std::tanh (drive);
}
}

MemoryDegraderAudioProcessor::MemoryDegraderAudioProcessor()
    : AudioProcessor (BusesProperties()
                      .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                      .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      parameters (*this, nullptr, "PARAMETERS", createParameterLayout())
{
    amountParameter = parameters.getRawParameterValue (amountId);
    driftParameter = parameters.getRawParameterValue (driftId);
    blurParameter = parameters.getRawParameterValue (blurId);
    ghostParameter = parameters.getRawParameterValue (ghostId);
    wearParameter = parameters.getRawParameterValue (wearId);
    mixParameter = parameters.getRawParameterValue (mixId);

    applyPreset (currentProgram);
}

MemoryDegraderAudioProcessor::~MemoryDegraderAudioProcessor() = default;

juce::AudioProcessorValueTreeState::ParameterLayout MemoryDegraderAudioProcessor::createParameterLayout()
{
    using Parameter = juce::AudioParameterFloat;

    std::vector<std::unique_ptr<juce::RangedAudioParameter>> layout;
    auto range = juce::NormalisableRange<float> (0.0f, 1.0f, 0.001f);

    layout.push_back (std::make_unique<Parameter> (amountId, "Amount", range, 0.65f));
    layout.push_back (std::make_unique<Parameter> (driftId,  "Drift",  range, 0.0f));
    layout.push_back (std::make_unique<Parameter> (blurId,   "Blur",   range, 0.0f));
    layout.push_back (std::make_unique<Parameter> (ghostId,  "Ghost",  range, 0.0f));
    layout.push_back (std::make_unique<Parameter> (wearId,   "Wear",   range, 0.0f));
    layout.push_back (std::make_unique<Parameter> (mixId,    "Mix",    range, 1.0f));

    return { layout.begin(), layout.end() };
}

const juce::String MemoryDegraderAudioProcessor::getName() const
{
    return JucePlugin_Name;
}

bool MemoryDegraderAudioProcessor::acceptsMidi() const
{
   #if JucePlugin_WantsMidiInput
    return true;
   #else
    return false;
   #endif
}

bool MemoryDegraderAudioProcessor::producesMidi() const
{
   #if JucePlugin_ProducesMidiOutput
    return true;
   #else
    return false;
   #endif
}

bool MemoryDegraderAudioProcessor::isMidiEffect() const
{
   #if JucePlugin_IsMidiEffect
    return true;
   #else
    return false;
   #endif
}

double MemoryDegraderAudioProcessor::getTailLengthSeconds() const
{
    return 0.30;
}

int MemoryDegraderAudioProcessor::getNumPrograms()
{
    return static_cast<int> (factoryPresets.size());
}

int MemoryDegraderAudioProcessor::getCurrentProgram()
{
    return currentProgram;
}

void MemoryDegraderAudioProcessor::setCurrentProgram (int index)
{
    if (index < 0 || index >= getNumPrograms())
        return;

    currentProgram = index;
    applyPreset (index);
}

const juce::String MemoryDegraderAudioProcessor::getProgramName (int index)
{
    if (index < 0 || index >= getNumPrograms())
        return {};

    return factoryPresets[static_cast<size_t> (index)].name;
}

void MemoryDegraderAudioProcessor::changeProgramName (int index, const juce::String& newName)
{
    juce::ignoreUnused (index, newName);
}

void MemoryDegraderAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    juce::ignoreUnused (samplesPerBlock);

    currentSampleRate = sampleRate > 0.0 ? sampleRate : 44100.0;

    const auto channelCount = juce::jmax (maxChannels, juce::jmax (getTotalNumInputChannels(), getTotalNumOutputChannels()));
    const auto historySize = juce::jmax (static_cast<int> (currentSampleRate * 0.02), 2048);
    const auto ghostSize = juce::jmax (static_cast<int> (currentSampleRate * 0.40), 22050);

    historyBuffer.setSize (channelCount, historySize);
    historyBuffer.clear();
    ghostBuffer.setSize (channelCount, ghostSize);
    ghostBuffer.clear();

    historyWritePosition = 0;
    ghostWritePosition = 0;

    for (auto* smoother : { &amountSmoothed, &driftSmoothed, &blurSmoothed, &ghostSmoothed, &wearSmoothed, &mixSmoothed })
        smoother->reset (currentSampleRate, 0.05);

    amountSmoothed.setCurrentAndTargetValue (amountParameter->load());
    driftSmoothed.setCurrentAndTargetValue (driftParameter->load());
    blurSmoothed.setCurrentAndTargetValue (blurParameter->load());
    ghostSmoothed.setCurrentAndTargetValue (ghostParameter->load());
    wearSmoothed.setCurrentAndTargetValue (wearParameter->load());
    mixSmoothed.setCurrentAndTargetValue (mixParameter->load());

    driftStates = {};
    wearToneStates = {};
    wearBodyStates = {};
    wearDetailStates = {};
    wearFastEnvelopeStates = {};
    wearSlowEnvelopeStates = {};
    ghostSourceStates = {};
    ghostToneStates = {};
    ghostEnvelopeStates = {};
}

void MemoryDegraderAudioProcessor::releaseResources()
{
}

#ifndef JucePlugin_PreferredChannelConfigurations
bool MemoryDegraderAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
   #if JucePlugin_IsMidiEffect
    juce::ignoreUnused (layouts);
    return true;
   #else
    const auto mainOut = layouts.getMainOutputChannelSet();

    if (mainOut != juce::AudioChannelSet::mono()
        && mainOut != juce::AudioChannelSet::stereo())
        return false;

   #if ! JucePlugin_IsSynth
    if (mainOut != layouts.getMainInputChannelSet())
        return false;
   #endif

    return true;
   #endif
}
#endif

void MemoryDegraderAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ignoreUnused (midiMessages);
    juce::ScopedNoDenormals noDenormals;

    const auto totalNumInputChannels = getTotalNumInputChannels();
    const auto totalNumOutputChannels = getTotalNumOutputChannels();

    for (auto channel = totalNumInputChannels; channel < totalNumOutputChannels; ++channel)
        buffer.clear (channel, 0, buffer.getNumSamples());

    if (historyBuffer.getNumSamples() == 0 || ghostBuffer.getNumSamples() == 0)
        return;

    amountSmoothed.setTargetValue (amountParameter->load());
    driftSmoothed.setTargetValue (driftParameter->load());
    blurSmoothed.setTargetValue (blurParameter->load());
    ghostSmoothed.setTargetValue (ghostParameter->load());
    wearSmoothed.setTargetValue (wearParameter->load());
    mixSmoothed.setTargetValue (mixParameter->load());

    const auto channelCount = juce::jmin (buffer.getNumChannels(), juce::jmin (historyBuffer.getNumChannels(), ghostBuffer.getNumChannels()));
    const auto historySize = historyBuffer.getNumSamples();
    const auto ghostSize = ghostBuffer.getNumSamples();

    for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
    {
        const auto amountValue = amountSmoothed.getNextValue();
        const auto amountMacro = juce::jlimit (0.0f, 1.35f, amountValue * (0.72f + amountValue * 0.63f));

        const auto driftValue = driftSmoothed.getNextValue();
        const auto blurValue = blurSmoothed.getNextValue();
        const auto ghostValue = ghostSmoothed.getNextValue();
        const auto wearValue = wearSmoothed.getNextValue();

        const auto drift = juce::jlimit (0.0f, 1.0f, driftValue * (0.88f + driftValue * 0.24f)) * amountMacro;
        const auto blur = juce::jlimit (0.0f, 1.0f, blurValue * (0.82f + blurValue * 0.34f)) * amountMacro;
        const auto ghost = juce::jlimit (0.0f, 1.0f, ghostValue * (0.78f + ghostValue * 0.42f)) * amountMacro;
        const auto wear = juce::jlimit (0.0f, 1.0f, wearValue * (0.80f + wearValue * 0.38f)) * amountMacro;
        const auto mix = mixSmoothed.getNextValue();

        for (int channel = 0; channel < channelCount; ++channel)
        {
            const auto index = static_cast<size_t> (channel);
            const auto input = buffer.getSample (channel, sample);

            updateDriftState (channel);

            const auto driftDepthSamples = drift * 10.0f;
            const auto driftDelaySamples = 18.0f + driftStates[index].current * driftDepthSamples;
            const auto drifted = readInterpolatedSample (historyBuffer, channel, historyWritePosition, driftDelaySamples);

            const auto blurTapA = readInterpolatedSample (historyBuffer, channel, historyWritePosition, 13.0f);
            const auto blurTapB = readInterpolatedSample (historyBuffer, channel, historyWritePosition, 29.0f);
            const auto blurTapC = readInterpolatedSample (historyBuffer, channel, historyWritePosition, 61.0f);
            const auto blurred = blurTapA * 0.48f + blurTapB * 0.31f + blurTapC * 0.21f;

            auto unstable = blend (input, drifted, drift * 0.42f);
            unstable = blend (unstable, blurred, blur * 0.64f);

            auto& wearTone = wearToneStates[index];
            auto& wearBody = wearBodyStates[index];
            auto& wearDetail = wearDetailStates[index];
            auto& wearFastEnv = wearFastEnvelopeStates[index];
            auto& wearSlowEnv = wearSlowEnvelopeStates[index];

            wearTone += onePoleCoefficient (currentSampleRate, juce::jmap (wear, 18000.0f, 2200.0f)) * (unstable - wearTone);
            wearBody += onePoleCoefficient (currentSampleRate, juce::jmap (wear, 140.0f, 430.0f)) * (unstable - wearBody);
            wearDetail += onePoleCoefficient (currentSampleRate, juce::jmap (wear, 9500.0f, 1400.0f)) * (unstable - wearDetail);

            const auto magnitude = std::abs (unstable);
            wearFastEnv += onePoleCoefficient (currentSampleRate, 85.0f) * (magnitude - wearFastEnv);
            wearSlowEnv += onePoleCoefficient (currentSampleRate, 7.0f) * (magnitude - wearSlowEnv);

            const auto edge = unstable - wearDetail;
            const auto compression = unstable / (1.0f + wear * wearFastEnv * 2.8f);
            auto worn = blend (compression, wearTone, wear * 0.66f);
            worn -= edge * (wear * 0.42f);
            worn -= wearBody * (0.04f + wear * 0.10f);
            worn = blend (worn, softClip (worn, 1.0f + wear * 1.25f), wear * 0.52f);

            const auto transientReduction = juce::jlimit (0.0f, 1.0f, (wearFastEnv - wearSlowEnv) * (1.9f + wear * 0.8f));
            const auto wornSignal = blend (unstable, worn, juce::jlimit (0.0f, 1.0f, wear * 0.96f + transientReduction * 0.18f));

            auto& ghostSource = ghostSourceStates[index];
            auto& ghostTone = ghostToneStates[index];
            auto& ghostEnv = ghostEnvelopeStates[index];

            ghostEnv += onePoleCoefficient (currentSampleRate, 16.0f) * (std::abs (wornSignal) - ghostEnv);

            const auto ghostDelaySamples = juce::jmap (ghost, 0.10f, 0.26f) * static_cast<float> (currentSampleRate);
            const auto ghostTap = readInterpolatedSample (ghostBuffer, channel, ghostWritePosition, ghostDelaySamples);

            ghostSource += onePoleCoefficient (currentSampleRate, juce::jmap (ghost, 1550.0f, 420.0f)) * (wornSignal - ghostSource);
            ghostTone += onePoleCoefficient (currentSampleRate, juce::jmap (ghost, 920.0f, 240.0f)) * (ghostTap - ghostTone);

            const auto duck = juce::jlimit (0.0f, 1.0f, 1.0f - ghostEnv * (1.7f - ghost * 0.35f));
            const auto afterimage = ghostTone * duck;
            const auto withGhost = wornSignal + afterimage * (ghost * 0.28f);

            const auto ghostFeedback = 0.05f + ghost * 0.12f;
            const auto ghostWrite = ghostSource * (0.20f + ghost * 0.30f) + ghostTone * ghostFeedback;
            ghostBuffer.setSample (channel, ghostWritePosition, juce::jlimit (-1.0f, 1.0f, ghostWrite));

            historyBuffer.setSample (channel, historyWritePosition, input);

            const auto effectDepth = juce::jlimit (0.0f, 1.0f, drift * 0.90f + blur + ghost * 1.02f + wear * 1.04f);
            const auto wetTrim = 1.0f / (1.0f + wear * 0.20f + ghost * 0.11f + blur * 0.09f);
            const auto protectedWet = std::tanh (withGhost * wetTrim * 1.08f) * 0.98f;
            const auto voicedWet = blend (input, protectedWet, juce::jlimit (0.0f, 1.0f, effectDepth * 0.80f));
            buffer.setSample (channel, sample, blend (input, voicedWet, mix));
        }

        if (++historyWritePosition >= historySize)
            historyWritePosition = 0;

        if (++ghostWritePosition >= ghostSize)
            ghostWritePosition = 0;
    }
}

bool MemoryDegraderAudioProcessor::hasEditor() const
{
    return true;
}

juce::AudioProcessorEditor* MemoryDegraderAudioProcessor::createEditor()
{
    return new MemoryDegraderAudioProcessorEditor (*this);
}

void MemoryDegraderAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = parameters.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void MemoryDegraderAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (parameters.state.getType()))
            parameters.replaceState (juce::ValueTree::fromXml (*xml));
}

void MemoryDegraderAudioProcessor::applyPreset (int index)
{
    if (index < 0 || index >= getNumPrograms())
        return;

    const auto& preset = factoryPresets[static_cast<size_t> (index)];

    const auto setParam = [this] (const juce::String& paramId, float value)
    {
        if (auto* parameter = parameters.getParameter (paramId))
            parameter->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, value));
    };

    setParam (amountId, preset.amount);
    setParam (driftId,  preset.drift);
    setParam (blurId,   preset.blur);
    setParam (ghostId,  preset.ghost);
    setParam (wearId,   preset.wear);
    setParam (mixId,    preset.mix);
}

float MemoryDegraderAudioProcessor::readInterpolatedSample (const juce::AudioBuffer<float>& buffer,
                                                            int channel,
                                                            int writePosition,
                                                            float delaySamples)
{
    const auto bufferSize = buffer.getNumSamples();

    if (bufferSize <= 1)
        return 0.0f;

    auto readPosition = static_cast<float> (writePosition) - delaySamples;

    while (readPosition < 0.0f)
        readPosition += static_cast<float> (bufferSize);

    while (readPosition >= static_cast<float> (bufferSize))
        readPosition -= static_cast<float> (bufferSize);

    const auto indexA = static_cast<int> (readPosition);
    const auto indexB = (indexA + 1) % bufferSize;
    const auto fraction = readPosition - static_cast<float> (indexA);
    const auto* channelData = buffer.getReadPointer (channel);

    return juce::jmap (fraction, channelData[indexA], channelData[indexB]);
}

void MemoryDegraderAudioProcessor::updateDriftState (int channel)
{
    auto& state = driftStates[static_cast<size_t> (channel)];

    if (state.samplesUntilTarget <= 0)
    {
        state.samplesUntilTarget = juce::jmax (1, static_cast<int> (juce::jmap (random.nextFloat(),
                                                                                 static_cast<float> (currentSampleRate * 0.35),
                                                                                 static_cast<float> (currentSampleRate * 1.25))));
        state.target = juce::jmap (random.nextFloat(), -0.9f, 0.9f);
        state.step = (state.target - state.current) / static_cast<float> (state.samplesUntilTarget);
    }

    state.current += state.step;
    --state.samplesUntilTarget;
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new MemoryDegraderAudioProcessor();
}
