#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <atomic>

// Multi-mic cab loader.
//
// Six IR slots: five "close" captures on one speaker (Center, Cap Edge 1,
// Cap Edge 2, Cone, Cone Edge) ordered from the middle of the dust cap out to
// the cone edge, plus one Room/Rear capture.
//
//   Mic A pos / Mic B pos : continuous position along the 5 close captures
//                           (adjacent IRs are crossfaded)
//   Blend                 : mix between Mic A and Mic B
//   Distance              : how much of the Room/Rear capture is mixed in
class MicBlendCabProcessor : public juce::AudioProcessor
{
public:
    static constexpr int numSlots = 6;      // 5 close + 1 room
    static constexpr int roomSlot = 5;

    MicBlendCabProcessor();
    ~MicBlendCabProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Mic Blend Cab"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.5; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // Message thread only.
    void loadSlot (int slot, const juce::File& file);
    juce::String getSlotPath (int slot) const;
    static const char* slotName (int slot);

    juce::AudioProcessorValueTreeState apvts;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    std::array<juce::dsp::Convolution, numSlots> convs;
    std::array<std::atomic<bool>, numSlots> loaded;
    std::array<float, numSlots> prevGain {};
    float prevOutGain = 1.0f;

    juce::AudioBuffer<float> slotBuf, mixBuf;
    juce::dsp::StateVariableTPTFilter<float> highPass, lowPass;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MicBlendCabProcessor)
};
