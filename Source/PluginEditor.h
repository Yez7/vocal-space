#pragma once
#include "PluginProcessor.h"

// Custom look: glowing purple knobs and a pill toggle.
class VocalSpaceLookAndFeel : public juce::LookAndFeel_V4
{
public:
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool highlighted, bool down) override;
};

// The beat is a pool of purple liquid; the vocal carves dips into its surface.
class VocalSpaceEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit VocalSpaceEditor (VocalSpaceProcessor&);
    ~VocalSpaceEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override { repaint(); }
    float dipAt (float u) const;                                    // u in 0..1 across the tank, result in dB (<= 0)
    juce::Path makeSurface (float t, float phase, float level) const;
    void drawLabel (juce::Graphics&, const juce::String&, juce::Rectangle<float>, float size, float kerning, juce::Colour);

    VocalSpaceLookAndFeel laf;
    VocalSpaceProcessor& proc;
    juce::Slider spaceKnob, bassKnob;
    juce::ToggleButton widenButton { "WIDEN" };

    // attachments after the controls so they are destroyed first
    juce::AudioProcessorValueTreeState::SliderAttachment spaceAtt, bassAtt;
    juce::AudioProcessorValueTreeState::ButtonAttachment widenAtt;

    juce::Rectangle<float> tankArea;
    juce::Image dots;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VocalSpaceEditor)
};
