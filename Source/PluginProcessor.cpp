#include "PluginProcessor.h"
#include "PluginEditor.h"

VocalSpaceProcessor::VocalSpaceProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",     juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output",    juce::AudioChannelSet::stereo(), true)
                          .withInput  ("Sidechain", juce::AudioChannelSet::stereo(), false)),
      apvts (*this, nullptr, "STATE", createLayout())
{
}

juce::AudioProcessorValueTreeState::ParameterLayout VocalSpaceProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "space", 1 }, "Space",
                                                  NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.5f));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "bass", 1 }, "Bass",
                                                  NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.0f));
    l.add (std::make_unique<AudioParameterBool>  (ParameterID { "widen", 1 }, "Widen", false));
    return l;
}

bool VocalSpaceProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo()) return false;
    if (layouts.getMainInputChannelSet() != out) return false;

    const auto& sc = layouts.getChannelSet (true, 1);
    return sc.isDisabled() || sc == juce::AudioChannelSet::mono() || sc == juce::AudioChannelSet::stereo();
}

void VocalSpaceProcessor::prepareToPlay (double sampleRate, int)
{
    engine.prepare (sampleRate);
    setLatencySamples (0);   // everything is IIR, so nothing to compensate
}

void VocalSpaceProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    vsp::SpaceEngine::Params p;
    p.space = apvts.getRawParameterValue ("space")->load();
    p.bass  = apvts.getRawParameterValue ("bass")->load();
    p.widen = apvts.getRawParameterValue ("widen")->load() > 0.5f;

    auto mainBuf = getBusBuffer (buffer, true, 0);
    float* mainPtrs[2] = { mainBuf.getWritePointer (0),
                           mainBuf.getNumChannels() > 1 ? mainBuf.getWritePointer (1) : nullptr };
    const int nMain = juce::jmin (2, mainBuf.getNumChannels());
    const int n = buffer.getNumSamples();

    auto* scBus = getBus (true, 1);
    if (scBus != nullptr && scBus->isEnabled() && scBus->getNumberOfChannels() > 0)
    {
        auto sc = getBusBuffer (buffer, true, 1);
        const float* scPtrs[2] = { sc.getReadPointer (0),
                                   sc.getNumChannels() > 1 ? sc.getReadPointer (1) : nullptr };
        scConnected = true;
        engine.process (mainPtrs, nMain, scPtrs, juce::jmin (2, sc.getNumChannels()), n, p);
    }
    else
    {
        scConnected = false;
        engine.process (mainPtrs, nMain, nullptr, 0, n, p);
    }
}

juce::AudioProcessorEditor* VocalSpaceProcessor::createEditor() { return new VocalSpaceEditor (*this); }

void VocalSpaceProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    if (auto xml = apvts.copyState().createXml()) copyXmlToBinary (*xml, dest);
}

void VocalSpaceProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType())) apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new VocalSpaceProcessor(); }
