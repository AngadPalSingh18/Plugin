#include "PluginEditor.h"

namespace
{
    struct KnobSpec { const char* paramId; const char* text; };

    const KnobSpec knobSpecs[7] = {
        { "posA",     "Mic A Pos" },
        { "posB",     "Mic B Pos" },
        { "blend",    "Blend"     },
        { "distance", "Distance"  },
        { "hpf",      "Low Cut"   },
        { "lpf",      "High Cut"  },
        { "out",      "Output"    },
    };
}

MicBlendCabEditor::MicBlendCabEditor (MicBlendCabProcessor& p)
    : AudioProcessorEditor (&p), processor (p)
{
    for (int i = 0; i < MicBlendCabProcessor::numSlots; ++i)
    {
        auto& b = slotButtons[(size_t) i];
        b.onClick = [this, i] { chooseFile (i); };
        addAndMakeVisible (b);
    }
    refreshSlotButtons();

    for (size_t i = 0; i < knobs.size(); ++i)
    {
        auto& k = knobs[i];
        k.slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        k.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 80, 18);
        k.label.setText (knobSpecs[i].text, juce::dontSendNotification);
        k.label.setJustificationType (juce::Justification::centred);
        k.attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
            processor.apvts, knobSpecs[i].paramId, k.slider);
        addAndMakeVisible (k.slider);
        addAndMakeVisible (k.label);
    }

    setSize (720, 330);
}

void MicBlendCabEditor::refreshSlotButtons()
{
    for (int i = 0; i < MicBlendCabProcessor::numSlots; ++i)
    {
        const auto path = processor.getSlotPath (i);
        const auto name = path.isEmpty() ? juce::String ("(empty)")
                                         : juce::File (path).getFileName();
        slotButtons[(size_t) i].setButtonText (juce::String (MicBlendCabProcessor::slotName (i)) + ": " + name);
    }
}

void MicBlendCabEditor::chooseFile (int slot)
{
    chooser = std::make_unique<juce::FileChooser> (
        juce::String ("Load IR for ") + MicBlendCabProcessor::slotName (slot),
        juce::File(), "*.wav;*.aif;*.aiff;*.flac");

    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [this, slot] (const juce::FileChooser& fc)
                          {
                              const auto result = fc.getResult();
                              if (result.existsAsFile())
                              {
                                  processor.loadSlot (slot, result);
                                  refreshSlotButtons();
                              }
                          });
}

void MicBlendCabEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff1b1d21));
    g.setColour (juce::Colours::white.withAlpha (0.85f));
    g.setFont (juce::FontOptions (18.0f, juce::Font::bold));
    g.drawText ("Mic Blend Cab", getLocalBounds().removeFromTop (34).reduced (12, 0),
                juce::Justification::centredLeft);
}

void MicBlendCabEditor::resized()
{
    auto area = getLocalBounds().reduced (12);
    area.removeFromTop (28);   // title

    // IR slots: 2 rows x 3 columns
    auto slotArea = area.removeFromTop (70);
    const int colW = slotArea.getWidth() / 3;
    for (int i = 0; i < MicBlendCabProcessor::numSlots; ++i)
    {
        const int row = i / 3, col = i % 3;
        slotButtons[(size_t) i].setBounds (slotArea.getX() + col * colW + 3,
                                           slotArea.getY() + row * 35 + 3,
                                           colW - 6, 29);
    }

    area.removeFromTop (12);

    // Knobs
    const int knobW = area.getWidth() / (int) knobs.size();
    for (size_t i = 0; i < knobs.size(); ++i)
    {
        auto cell = area.removeFromLeft (knobW);
        knobs[i].label.setBounds (cell.removeFromTop (22));
        knobs[i].slider.setBounds (cell);
    }
}
