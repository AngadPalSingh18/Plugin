#pragma once

#include "PluginProcessor.h"
#include <array>

class MicBlendCabEditor : public juce::AudioProcessorEditor
{
public:
    explicit MicBlendCabEditor (MicBlendCabProcessor&);
    ~MicBlendCabEditor() override = default;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    struct Knob
    {
        juce::Slider slider;
        juce::Label label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    };

    void chooseFile (int slot);
    void refreshSlotButtons();

    MicBlendCabProcessor& processor;
    std::array<juce::TextButton, MicBlendCabProcessor::numSlots> slotButtons;
    std::array<Knob, 7> knobs;
    std::unique_ptr<juce::FileChooser> chooser;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MicBlendCabEditor)
};
