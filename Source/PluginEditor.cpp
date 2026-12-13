#include "PluginEditor.h"

VocalSpaceEditor::VocalSpaceEditor (VocalSpaceProcessor& p)
    : AudioProcessorEditor (&p), proc (p),
      spaceAtt (p.apvts, "space", spaceKnob),
      bassAtt  (p.apvts, "bass",  bassKnob),
      widenAtt (p.apvts, "widen", widenButton)
{
    for (auto* k : { &spaceKnob, &bassKnob })
    {
        k->setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        k->setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 18);
        addAndMakeVisible (*k);
    }
    spaceLabel.setText ("SPACE", juce::dontSendNotification);
    bassLabel.setText ("BASS", juce::dontSendNotification);
    for (auto* l : { &spaceLabel, &bassLabel })
    {
        l->setJustificationType (juce::Justification::centred);
        l->setColour (juce::Label::textColourId, juce::Colours::white.withAlpha (0.85f));
        addAndMakeVisible (*l);
    }
    addAndMakeVisible (widenButton);

    setSize (460, 340);
    startTimerHz (30);
}

void VocalSpaceEditor::resized()
{
    auto r = getLocalBounds().reduced (20);
    meterArea = r.removeFromTop (90);
    r.removeFromTop (10);
    auto bottom = r.removeFromBottom (36);
    widenButton.setBounds (bottom.withSizeKeepingCentre (140, 30));

    auto left = r.removeFromLeft (r.getWidth() / 2);
    spaceLabel.setBounds (left.removeFromTop (20));
    spaceKnob.setBounds (left);
    bassLabel.setBounds (r.removeFromTop (20));
    bassKnob.setBounds (r);
}

void VocalSpaceEditor::paint (juce::Graphics& g)
{
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff15121f), 0, 0,
                                             juce::Colour (0xff2a1740), 0, (float) getHeight(), false));
    g.fillAll();

    // live "where is the beat being dipped" strip
    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.fillRoundedRectangle (meterArea.toFloat(), 8.0f);

    auto m = meterArea.reduced (10, 8).toFloat();
    const int n = vsp::SpaceEngine::kBands;
    const float bw = m.getWidth() / n;
    for (int b = 0; b < n; ++b)
    {
        const float dip = -proc.engine.bandDipDb[(size_t) b].load();     // positive = dipped
        const float h = juce::jlimit (0.0f, 1.0f, dip / 8.0f) * m.getHeight();
        g.setColour (juce::Colour (0xffb06cff).withAlpha (0.9f));
        g.fillRoundedRectangle (m.getX() + b * bw + 2, m.getY(), bw - 4, juce::jmax (2.0f, h), 3.0f);
    }

    if (! proc.sidechainConnected())
    {
        g.setColour (juce::Colours::white.withAlpha (0.8f));
        g.setFont (13.0f);
        g.drawFittedText ("Set this plugin's Side Chain to your vocal track to enable SPACE",
                          meterArea.reduced (14), juce::Justification::centred, 2);
    }
}
