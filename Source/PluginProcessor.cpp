#include "PluginProcessor.h"
#include "PluginEditor.h"

#include <signalsmith-stretch.h>
#include <algorithm>
#include <cmath>
#include <memory>

static_assert (sizeof (signalsmith::stretch::SignalsmithStretch<float>) > 0,
               "signalsmith-stretch header must compile cleanly.");

CamShiftAudioProcessor::CamShiftAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMETERS", createParameterLayout())
{
}

CamShiftAudioProcessor::~CamShiftAudioProcessor() = default;

juce::AudioProcessorValueTreeState::ParameterLayout CamShiftAudioProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    params.push_back (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { "mode", 1 },
        "Mode",
        juce::StringArray { "VOCAL", "INSTRUMENT" },
        0));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "formantShift", 1 },
        "Formant Shift",
        juce::NormalisableRange<float> (-12.0f, 12.0f, 0.1f),
        0.0f));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "fineTune", 1 },
        "Fine Tune",
        juce::NormalisableRange<float> (-50.0f, 50.0f, 1.0f),
        0.0f));

    params.push_back (std::make_unique<juce::AudioParameterInt> (
        juce::ParameterID { "targetKey", 1 },
        "Target Key",
        0,
        23,
        0));

    params.push_back (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "flipOctave", 1 },
        "Flip Octave",
        false));

    params.push_back (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "abShifted", 1 },
        "A/B Shifted",
        true));

    return { params.begin(), params.end() };
}

void CamShiftAudioProcessor::prepareToPlay (double sampleRate, int)
{
    hostSampleRate = sampleRate > 0.0 ? sampleRate : 48000.0;
}

void CamShiftAudioProcessor::releaseResources()
{
}

bool CamShiftAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;

    return layouts.getMainInputChannelSet() == out;
}

void CamShiftAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const auto totalNumInputChannels = getTotalNumInputChannels();
    const auto totalNumOutputChannels = getTotalNumOutputChannels();

    for (int ch = totalNumInputChannels; ch < totalNumOutputChannels; ++ch)
        buffer.clear (ch, 0, buffer.getNumSamples());
}

juce::AudioProcessorEditor* CamShiftAudioProcessor::createEditor()
{
    return new CamShiftAudioProcessorEditor (*this);
}

void CamShiftAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    copyXmlToBinary (*xml, destData);
}

void CamShiftAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml (getXmlFromBinary (data, sizeInBytes));
    if (xml != nullptr && xml->hasTagName (apvts.state.getType()))
        apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new CamShiftAudioProcessor();
}
