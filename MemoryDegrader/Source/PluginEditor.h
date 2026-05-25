#pragma once

#include <JuceHeader.h>
#include "PluginProcessor.h"

#include <array>
#include <vector>

class MemoryDegraderAudioProcessorEditor : public juce::AudioProcessorEditor
{
public:
    explicit MemoryDegraderAudioProcessorEditor (MemoryDegraderAudioProcessor&);
    ~MemoryDegraderAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;

private:
    class MemoryDegraderLookAndFeel;

    void configureKnob (juce::Slider& knob, bool isPrimary);
    void configureLabel (juce::Label& label, const juce::String& text);
    void updateActiveKnob (juce::Slider* slider, bool isDragging);
    int getKnobIndex (juce::Slider* slider) const;
    void mouseEnter (const juce::MouseEvent& event) override;
    void mouseExit (const juce::MouseEvent& event) override;
    void mouseMove (const juce::MouseEvent& event) override;

    MemoryDegraderAudioProcessor& audioProcessor;
    std::unique_ptr<MemoryDegraderLookAndFeel> lookAndFeel;

    std::array<juce::Slider, 6> knobs;
    std::array<juce::Label, 6> labels;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>> attachments;
    juce::Slider* activeKnob = nullptr;
    bool activeKnobIsDragging = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MemoryDegraderAudioProcessorEditor)
};
