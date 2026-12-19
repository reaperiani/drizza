#pragma once

#include "../Common/DrizzaCommon.h"
#include <juce_audio_processors/juce_audio_processors.h>

class DrizzaCalibratorProcessor final : public juce::AudioProcessor
{
public:
    DrizzaCalibratorProcessor();
    ~DrizzaCalibratorProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Drizza Calibrator"; }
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
    void startLearning (bool externalPlayback, bool leftRightSequential);
    void stopLearning();
    bool isLearning() const { return learning.load(); }
    float getProgress() const;
    bool getInputClippedAndClear() const { return inputClipped.exchange (false); }
    float getInputLevelDb() const { return inputLevelDb.load(); }
    drizza::Profile buildProfile() const;
    juce::Result exportProfile (const juce::File& file) const;
    juce::Result exportEqualizerApo (const juce::File& file) const;
    juce::Result exportVoiceMeeter (const juce::File& file) const;
    juce::Result exportBrownNoise (const juce::File& file) const;
    juce::String getStatusText() const { return statusText; }
    void setStatusText (const juce::String& text) { statusText = text; }

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    juce::AudioProcessorValueTreeState parameters;
    double currentSampleRate = 48000.0;
    drizza::BrownNoiseGenerator leftNoise;
    drizza::BrownNoiseGenerator rightNoise;
    mutable juce::CriticalSection analyserLock;
    drizza::SimpleProfileAnalyser analyser;
    std::atomic<bool> learning { false };
    std::atomic<bool> usingExternalPlayback { false };
    std::atomic<bool> usingSequentialMode { false };
    std::atomic<int> samplesRecorded { 0 };
    std::atomic<int> totalSamplesToRecord { 1 };
    std::atomic<float> inputLevelDb { -100.0f };
    mutable std::atomic<bool> inputClipped { false };
    mutable juce::String statusText { "Ready" };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DrizzaCalibratorProcessor)
};
