#include "PluginEditor.h"

namespace
{
    const juce::Colour kAccent  { 0xffb36bff };
    const juce::Colour kHot     { 0xffff8bd8 };
    const juce::Colour kText    { 0xffefe6ff };
    const juce::Colour kDim     { 0xff8d79b3 };
}

// ------------------------------------------------------------------ look and feel
void VocalSpaceLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                              float a0, float a1, juce::Slider&)
{
    auto b = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (8.0f);
    const float r = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f;
    const auto c = b.getCentre();
    const float ang = a0 + pos * (a1 - a0);
    const float arcR = r - 5.0f;
    const juce::PathStrokeType::JointStyle curved = juce::PathStrokeType::curved;
    const juce::PathStrokeType::EndCapStyle rounded = juce::PathStrokeType::rounded;

    juce::Path track;
    track.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, a0, a1, true);
    g.setColour (juce::Colour (0xff261246));
    g.strokePath (track, juce::PathStrokeType (6.0f, curved, rounded));

    if (pos > 0.002f)
    {
        juce::Path val;
        val.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, a0, ang, true);
        for (int i = 3; i >= 1; --i)
        {
            g.setColour (kAccent.withAlpha (0.07f * (float) (4 - i)));
            g.strokePath (val, juce::PathStrokeType (6.0f + (float) i * 5.0f, curved, rounded));
        }
        g.setGradientFill (juce::ColourGradient (kAccent, c.x - arcR, c.y, kHot, c.x + arcR, c.y, false));
        g.strokePath (val, juce::PathStrokeType (5.0f, curved, rounded));
    }

    const float br = arcR - 12.0f;
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3a1a6e), c.x, c.y - br,
                                             juce::Colour (0xff0d0719), c.x, c.y + br, false));
    g.fillEllipse (c.x - br, c.y - br, br * 2.0f, br * 2.0f);
    g.setColour (juce::Colours::white.withAlpha (0.12f));
    g.drawEllipse (c.x - br, c.y - br, br * 2.0f, br * 2.0f, 1.2f);

    const float pr = br - 9.0f;
    const juce::Point<float> p (c.x + pr * std::sin (ang), c.y - pr * std::cos (ang));
    for (int i = 3; i >= 1; --i)
    {
        g.setColour (kHot.withAlpha (0.12f));
        g.fillEllipse (p.x - 3.0f - (float) i * 2.5f, p.y - 3.0f - (float) i * 2.5f,
                       6.0f + (float) i * 5.0f, 6.0f + (float) i * 5.0f);
    }
    g.setColour (juce::Colours::white);
    g.fillEllipse (p.x - 3.0f, p.y - 3.0f, 6.0f, 6.0f);
}

void VocalSpaceLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& btn, bool hi, bool)
{
    auto b = btn.getLocalBounds().toFloat().reduced (6.0f);
    const bool on = btn.getToggleState();
    const float rad = b.getHeight() * 0.5f;

    if (on)
        for (int i = 3; i >= 1; --i)
        {
            g.setColour (kAccent.withAlpha (0.10f));
            g.fillRoundedRectangle (b.expanded ((float) i * 2.5f), rad + (float) i * 2.5f);
        }

    if (on) g.setGradientFill (juce::ColourGradient (kAccent, b.getX(), 0.0f, kHot, b.getRight(), 0.0f, false));
    else    g.setColour (juce::Colour (hi ? 0xff2a1550 : 0xff1a0d33));
    g.fillRoundedRectangle (b, rad);

    g.setColour (juce::Colours::white.withAlpha (on ? 0.45f : 0.16f));
    g.drawRoundedRectangle (b, rad, 1.2f);

    juce::Font f (juce::FontOptions (13.0f, juce::Font::bold));
    f.setExtraKerningFactor (0.22f);
    g.setFont (f);
    g.setColour (on ? juce::Colour (0xff1a0838) : kDim);
    g.drawText ("WIDEN", b, juce::Justification::centred, false);
}

// ------------------------------------------------------------------ editor
VocalSpaceEditor::VocalSpaceEditor (VocalSpaceProcessor& p)
    : AudioProcessorEditor (&p), proc (p),
      spaceAtt (p.apvts, "space", spaceKnob),
      bassAtt  (p.apvts, "bass",  bassKnob),
      widenAtt (p.apvts, "widen", widenButton)
{
    for (auto* k : { &spaceKnob, &bassKnob })
    {
        k->setLookAndFeel (&laf);
        k->setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        k->setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
        k->setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 18);
        k->setNumDecimalPlacesToDisplay (2);
        k->setColour (juce::Slider::textBoxTextColourId, juce::Colour (0xffcdb8ff));
        k->setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        k->setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
        addAndMakeVisible (*k);
    }
    widenButton.setLookAndFeel (&laf);
    addAndMakeVisible (widenButton);

    setSize (480, 572);
    startTimerHz (30);
}

VocalSpaceEditor::~VocalSpaceEditor()
{
    stopTimer();
    spaceKnob.setLookAndFeel (nullptr);
    bassKnob.setLookAndFeel (nullptr);
    widenButton.setLookAndFeel (nullptr);
}

