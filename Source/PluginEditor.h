#pragma once
#include "PluginProcessor.h"

// v1 test UI: two knobs, one button, and a live strip showing where the beat is being dipped.
class VocalSpaceEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit VocalSpaceEditor (VocalSpaceProcessor&);
    ~VocalSpaceEditor() override { stopTimer(); }

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override { repaint(); }

    VocalSpaceProcessor& proc;
    juce::Slider spaceKnob, bassKnob;
    juce::Label spaceLabel, bassLabel;
    juce::ToggleButton widenButton { "WIDEN" };

    // attachments must be declared after the controls so they are destroyed first
    juce::AudioProcessorValueTreeState::SliderAttachment spaceAtt, bassAtt;
    juce::AudioProcessorValueTreeState::ButtonAttachment widenAtt;

    juce::Rectangle<int> meterArea;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VocalSpaceEditor)
};
