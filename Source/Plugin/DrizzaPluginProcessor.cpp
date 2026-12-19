#include "DrizzaPluginProcessor.h"
#include "DrizzaPluginEditor.h"

namespace
{
float getPeakDb (const juce::AudioBuffer<float>& buffer)
{
    float peak = 0.0f;
    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
        peak = std::max (peak, buffer.getMagnitude (channel, 0, buffer.getNumSamples()));
    return juce::Decibels::gainToDecibels (peak + 1.0e-9f);
}

double effectiveFilterFrequency (double sampleRate, double frequency)
{
    return juce::jlimit (drizza::lowHz, sampleRate * 0.45, frequency);
}
}

DrizzaAudioProcessor::DrizzaAudioProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                      .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      parameters (*this, nullptr, "PARAMETERS", createParameterLayout())
{
    auto freqs = drizza::fixedBandFrequencies();
    auto qs = drizza::adaptiveQs();
    for (int i = 0; i < drizza::bandsPerChannel; ++i)
    {
        profile.left[(size_t) i].freq = freqs[(size_t) i];
        profile.right[(size_t) i].freq = freqs[(size_t) i];
        profile.left[(size_t) i].q = qs[(size_t) i];
        profile.right[(size_t) i].q = qs[(size_t) i];
    }
}

juce::AudioProcessorValueTreeState::ParameterLayout DrizzaAudioProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("amount", "Amount", juce::NormalisableRange<float> (0.0f, 150.0f, 0.1f), 100.0f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("outputTrim", "Output Trim", juce::NormalisableRange<float> (-24.0f, 12.0f, 0.1f), 0.0f));
    params.push_back (std::make_unique<juce::AudioParameterChoice> ("mode", "Mode", juce::StringArray { "Stereo Linked", "Dual Mono" }, 1));
    params.push_back (std::make_unique<juce::AudioParameterBool> ("bypass", "Bypass", false));
    return { params.begin(), params.end() };
}

void DrizzaAudioProcessor::prepareToPlay (double sampleRate, int)
{
    currentSampleRate = sampleRate;
    juce::dsp::ProcessSpec spec { sampleRate, 512, 1 };
    for (auto& channelFilters : filters)
        for (auto& filter : channelFilters)
        {
            filter.prepare (spec);
            filter.reset();
        }

    filtersDirty = true;
}

bool DrizzaAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& mainOut = layouts.getMainOutputChannelSet();
    return mainOut == juce::AudioChannelSet::mono() || mainOut == juce::AudioChannelSet::stereo();
}

void DrizzaAudioProcessor::updateFiltersIfNeeded()
{
    const auto amount = drizza::amountDisplayToCorrectionScale (parameters.getRawParameterValue ("amount")->load());
    if (! filtersDirty && std::abs (amount - lastAmount) < 0.0001f)
        return;

    const juce::ScopedLock lock (profileLock);
    lastAmount = amount;
    filtersDirty = false;

    for (int band = 0; band < drizza::bandsPerChannel; ++band)
    {
        const auto& leftBand = profile.left[(size_t) band];
        const auto& rightBand = profile.right[(size_t) band];
        filters[0][(size_t) band].coefficients = Coefficients::makePeakFilter (currentSampleRate, (float) effectiveFilterFrequency (currentSampleRate, leftBand.freq), leftBand.q,
                                                                                juce::Decibels::decibelsToGain (leftBand.gainDb * amount));
        filters[1][(size_t) band].coefficients = Coefficients::makePeakFilter (currentSampleRate, (float) effectiveFilterFrequency (currentSampleRate, rightBand.freq), rightBand.q,
                                                                                juce::Decibels::decibelsToGain (rightBand.gainDb * amount));
    }
}

void DrizzaAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    inputLevelDb = getPeakDb (buffer);

    if (parameters.getRawParameterValue ("bypass")->load() > 0.5f)
    {
        outputLevelDb = inputLevelDb.load();
        return;
    }

    updateFiltersIfNeeded();

    const auto amount = drizza::amountDisplayToCorrectionScale (parameters.getRawParameterValue ("amount")->load());
    const bool dualMono = parameters.getRawParameterValue ("mode")->load() > 0.5f;
    const auto trimDb = parameters.getRawParameterValue ("outputTrim")->load();
    const auto autoGainDb = (dualMono ? std::min (profile.leftAutoGainDb, profile.rightAutoGainDb) : profile.linkedAutoGainDb) * amount;
    currentAutoGainDb = autoGainDb;

    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
    {
        const auto filterChannel = dualMono ? juce::jmin (channel, 1) : 0;
        auto* data = buffer.getWritePointer (channel);
        const auto channelAutoGain = dualMono
            ? (channel == 0 ? profile.leftAutoGainDb : profile.rightAutoGainDb) * amount
            : profile.linkedAutoGainDb * amount;

        juce::FloatVectorOperations::multiply (data, juce::Decibels::decibelsToGain (channelAutoGain), buffer.getNumSamples());

        for (int band = 0; band < drizza::bandsPerChannel; ++band)
            for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
                data[sample] = filters[(size_t) filterChannel][(size_t) band].processSample (data[sample]);

        juce::FloatVectorOperations::multiply (data, juce::Decibels::decibelsToGain (trimDb), buffer.getNumSamples());
    }

    outputLevelDb = getPeakDb (buffer);
    if (outputLevelDb.load() >= -0.1f)
        clipped = true;
}

void DrizzaAudioProcessor::setProfile (const drizza::Profile& newProfile)
{
    const juce::ScopedLock lock (profileLock);
    profile = newProfile;
    filtersDirty = true;
}

juce::Result DrizzaAudioProcessor::loadProfile (const juce::File& file)
{
    drizza::Profile loaded;
    auto result = drizza::loadProfileFromJson (file, loaded);
    if (result.wasOk())
    {
        setProfile (loaded);
        lastProfilePath = file.getFullPathName();
        parameters.state.setProperty ("lastProfilePath", lastProfilePath, nullptr);
        statusText = "Loaded: " + file.getFileName();
    }
    else
    {
        statusText = result.getErrorMessage();
    }

    return result;
}

juce::String DrizzaAudioProcessor::getLastProfilePath() const
{
    return lastProfilePath;
}

juce::String DrizzaAudioProcessor::getStatusText() const
{
    return statusText;
}

void DrizzaAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = parameters.copyState();
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    copyXmlToBinary (*xml, destData);
}

void DrizzaAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml (getXmlFromBinary (data, sizeInBytes));
    if (xml != nullptr)
    {
        parameters.replaceState (juce::ValueTree::fromXml (*xml));
        lastProfilePath = parameters.state.getProperty ("lastProfilePath").toString();
        if (lastProfilePath.isNotEmpty())
            loadProfile (juce::File (lastProfilePath));
    }
}

juce::AudioProcessorEditor* DrizzaAudioProcessor::createEditor()
{
    return new DrizzaAudioProcessorEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new DrizzaAudioProcessor();
}