void VocalSpaceEditor::resized()
{
    const int w = getWidth();
    tankArea = juce::Rectangle<float> (30.0f, 92.0f, (float) w - 60.0f, 220.0f);
    spaceKnob.setBounds (w / 2 - 88, 350, 176, 184);
    bassKnob.setBounds (36, 400, 116, 132);
    widenButton.setBounds (w - 160, 436, 124, 44);

    // halftone dots, cached once: bigger toward the bottom of the tank
    const int tw = (int) tankArea.getWidth(), th = (int) tankArea.getHeight();
    if (tw > 0 && th > 0)
    {
        dots = juce::Image (juce::Image::ARGB, tw, th, true);
        juce::Graphics gd (dots);
        gd.setColour (juce::Colours::white);
        const int step = 11;
        for (int yy = 0; yy < th; yy += step)
            for (int xx = 0; xx < tw; xx += step)
            {
                const float ox = (((yy / step) % 2) != 0) ? (float) step * 0.5f : 0.0f;
                const float rr = 0.5f + 2.2f * ((float) yy / (float) th);
                gd.fillEllipse ((float) xx + ox - rr, (float) yy - rr, rr * 2.0f, rr * 2.0f);
            }
    }
}

float VocalSpaceEditor::dipAt (float u) const
{
    constexpr int n = vsp::SpaceEngine::kBands;
    const float pos = juce::jlimit (0.0f, (float) n - 1.0f, u * (float) n - 0.5f);
    const int i0 = (int) std::floor (pos);
    const int i1 = juce::jmin (n - 1, i0 + 1);
    float f = pos - (float) i0;
    f = f * f * (3.0f - 2.0f * f);                       // smoothstep between neighbouring bands
    const float a = proc.engine.bandDipDb[(size_t) i0].load();
    const float b = proc.engine.bandDipDb[(size_t) i1].load();
    return a + (b - a) * f;
}

juce::Path VocalSpaceEditor::makeSurface (float t, float phase, float level) const
{
    juce::Path p;
    const int steps = 72;
    for (int i = 0; i <= steps; ++i)
    {
        const float u = (float) i / (float) steps;
        const float x = tankArea.getX() + tankArea.getWidth() * u;
        const float y = tankArea.getY() + tankArea.getHeight() * level
                      + 4.0f * std::sin (u * 9.0f + t * 1.3f + phase)
                      + 2.5f * std::sin (u * 17.0f - t * 0.9f)
                      - dipAt (u) * 5.2f;                 // dip is negative dB -> surface sinks
        if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
    }
    return p;
}

void VocalSpaceEditor::drawLabel (juce::Graphics& g, const juce::String& text, juce::Rectangle<float> r,
                                  float size, float kerning, juce::Colour col)
{
    juce::Font f (juce::FontOptions (size, juce::Font::bold));
    f.setExtraKerningFactor (kerning);
    g.setFont (f);
    g.setColour (col);
    g.drawText (text, r, juce::Justification::centred, false);
}

