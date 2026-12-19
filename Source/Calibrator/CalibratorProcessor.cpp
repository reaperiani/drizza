#include "CalibratorProcessor.h"
#include "CalibratorEditor.h"

namespace
{
float getPeakDb (const juce::AudioBuffer<float>& buffer)
{
    float peak = 0.0f;
    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
        peak = std::max (peak, buffer.getMagnitude (channel, 0, buffer.getNumSamples()));
    return juce::Decibels::gainToDecibels (peak + 1.0e-9f);
}

void copySelectedInputToMono (const juce::AudioBuffer<float>& source, juce::AudioBuffer<float>& destination, int inputChoice)
{
    destination.setSize (1, source.getNumSamples(), false, false, true);
    destination.clear();

    if (source.getNumChannels() == 0)
        return;

    if (inputChoice == 1 || source.getNumChannels() == 1)
    {
        destination.copyFrom (0, 0, source, 0, 0, source.getNumSamples());
        return;
    }

    if (inputChoice == 2)
    {
        const auto channel = juce::jmin (1, source.getNumChannels() - 1);
        destination.copyFrom (0, 0, source, channel, 0, source.getNumSamples());
        return;
    }

    for (int channel = 0; channel < source.getNumChannels(); ++channel)
        destination.addFrom (0, 0, source, channel, 0, source.getNumSamples(), 1.0f / (float) source.getNumChannels());
}
}

DrizzaCalibratorProcessor::DrizzaCalibratorProcessor()
    : AudioProcessor (BusesProperties().withInput ("Mic Input", juce::AudioChannelSet::mono(), true)
                                      .withOutput ("Speaker Output", juce::AudioChannelSet::stereo(), true)),
      parameters (*this, nullptr, "PARAMETERS", createParameterLayout())
{
}

juce::AudioProcessorValueTreeState::ParameterLayout DrizzaCalibratorProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("learnSeconds", "Learn Seconds", juce::NormalisableRange<float> (5.0f, 30.0f, 1.0f), 15.0f));
    params.push_back (std::make_unique<juce::AudioParameterChoice> ("language", "Language", juce::StringArray { "IT", "EN" }, 0));
    params.push_back (std::make_unique<juce::AudioParameterChoice> ("smoothing", "Smoothing", juce::StringArray { "1/3", "1/6", "1/12" }, 1));
    params.push_back (std::make_unique<juce::AudioParameterChoice> ("inputChannel", "Input Channel", juce::StringArray { "1+2", "Input 1", "Input 2" }, 1));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("noiseLevel", "Noise Level", juce::NormalisableRange<float> (-36.0f, 6.0f, 1.0f), -12.0f));
    return { params.begin(), params.end() };
}

void DrizzaCalibratorProcessor::prepareToPlay (double sampleRate, int)
{
    currentSampleRate = sampleRate;
    leftNoise.prepare (sampleRate);
    rightNoise.prepare (sampleRate);
}

bool DrizzaCalibratorProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& mainIn = layouts.getMainInputChannelSet();
    const auto& mainOut = layouts.getMainOutputChannelSet();
    const auto inputOk = mainIn == juce::AudioChannelSet::mono() || mainIn == juce::AudioChannelSet::stereo();
    const auto outputOk = mainOut == juce::AudioChannelSet::mono() || mainOut == juce::AudioChannelSet::stereo();
    return inputOk && outputOk;
}

void DrizzaCalibratorProcessor::startLearning (bool externalPlayback, bool leftRightSequential)
{
    const auto seconds = (int) parameters.getRawParameterValue ("learnSeconds")->load();
    totalSamplesToRecord = (int) std::round ((double) seconds * currentSampleRate);
    samplesRecorded = 0;
    usingExternalPlayback = externalPlayback;
    usingSequentialMode = leftRightSequential;
    {
        const juce::ScopedLock lock (analyserLock);
        analyser.reset (currentSampleRate, seconds, leftRightSequential);
    }
    leftNoise.prepare (currentSampleRate);
    rightNoise.prepare (currentSampleRate);
    learning = true;
    statusText = externalPlayback ? "Learning from external playback" : "Learning with internal brown noise";
}

void DrizzaCalibratorProcessor::stopLearning()
{
    learning = false;
    statusText = "Learn complete";
}

float DrizzaCalibratorProcessor::getProgress() const
{
    return juce::jlimit (0.0f, 1.0f, (float) samplesRecorded.load() / (float) std::max (1, totalSamplesToRecord.load()));
}

void DrizzaCalibratorProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    auto inputBuffer = getBusBuffer (buffer, true, 0);
    auto outputBuffer = getBusBuffer (buffer, false, 0);
    const auto inputChoice = (int) parameters.getRawParameterValue ("inputChannel")->load();
    juce::AudioBuffer<float> selectedInput;
    copySelectedInputToMono (inputBuffer, selectedInput, inputChoice);

    const auto inputDb = getPeakDb (selectedInput);
    inputLevelDb = inputDb;
    if (inputDb >= -0.1f)
        inputClipped = true;

    juce::AudioBuffer<float> inputCopy;
    if (learning.load())
        inputCopy.makeCopyOf (selectedInput, true);

    outputBuffer.clear();

    if (! learning.load())
        return;

    const auto already = samplesRecorded.load();
    const auto remaining = totalSamplesToRecord.load() - already;
    if (remaining <= 0)
    {
        stopLearning();
        return;
    }

    const auto samplesThisBlock = std::min (outputBuffer.getNumSamples(), remaining);
    juce::AudioBuffer<float> referenceCopy;

    if (! usingExternalPlayback.load())
    {
        const auto gain = juce::Decibels::decibelsToGain (parameters.getRawParameterValue ("noiseLevel")->load());
        const auto halfPoint = totalSamplesToRecord.load() / 2;
        referenceCopy.setSize (1, samplesThisBlock, false, true, true);

        for (int sample = 0; sample < samplesThisBlock; ++sample)
        {
            const bool leftHalf = already + sample < halfPoint;
            const auto left = leftNoise.getNextSample() * gain;
            const auto right = rightNoise.getNextSample() * gain;
            auto reference = left;

            if (usingSequentialMode.load())
            {
                reference = leftHalf ? left : right;
                if (outputBuffer.getNumChannels() > 0)
                    outputBuffer.setSample (0, sample, leftHalf ? left : 0.0f);
                if (outputBuffer.getNumChannels() > 1)
                    outputBuffer.setSample (1, sample, leftHalf ? 0.0f : right);
            }
            else
            {
                if (outputBuffer.getNumChannels() > 0)
                    outputBuffer.setSample (0, sample, left);
                if (outputBuffer.getNumChannels() > 1)
                {
                    outputBuffer.setSample (1, sample, right);
                    reference = (left + right) * 0.5f;
                }
            }

            referenceCopy.setSample (0, sample, reference);
        }
    }

    inputCopy.setSize (inputCopy.getNumChannels(), samplesThisBlock, true, true, true);
    {
        const juce::ScopedLock lock (analyserLock);
        analyser.pushBlock (inputCopy);
        if (referenceCopy.getNumSamples() > 0)
            analyser.pushReferenceBlock (referenceCopy);
    }

    samplesRecorded = already + samplesThisBlock;
    if (samplesRecorded.load() >= totalSamplesToRecord.load())
        stopLearning();
}

drizza::Profile DrizzaCalibratorProcessor::buildProfile() const
{
    const juce::ScopedLock lock (analyserLock);
    return analyser.makeProfile();
}

juce::Result DrizzaCalibratorProcessor::exportProfile (const juce::File& file) const
{
    auto profile = buildProfile();
    const auto seconds = (int) parameters.getRawParameterValue ("learnSeconds")->load();
    auto result = drizza::saveProfileAsJson (file, profile, seconds);
    statusText = result.wasOk() ? "Exported profile: " + file.getFileName() : result.getErrorMessage();
    return result;
}

juce::Result DrizzaCalibratorProcessor::exportEqualizerApo (const juce::File& file) const
{
    auto result = drizza::saveProfileAsEqualizerApo (file, buildProfile(), 100.0f);
    statusText = result.wasOk() ? "Exported Equalizer APO: " + file.getFileName() : result.getErrorMessage();
    return result;
}

juce::Result DrizzaCalibratorProcessor::exportVoiceMeeter (const juce::File& file) const
{
    auto result = drizza::saveProfileAsVoiceMeeterBusEq (file, buildProfile(), 100.0f);
    statusText = result.wasOk() ? "Exported VoiceMeeter: " + file.getFileName() : result.getErrorMessage();
    return result;
}

juce::Result DrizzaCalibratorProcessor::exportBrownNoise (const juce::File& file) const
{
    auto result = drizza::writeBrownNoiseWav (file, currentSampleRate);
    statusText = result.wasOk() ? "Exported WAV: " + file.getFileName() : result.getErrorMessage();
    return result;
}

void DrizzaCalibratorProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    std::unique_ptr<juce::XmlElement> xml (parameters.copyState().createXml());
    copyXmlToBinary (*xml, destData);
}

void DrizzaCalibratorProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml (getXmlFromBinary (data, sizeInBytes));
    if (xml != nullptr)
        parameters.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessorEditor* DrizzaCalibratorProcessor::createEditor()
{
    return new DrizzaCalibratorEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new DrizzaCalibratorProcessor();
}
