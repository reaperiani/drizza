#pragma once

#include "../Common/DrizzaCommon.h"
#include <juce_audio_processors/juce_audio_processors.h>

class DrizzaAudioProcessor final : public juce::AudioProcessor
{
public:
    DrizzaAudioProcessor();
    ~DrizzaAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "drizza"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState& getState() { return parameters; }
    juce::Result loadProfile (const juce::File& file);
    juce::String getLastProfilePath() const;
    juce::String getStatusText() const;
    float getInputLevelDb() const { return inputLevelDb.load(); }
    float getOutputLevelDb() const { return outputLevelDb.load(); }
    bool hasClipped() const { return clipped.exchange (false); }
    float getCurrentAutoGainDb() const { return currentAutoGainDb.load(); }

private:
    using Filter = juce::dsp::IIR::Filter<float>;
    using Coefficients = juce::dsp::IIR::Coefficients<float>;

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    void updateFiltersIfNeeded();
    void setProfile (const drizza::Profile& newProfile);

    juce::AudioProcessorValueTreeState parameters;
    drizza::Profile profile;
    std::array<std::array<Filter, drizza::bandsPerChannel>, 2> filters;
    double currentSampleRate = 48000.0;
    float lastAmount = -1.0f;
    bool filtersDirty = true;
    juce::CriticalSection profileLock;
    juce::String lastProfilePath;
    juce::String statusText { "No profile loaded" };
    std::atomic<float> inputLevelDb { -100.0f };
    std::atomic<float> outputLevelDb { -100.0f };
    std::atomic<float> currentAutoGainDb { 0.0f };
    mutable std::atomic<bool> clipped { false };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DrizzaAudioProcessor)
};