void VocalSpaceEditor::paint (juce::Graphics& g)
{
    const float t = (float) (juce::Time::getMillisecondCounterHiRes() * 0.001);
    const auto bounds = getLocalBounds().toFloat();

    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff07040f), bounds.getCentreX(), 0.0f,
                                             juce::Colour (0xff1d0a38), bounds.getCentreX(), bounds.getBottom(), false));
    g.fillAll();
    g.setGradientFill (juce::ColourGradient (juce::Colour (0x449b5cff), tankArea.getCentreX(), tankArea.getCentreY(),
                                             juce::Colour (0x009b5cff), tankArea.getX() - 60.0f, tankArea.getY() - 60.0f, true));
    g.fillRect (bounds);

    // title
    auto titleArea = juce::Rectangle<float> (0.0f, 22.0f, bounds.getWidth(), 40.0f);
    drawLabel (g, "VOCAL SPACE", titleArea.translated (0.0f, 1.0f), 28.0f, 0.28f, kAccent.withAlpha (0.35f));
    drawLabel (g, "VOCAL SPACE", titleArea, 28.0f, 0.28f, kText);
    drawLabel (g, "the beat makes room for you", juce::Rectangle<float> (0.0f, 60.0f, bounds.getWidth(), 18.0f),
               12.0f, 0.18f, kDim);

    const float bass = proc.apvts.getRawParameterValue ("bass")->load();
    const bool widen = proc.apvts.getRawParameterValue ("widen")->load() > 0.5f;
    const float level = 0.36f - 0.14f * bass;           // more bass = more liquid

    juce::Path tank;
    tank.addRoundedRectangle (tankArea, 30.0f);
    g.setColour (juce::Colour (0xff0a0614));
    g.fillPath (tank);

    {
        juce::Graphics::ScopedSaveState s1 (g);
        g.reduceClipRegion (tank);

        const auto surf = makeSurface (t, 0.0f, level);
        juce::Path liquid (surf);
        liquid.lineTo (tankArea.getRight(), tankArea.getBottom());
        liquid.lineTo (tankArea.getX(), tankArea.getBottom());
        liquid.closeSubPath();

        const float topY = tankArea.getY() + tankArea.getHeight() * level - 24.0f;
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xf2b36bff), 0.0f, topY,
                                                 juce::Colour (0xff2a0b5c), 0.0f, tankArea.getBottom(), false));
        g.fillPath (liquid);

        {
            juce::Graphics::ScopedSaveState s2 (g);
            g.reduceClipRegion (liquid);
            g.setOpacity (0.30f);
            g.drawImageAt (dots, (int) tankArea.getX(), (int) tankArea.getY());

            for (int i = 0; i < 9; ++i)                      // slow bubbles
            {
                const float seed = (float) i * 1.7f;
                const float speed = 16.0f + (float) (i % 4) * 7.0f;
                const float fx = std::fmod (std::abs (std::sin (seed * 12.9898f) * 43758.5f), 1.0f);
                const float cycle = std::fmod (t * speed + seed * 40.0f, tankArea.getHeight());
                const float r = 2.0f + (float) (i % 3) * 1.5f;
                const float bx = tankArea.getX() + tankArea.getWidth() * (0.08f + 0.84f * fx) + 6.0f * std::sin (t * 1.3f + seed);
                const float by = tankArea.getBottom() - cycle;
                g.setColour (juce::Colours::white.withAlpha (0.22f));
                g.drawEllipse (bx - r, by - r, r * 2.0f, r * 2.0f, 1.0f);
            }
        }

        // glowing surface line
        g.setColour (juce::Colour (0xffd9b3ff).withAlpha (0.12f));
        g.strokePath (surf, juce::PathStrokeType (10.0f, juce::PathStrokeType::curved));
        g.setColour (juce::Colour (0xffd9b3ff).withAlpha (0.30f));
        g.strokePath (surf, juce::PathStrokeType (4.0f, juce::PathStrokeType::curved));
        g.setColour (juce::Colour (0xfff0dcff));
        g.strokePath (surf, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved));

        if (widen)                                           // doubled surface = stereo spread
        {
            g.setColour (kHot.withAlpha (0.45f));
            g.strokePath (makeSurface (t, 1.7f, level), juce::PathStrokeType (1.4f, juce::PathStrokeType::curved));
            g.setColour (kHot.withAlpha (0.20f));
            g.strokePath (makeSurface (t, 3.1f, level), juce::PathStrokeType (1.0f, juce::PathStrokeType::curved));
        }

        // glass reflection
        juce::Path streak;
        const float sx = tankArea.getX() + 26.0f, sy = tankArea.getY() + 8.0f;
        streak.startNewSubPath (sx + 10.0f, sy);
        streak.lineTo (sx + 44.0f, sy);
        streak.lineTo (sx + 4.0f, sy + tankArea.getHeight() * 0.62f);
        streak.lineTo (sx - 14.0f, sy + tankArea.getHeight() * 0.62f);
        streak.closeSubPath();
        g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.13f), sx, sy,
                                                 juce::Colours::white.withAlpha (0.0f), sx, sy + tankArea.getHeight() * 0.62f, false));
        g.fillPath (streak);
    }

    g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.38f), 0.0f, tankArea.getY(),
                                             juce::Colours::white.withAlpha (0.06f), 0.0f, tankArea.getBottom(), false));
    g.strokePath (tank, juce::PathStrokeType (1.6f));

    // control labels
    drawLabel (g, "SPACE", juce::Rectangle<float> ((float) spaceKnob.getX(), (float) spaceKnob.getY() - 22.0f,
               (float) spaceKnob.getWidth(), 18.0f), 15.0f, 0.3f, kText);
    drawLabel (g, "BASS", juce::Rectangle<float> ((float) bassKnob.getX(), (float) bassKnob.getY() - 22.0f,
               (float) bassKnob.getWidth(), 18.0f), 13.0f, 0.3f, kText);

    // sidechain status
    const bool linked = proc.sidechainConnected();
    const float fy = bounds.getBottom() - 24.0f;
    if (linked)
        for (int i = 3; i >= 1; --i)
        {
            g.setColour (kAccent.withAlpha (0.12f));
            g.fillEllipse (36.0f - (float) i * 2.5f, fy - (float) i * 2.5f, 8.0f + (float) i * 5.0f, 8.0f + (float) i * 5.0f);
        }
    g.setColour (linked ? kHot : juce::Colour (0xff4d3d6b));
    g.fillEllipse (36.0f, fy, 8.0f, 8.0f);
    g.setFont (juce::FontOptions (12.0f));
    g.setColour (linked ? kText : kDim);
    g.drawText (linked ? "sidechain linked: listening to your vocal"
                       : "no sidechain: set Side Chain (top menu) to your vocal track",
                juce::Rectangle<float> (52.0f, fy - 6.0f, bounds.getWidth() - 70.0f, 20.0f),
                juce::Justification::centredLeft, false);
}
