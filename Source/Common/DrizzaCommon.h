#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_core/juce_core.h>
#include <juce_dsp/juce_dsp.h>

namespace drizza
{
constexpr int bandsPerChannel = 16;
constexpr double lowHz = 25.0;
constexpr double highHz = 18000.0;
constexpr float maxCorrectionDb = 24.0f;
constexpr float autoGainSafetyDb = 1.0f;

enum class ProfileMode
{
    stereoLinked,
    dualMono
};

struct Band
{
    juce::String type { "peak" };
    double freq = 1000.0;
    float gainDb = 0.0f;
    float q = 1.2f;
};

struct Profile
{
    ProfileMode mode = ProfileMode::dualMono;
    double sampleRate = 48000.0;
    float leftAutoGainDb = 0.0f;
    float rightAutoGainDb = 0.0f;
    float linkedAutoGainDb = 0.0f;
    std::array<Band, bandsPerChannel> left;
    std::array<Band, bandsPerChannel> right;
};

std::array<double, bandsPerChannel> fixedBandFrequencies();
std::array<float, bandsPerChannel> adaptiveQs();
juce::String modeToString (ProfileMode mode);
ProfileMode modeFromString (const juce::String& text);

juce::Result loadProfileFromJson (const juce::File& file, Profile& profile);
juce::Result saveProfileAsJson (const juce::File& file, const Profile& profile, int learnSeconds);
juce::Result saveProfileAsEqualizerApo (const juce::File& file, const Profile& profile, float displayedAmountPercent = 100.0f);
juce::Result saveProfileAsVoiceMeeterBusEq (const juce::File& file, const Profile& profile, float displayedAmountPercent = 100.0f);

float amountDisplayToCorrectionScale (float displayPercent);
float calculatePeakBoostDb (const std::array<Band, bandsPerChannel>& bands, double sampleRate);
void updateAutoGain (Profile& profile);

class BrownNoiseGenerator
{
public:
    void prepare (double newSampleRate);
    float getNextSample();

private:
    juce::Random random;
    double sampleRate = 48000.0;
    float brown = 0.0f;
    juce::dsp::IIR::Filter<float> highPass;
    juce::dsp::IIR::Filter<float> lowPass;
};

juce::Result writeBrownNoiseWav (const juce::File& file, double sampleRate = 48000.0);

class SimpleProfileAnalyser
{
public:
    void reset (double newSampleRate, int expectedSeconds, bool leftRightSequential);
    void pushBlock (const juce::AudioBuffer<float>& input);
    void pushReferenceBlock (const juce::AudioBuffer<float>& reference);
    Profile makeProfile() const;

private:
    static float magnitudeAtFrequency (const std::vector<float>& samples, double sampleRate, double frequency);
    static float bandMagnitudeDb (const std::vector<float>& samples, double sampleRate, double centreFrequency, double lowerFrequency, double upperFrequency);
    static void fillBandsFromSamples (std::array<Band, bandsPerChannel>& bands, const std::vector<float>& samples, const std::vector<float>* referenceSamples, double sampleRate);

    double sampleRate = 48000.0;
    bool sequential = false;
    std::vector<float> monoSamples;
    std::vector<float> referenceSamples;
};
}
