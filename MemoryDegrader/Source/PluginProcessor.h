#pragma once

#include <JuceHeader.h>
#include <array>

class MemoryDegraderAudioProcessor : public juce::AudioProcessor
{
public:
    MemoryDegraderAudioProcessor();
    ~MemoryDegraderAudioProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

#ifndef JucePlugin_PreferredChannelConfigurations
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
#endif

    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override;

    const juce::String getName() const override;

    bool acceptsMidi() const override;
    bool producesMidi() const override;
    bool isMidiEffect() const override;
    double getTailLengthSeconds() const override;

    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int index, const juce::String& newName) override;

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    juce::AudioProcessorValueTreeState parameters;

private:
    void applyPreset (int index);

    struct DriftState
    {
        float current = 0.0f;
        float target = 0.0f;
        float step = 0.0f;
        int samplesUntilTarget = 0;
    };

    static constexpr int maxChannels = 2;

    static float readInterpolatedSample (const juce::AudioBuffer<float>& buffer,
                                         int channel,
                                         int writePosition,
                                         float delaySamples);

    void updateDriftState (int channel);

    double currentSampleRate = 44100.0;
    int historyWritePosition = 0;
    int ghostWritePosition = 0;

    juce::AudioBuffer<float> historyBuffer;
    juce::AudioBuffer<float> ghostBuffer;

    std::array<DriftState, maxChannels> driftStates {};
    std::array<float, maxChannels> wearToneStates {};
    std::array<float, maxChannels> wearBodyStates {};
    std::array<float, maxChannels> wearDetailStates {};
    std::array<float, maxChannels> wearFastEnvelopeStates {};
    std::array<float, maxChannels> wearSlowEnvelopeStates {};
    std::array<float, maxChannels> ghostSourceStates {};
    std::array<float, maxChannels> ghostToneStates {};
    std::array<float, maxChannels> ghostEnvelopeStates {};

    juce::SmoothedValue<float> amountSmoothed;
    juce::SmoothedValue<float> driftSmoothed;
    juce::SmoothedValue<float> blurSmoothed;
    juce::SmoothedValue<float> ghostSmoothed;
    juce::SmoothedValue<float> wearSmoothed;
    juce::SmoothedValue<float> mixSmoothed;

    std::atomic<float>* amountParameter = nullptr;
    std::atomic<float>* driftParameter = nullptr;
    std::atomic<float>* blurParameter = nullptr;
    std::atomic<float>* ghostParameter = nullptr;
    std::atomic<float>* wearParameter = nullptr;
    std::atomic<float>* mixParameter = nullptr;

    int currentProgram = 0;
    juce::Random random;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MemoryDegraderAudioProcessor)
};
