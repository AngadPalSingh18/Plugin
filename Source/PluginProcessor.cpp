#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
    // Linear crossfade between the two neighbouring close captures.
    // Linear (not equal-power) because captures of the same speaker are highly
    // correlated; equal-power would bump the level mid-way between two IRs.
    void addPositionWeights (float pos, float scale, std::array<float, MicBlendCabProcessor::numSlots>& w)
    {
        pos = juce::jlimit (0.0f, 4.0f, pos);
        const int i = juce::jmin (3, (int) pos);
        const float f = pos - (float) i;
        w[(size_t) i]     += scale * (1.0f - f);
        w[(size_t) i + 1] += scale * f;
    }
}

const char* MicBlendCabProcessor::slotName (int slot)
{
    static const char* names[numSlots] = { "Center", "Cap Edge 1", "Cap Edge 2",
                                           "Cone", "Cone Edge", "Room / Rear" };
    return names[juce::jlimit (0, numSlots - 1, slot)];
}

juce::AudioProcessorValueTreeState::ParameterLayout MicBlendCabProcessor::createLayout()
{
    using Range = juce::NormalisableRange<float>;
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    auto add = [&layout] (const char* id, const char* name, Range range, float def)
    {
        layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { id, 1 }, name, range, def));
    };

    add ("posA",     "Mic A Position", Range (0.0f, 4.0f, 0.001f), 0.0f);   // Center
    add ("posB",     "Mic B Position", Range (0.0f, 4.0f, 0.001f), 2.0f);   // Cap Edge 2
    add ("blend",    "Blend",          Range (0.0f, 1.0f, 0.001f), 0.5f);
    add ("distance", "Distance",       Range (0.0f, 1.0f, 0.001f), 0.0f);
    add ("hpf",      "Low Cut",        Range (20.0f, 500.0f, 0.0f, 0.4f), 60.0f);
    add ("lpf",      "High Cut",       Range (2000.0f, 20000.0f, 0.0f, 0.4f), 12000.0f);
    add ("out",      "Output",         Range (-24.0f, 12.0f, 0.1f), 0.0f);

    return layout;
}

MicBlendCabProcessor::MicBlendCabProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    for (auto& l : loaded)
        l.store (false);
}

bool MicBlendCabProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return out == layouts.getMainInputChannelSet();
}

void MicBlendCabProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    const auto channels = (juce::uint32) juce::jmax (1, getTotalNumOutputChannels());
    juce::dsp::ProcessSpec spec { sampleRate, (juce::uint32) samplesPerBlock, channels };

    for (auto& c : convs)
        c.prepare (spec);

    highPass.prepare (spec);
    lowPass.prepare (spec);
    highPass.setType (juce::dsp::StateVariableTPTFilterType::highpass);
    lowPass.setType  (juce::dsp::StateVariableTPTFilterType::lowpass);

    slotBuf.setSize ((int) channels, samplesPerBlock);
    mixBuf.setSize  ((int) channels, samplesPerBlock);

    prevGain.fill (0.0f);
    prevOutGain = juce::Decibels::decibelsToGain ((float) *apvts.getRawParameterValue ("out"));
}

void MicBlendCabProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int n   = buffer.getNumSamples();
    const int chs = buffer.getNumChannels();

    for (int c = getTotalNumInputChannels(); c < getTotalNumOutputChannels(); ++c)
        buffer.clear (c, 0, n);

    const float posA     = *apvts.getRawParameterValue ("posA");
    const float posB     = *apvts.getRawParameterValue ("posB");
    const float blend    = *apvts.getRawParameterValue ("blend");
    const float distance = *apvts.getRawParameterValue ("distance");
    const float hpf      = *apvts.getRawParameterValue ("hpf");
    const float lpf      = *apvts.getRawParameterValue ("lpf");
    const float outGain  = juce::Decibels::decibelsToGain ((float) *apvts.getRawParameterValue ("out"));

    // Target weight per IR slot.
    std::array<float, numSlots> target {};
    addPositionWeights (posA, 1.0f - blend, target);
    addPositionWeights (posB, blend, target);

    const float closeScale = 1.0f - 0.35f * distance;   // pull the close mics back as the room comes up
    for (int i = 0; i < roomSlot; ++i)
        target[(size_t) i] *= closeScale;
    target[roomSlot] = distance;

    bool anyLoaded = false;
    for (int i = 0; i < numSlots; ++i)
    {
        if (loaded[(size_t) i].load())
            anyLoaded = true;
        else
            target[(size_t) i] = 0.0f;
    }

    if (! anyLoaded)
        return;     // nothing loaded yet: pass the input through untouched

    slotBuf.setSize (chs, n, false, false, true);
    mixBuf.setSize  (chs, n, false, false, true);
    mixBuf.clear();

    for (int s = 0; s < numSlots; ++s)
    {
        const float g0 = prevGain[(size_t) s];
        const float g1 = target[(size_t) s];

        // Skip IRs that are silent now and were silent last block (saves CPU).
        if (g0 == 0.0f && g1 == 0.0f)
            continue;

        for (int c = 0; c < chs; ++c)
            slotBuf.copyFrom (c, 0, buffer, c, 0, n);

        juce::dsp::AudioBlock<float> block (slotBuf);
        juce::dsp::ProcessContextReplacing<float> ctx (block);
        convs[(size_t) s].process (ctx);

        for (int c = 0; c < chs; ++c)
            mixBuf.addFromWithRamp (c, 0, slotBuf.getReadPointer (c), n, g0, g1);

        prevGain[(size_t) s] = g1;
    }

    for (int c = 0; c < chs; ++c)
        buffer.copyFrom (c, 0, mixBuf, c, 0, n);

    highPass.setCutoffFrequency (hpf);
    lowPass.setCutoffFrequency (lpf);

    juce::dsp::AudioBlock<float> outBlock (buffer);
    juce::dsp::ProcessContextReplacing<float> outCtx (outBlock);
    highPass.process (outCtx);
    lowPass.process (outCtx);

    buffer.applyGainRamp (0, n, prevOutGain, outGain);
    prevOutGain = outGain;
}

void MicBlendCabProcessor::loadSlot (int slot, const juce::File& file)
{
    if (slot < 0 || slot >= numSlots)
        return;

    if (! file.existsAsFile())
    {
        loaded[(size_t) slot].store (false);
        apvts.state.setProperty ("ir" + juce::String (slot), juce::String(), nullptr);
        return;
    }

    // Cab IRs are mono: load as mono, applied to every channel.
    // Not normalised, so captures keep their relative levels.
    convs[(size_t) slot].loadImpulseResponse (file,
                                              juce::dsp::Convolution::Stereo::no,
                                              juce::dsp::Convolution::Trim::no,
                                              0,
                                              juce::dsp::Convolution::Normalise::no);

    loaded[(size_t) slot].store (true);
    apvts.state.setProperty ("ir" + juce::String (slot), file.getFullPathName(), nullptr);
}

juce::String MicBlendCabProcessor::getSlotPath (int slot) const
{
    return apvts.state.getProperty ("ir" + juce::String (slot)).toString();
}

void MicBlendCabProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void MicBlendCabProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
    {
        if (xml->hasTagName (apvts.state.getType()))
        {
            apvts.replaceState (juce::ValueTree::fromXml (*xml));

            for (int i = 0; i < numSlots; ++i)
            {
                const auto path = getSlotPath (i);
                if (path.isNotEmpty())
                    loadSlot (i, juce::File (path));
            }
        }
    }
}

juce::AudioProcessorEditor* MicBlendCabProcessor::createEditor()
{
    return new MicBlendCabEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new MicBlendCabProcessor();
}
