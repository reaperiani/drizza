#include "DrizzaCommon.h"

#include <algorithm>

namespace drizza
{
namespace
{
float clampGain (float value)
{
    return juce::jlimit (-maxCorrectionDb, maxCorrectionDb, value);
}

double effectiveHighHz (double sampleRate)
{
    return juce::jlimit (lowHz * 2.0, highHz, sampleRate * 0.45);
}

float expectedBrownNoiseDb (double frequency, double sampleRate)
{
    const auto upperHz = effectiveHighHz (sampleRate);
    const auto referenceHz = std::sqrt (lowHz * upperHz);
    auto highPass = juce::dsp::IIR::Coefficients<float>::makeHighPass (sampleRate, lowHz);
    auto lowPass = juce::dsp::IIR::Coefficients<float>::makeLowPass (sampleRate, upperHz);
    const auto brownSlopeDb = (float) (-20.0 * std::log10 (frequency / referenceHz));
    const auto filterDb = juce::Decibels::gainToDecibels ((float) (highPass->getMagnitudeForFrequency (frequency, sampleRate)
                                                                   * lowPass->getMagnitudeForFrequency (frequency, sampleRate))
                                                          + 1.0e-9f);
    return brownSlopeDb + filterDb;
}

juce::var bandToVar (const Band& band)
{
    auto* object = new juce::DynamicObject();
    object->setProperty ("type", band.type);
    object->setProperty ("freq", band.freq);
    object->setProperty ("gainDb", band.gainDb);
    object->setProperty ("q", band.q);
    return object;
}

juce::String formatFloat (float value, int decimals)
{
    return juce::String (value, decimals);
}

float scaledGain (float gainDb, float displayedAmountPercent)
{
    return gainDb * amountDisplayToCorrectionScale (displayedAmountPercent);
}

std::array<Band, 6> averagedBandsForVoiceMeeter (const std::array<Band, bandsPerChannel>& bands)
{
    std::array<Band, 6> result {};

    for (int group = 0; group < 6; ++group)
    {
        const int start = (group * bandsPerChannel) / 6;
        const int end = ((group + 1) * bandsPerChannel) / 6;
        double logFrequencySum = 0.0;
        float gainSum = 0.0f;
        float qSum = 0.0f;
        const auto count = juce::jmax (1, end - start);

        for (int i = start; i < end; ++i)
        {
            logFrequencySum += std::log (bands[(size_t) i].freq);
            gainSum += bands[(size_t) i].gainDb;
            qSum += bands[(size_t) i].q;
        }

        auto& band = result[(size_t) group];
        band.freq = std::exp (logFrequencySum / (double) count);
        band.gainDb = gainSum / (float) count;
        band.q = qSum / (float) count;
    }

    return result;
}

bool readBandArray (const juce::var& value, std::array<Band, bandsPerChannel>& target)
{
    if (! value.isArray())
        return false;

    auto* array = value.getArray();
    if (array == nullptr || array->size() > bandsPerChannel)
        return false;

    auto freqs = fixedBandFrequencies();
    auto qs = adaptiveQs();

    for (int i = 0; i < bandsPerChannel; ++i)
    {
        target[(size_t) i].freq = freqs[(size_t) i];
        target[(size_t) i].q = qs[(size_t) i];
        target[(size_t) i].gainDb = 0.0f;
    }

    for (int i = 0; i < array->size(); ++i)
    {
        const auto& item = array->getReference (i);
        auto* object = item.getDynamicObject();
        if (object == nullptr)
            return false;

        auto& band = target[(size_t) i];
        band.type = object->getProperty ("type").toString();
        band.freq = juce::jlimit (lowHz, highHz, (double) object->getProperty ("freq"));
        band.gainDb = clampGain ((float) object->getProperty ("gainDb"));
        band.q = juce::jlimit (0.1f, 20.0f, (float) object->getProperty ("q"));
    }

    return true;
}
}

std::array<double, bandsPerChannel> fixedBandFrequencies()
{
    std::array<double, bandsPerChannel> result {};
    const auto ratio = std::pow (highHz / lowHz, 1.0 / (double) (bandsPerChannel - 1));

    for (int i = 0; i < bandsPerChannel; ++i)
        result[(size_t) i] = lowHz * std::pow (ratio, (double) i);

    return result;
}

float amountDisplayToCorrectionScale (float displayPercent)
{
    constexpr float maxDisplayPercent = 150.0f;
    constexpr float exponent = 3.9438f;
    const auto normalised = juce::jlimit (0.0f, 1.0f, displayPercent / maxDisplayPercent);
    return (maxDisplayPercent * std::pow (normalised, exponent)) / 100.0f;
}

std::array<float, bandsPerChannel> adaptiveQs()
{
    std::array<float, bandsPerChannel> result {};
    const auto ratio = std::pow (highHz / lowHz, 1.0 / (double) (bandsPerChannel - 1));
    const auto q = (float) (std::sqrt (ratio) / (ratio - 1.0));

    for (auto& value : result)
        value = juce::jlimit (0.25f, 6.0f, q);

    return result;
}

juce::String modeToString (ProfileMode mode)
{
    return mode == ProfileMode::stereoLinked ? "stereoLinked" : "dualMono";
}

ProfileMode modeFromString (const juce::String& text)
{
    return text.equalsIgnoreCase ("stereoLinked") ? ProfileMode::stereoLinked : ProfileMode::dualMono;
}

juce::Result loadProfileFromJson (const juce::File& file, Profile& profile)
{
    if (! file.existsAsFile())
        return juce::Result::fail ("Profile file does not exist");

    auto parsed = juce::JSON::parse (file);
    auto* root = parsed.getDynamicObject();
    if (root == nullptr)
        return juce::Result::fail ("Invalid JSON profile");

    if (! root->getProperty ("plugin").toString().equalsIgnoreCase ("drizza")
        || ! root->getProperty ("vendor").toString().equalsIgnoreCase ("reaperiani"))
        return juce::Result::fail ("This is not a drizza/reaperiani profile");

    profile.mode = modeFromString (root->getProperty ("mode").toString());
    profile.sampleRate = (double) root->getProperty ("sampleRate");

    if (auto* autoGain = root->getProperty ("autoGain").getDynamicObject())
    {
        profile.leftAutoGainDb = juce::jlimit (-maxCorrectionDb, 0.0f, (float) autoGain->getProperty ("leftGainDb"));
        profile.rightAutoGainDb = juce::jlimit (-maxCorrectionDb, 0.0f, (float) autoGain->getProperty ("rightGainDb"));
        profile.linkedAutoGainDb = juce::jlimit (-maxCorrectionDb, 0.0f, (float) autoGain->getProperty ("linkedGainDb"));
    }

    auto* channels = root->getProperty ("channels").getDynamicObject();
    if (channels == nullptr)
        return juce::Result::fail ("Profile has no channels object");

    if (! readBandArray (channels->getProperty ("left"), profile.left)
        || ! readBandArray (channels->getProperty ("right"), profile.right))
        return juce::Result::fail ("Invalid band arrays");

    return juce::Result::ok();
}

juce::Result saveProfileAsJson (const juce::File& file, const Profile& profile, int learnSeconds)
{
    auto* root = new juce::DynamicObject();
    root->setProperty ("plugin", "drizza");
    root->setProperty ("vendor", "reaperiani");
    root->setProperty ("version", 1);
    root->setProperty ("createdBy", "Drizza Calibrator");
    root->setProperty ("createdAt", juce::Time::getCurrentTime().toISO8601 (true));
    root->setProperty ("learnSeconds", learnSeconds);
    root->setProperty ("sampleRate", profile.sampleRate);
    root->setProperty ("mode", modeToString (profile.mode));
    root->setProperty ("target", "flat");
    root->setProperty ("bandsPerChannel", bandsPerChannel);
    root->setProperty ("maxCorrectionDb", maxCorrectionDb);

    auto* range = new juce::DynamicObject();
    range->setProperty ("low", lowHz);
    range->setProperty ("high", highHz);
    root->setProperty ("rangeHz", range);

    auto* autoGain = new juce::DynamicObject();
    autoGain->setProperty ("enabled", true);
    autoGain->setProperty ("safetyMarginDb", autoGainSafetyDb);
    autoGain->setProperty ("leftGainDb", profile.leftAutoGainDb);
    autoGain->setProperty ("rightGainDb", profile.rightAutoGainDb);
    autoGain->setProperty ("linkedGainDb", profile.linkedAutoGainDb);
    root->setProperty ("autoGain", autoGain);

    auto* channels = new juce::DynamicObject();
    juce::Array<juce::var> left;
    juce::Array<juce::var> right;

    for (const auto& band : profile.left)
        left.add (bandToVar (band));
    for (const auto& band : profile.right)
        right.add (bandToVar (band));

    channels->setProperty ("left", left);
    channels->setProperty ("right", right);
    root->setProperty ("channels", channels);

    return file.replaceWithText (juce::JSON::toString (juce::var (root), true))
        ? juce::Result::ok()
        : juce::Result::fail ("Could not write profile");
}

juce::Result saveProfileAsEqualizerApo (const juce::File& file, const Profile& profile, float displayedAmountPercent)
{
    juce::StringArray lines;
    const auto linked = profile.mode == ProfileMode::stereoLinked;
    const auto preamp = linked ? profile.linkedAutoGainDb : std::min (profile.leftAutoGainDb, profile.rightAutoGainDb);
    lines.add ("Preamp: " + formatFloat (scaledGain (preamp, displayedAmountPercent), 2) + " dB");

    auto addBand = [&lines, displayedAmountPercent] (int index, const Band& band, const char* prefix)
    {
        lines.add ("Filter " + juce::String (index) + ": ON PK Fc " + formatFloat ((float) band.freq, 1)
                   + " Hz Gain " + formatFloat (scaledGain (band.gainDb, displayedAmountPercent), 2)
                   + " dB Q " + formatFloat (band.q, 2)
                   + (prefix != nullptr ? juce::String (" # ") + prefix : juce::String()));
    };

    int index = 1;
    if (linked)
    {
        for (const auto& band : profile.left)
            addBand (index++, band, nullptr);
    }
    else
    {
        for (const auto& band : profile.left)
            addBand (index++, band, "left");
        for (const auto& band : profile.right)
            addBand (index++, band, "right");
    }

    return file.replaceWithText (lines.joinIntoString ("\n") + "\n")
        ? juce::Result::ok()
        : juce::Result::fail ("Could not write Equalizer APO preset");
}

juce::Result saveProfileAsVoiceMeeterBusEq (const juce::File& file, const Profile& profile, float displayedAmountPercent)
{
    juce::String xml;
    xml << "<?xml version=\"1.0\" encoding=\"utf-8\"?>\n";
    xml << "<VBAudioVoicemeeterBUSEQConfig>\n";
    xml << "<VoiceMeeterBUSEQ>\n";

    const auto leftBands = averagedBandsForVoiceMeeter (profile.left);
    const auto rightBands = profile.mode == ProfileMode::stereoLinked ? leftBands : averagedBandsForVoiceMeeter (profile.right);

    for (int channel = 1; channel <= 8; ++channel)
    {
        const auto& channelBands = (channel % 2) == 1 ? leftBands : rightBands;
        for (int cell = 1; cell <= 6; ++cell)
        {
            const auto& band = channelBands[(size_t) (cell - 1)];
            xml << "<Bus index=\"1\" channel=\"" << channel << "\" cell=\"" << cell
                << "\" EQon=\"1\" EQtype=\"0\" dblevel=\"" << formatFloat (scaledGain (band.gainDb, displayedAmountPercent), 2)
                << "\" freq=\"" << formatFloat ((float) band.freq, 2)
                << "\" Q=\"" << formatFloat (band.q, 2) << "\" />\n";
        }
    }

    xml << "</VoiceMeeterBUSEQ>\n";
    xml << "</VBAudioVoicemeeterBUSEQConfig>\n";

    return file.replaceWithText (xml)
        ? juce::Result::ok()
        : juce::Result::fail ("Could not write VoiceMeeter preset");
}

float calculatePeakBoostDb (const std::array<Band, bandsPerChannel>& bands, double sampleRate)
{
    float maxBoost = 0.0f;

    for (int i = 0; i < 2048; ++i)
    {
        const auto position = (double) i / 2047.0;
        const auto upperHz = effectiveHighHz (sampleRate);
        const auto frequency = lowHz * std::pow (upperHz / lowHz, position);
        double magnitude = 1.0;

        for (const auto& band : bands)
        {
            auto coeffs = juce::dsp::IIR::Coefficients<float>::makePeakFilter (sampleRate, juce::jmin (band.freq, effectiveHighHz (sampleRate)), band.q,
                                                                               juce::Decibels::decibelsToGain (band.gainDb));
            magnitude *= coeffs->getMagnitudeForFrequency (frequency, sampleRate);
        }

        maxBoost = std::max (maxBoost, juce::Decibels::gainToDecibels ((float) magnitude));
    }

    return maxBoost;
}

void updateAutoGain (Profile& profile)
{
    profile.leftAutoGainDb = juce::jlimit (-maxCorrectionDb, 0.0f, -calculatePeakBoostDb (profile.left, profile.sampleRate) - autoGainSafetyDb);
    profile.rightAutoGainDb = juce::jlimit (-maxCorrectionDb, 0.0f, -calculatePeakBoostDb (profile.right, profile.sampleRate) - autoGainSafetyDb);
    profile.linkedAutoGainDb = std::min (profile.leftAutoGainDb, profile.rightAutoGainDb);
}

void BrownNoiseGenerator::prepare (double newSampleRate)
{
    sampleRate = newSampleRate;
    brown = 0.0f;
    highPass.coefficients = juce::dsp::IIR::Coefficients<float>::makeHighPass (sampleRate, lowHz);
    lowPass.coefficients = juce::dsp::IIR::Coefficients<float>::makeLowPass (sampleRate, effectiveHighHz (sampleRate));
    highPass.reset();
    lowPass.reset();
}

float BrownNoiseGenerator::getNextSample()
{
    const auto white = random.nextFloat() * 2.0f - 1.0f;
    brown = juce::jlimit (-1.0f, 1.0f, brown + white * 0.025f);
    return lowPass.processSample (highPass.processSample (brown * 0.35f));
}

juce::Result writeBrownNoiseWav (const juce::File& file, double sampleRate)
{
    juce::WavAudioFormat format;
    std::unique_ptr<juce::FileOutputStream> stream (file.createOutputStream());
    if (stream == nullptr || ! stream->openedOk())
        return juce::Result::fail ("Could not create WAV file");

    std::unique_ptr<juce::AudioFormatWriter> writer (format.createWriterFor (stream.get(), sampleRate, 2, 24, {}, 0));
    if (writer == nullptr)
        return juce::Result::fail ("Could not create WAV writer");

    stream.release();

    const int samples = (int) std::round (sampleRate * 30.0);
    const int fadeSamples = (int) std::round (sampleRate * 0.2);
    juce::AudioBuffer<float> buffer (2, samples);
    BrownNoiseGenerator left;
    BrownNoiseGenerator right;
    left.prepare (sampleRate);
    right.prepare (sampleRate);

    float peak = 0.0f;
    for (int i = 0; i < samples; ++i)
    {
        const auto fadeIn = juce::jlimit (0.0f, 1.0f, (float) i / (float) fadeSamples);
        const auto fadeOut = juce::jlimit (0.0f, 1.0f, (float) (samples - i - 1) / (float) fadeSamples);
        const auto fade = std::min (fadeIn, fadeOut);
        const auto l = left.getNextSample() * fade;
        const auto r = right.getNextSample() * fade;
        buffer.setSample (0, i, l);
        buffer.setSample (1, i, r);
        peak = std::max (peak, std::max (std::abs (l), std::abs (r)));
    }

    if (peak > 0.0f)
        buffer.applyGain (juce::Decibels::decibelsToGain (-12.0f) / peak);

    return writer->writeFromAudioSampleBuffer (buffer, 0, samples)
        ? juce::Result::ok()
        : juce::Result::fail ("Could not write WAV data");
}

void SimpleProfileAnalyser::reset (double newSampleRate, int expectedSeconds, bool leftRightSequential)
{
    sampleRate = newSampleRate;
    sequential = leftRightSequential;
    monoSamples.clear();
    referenceSamples.clear();
    monoSamples.reserve ((size_t) (expectedSeconds * sampleRate));
    referenceSamples.reserve ((size_t) (expectedSeconds * sampleRate));
}

void SimpleProfileAnalyser::pushBlock (const juce::AudioBuffer<float>& input)
{
    const int channels = input.getNumChannels();
    if (channels == 0)
        return;

    for (int sample = 0; sample < input.getNumSamples(); ++sample)
    {
        float value = 0.0f;
        for (int channel = 0; channel < channels; ++channel)
            value += input.getSample (channel, sample);
        monoSamples.push_back (value / (float) channels);
    }
}

void SimpleProfileAnalyser::pushReferenceBlock (const juce::AudioBuffer<float>& reference)
{
    const int channels = reference.getNumChannels();
    if (channels == 0)
        return;

    for (int sample = 0; sample < reference.getNumSamples(); ++sample)
    {
        float value = 0.0f;
        for (int channel = 0; channel < channels; ++channel)
            value += reference.getSample (channel, sample);
        referenceSamples.push_back (value / (float) channels);
    }
}

Profile SimpleProfileAnalyser::makeProfile() const
{
    Profile profile;
    profile.sampleRate = sampleRate;
    auto freqs = fixedBandFrequencies();
    auto qs = adaptiveQs();

    for (int i = 0; i < bandsPerChannel; ++i)
    {
        profile.left[(size_t) i].freq = freqs[(size_t) i];
        profile.right[(size_t) i].freq = freqs[(size_t) i];
        profile.left[(size_t) i].q = qs[(size_t) i];
        profile.right[(size_t) i].q = qs[(size_t) i];
    }

    if (sequential && monoSamples.size() > 32)
    {
        const auto middle = monoSamples.size() / 2;
        std::vector<float> left (monoSamples.begin(), monoSamples.begin() + (ptrdiff_t) middle);
        std::vector<float> right (monoSamples.begin() + (ptrdiff_t) middle, monoSamples.end());

        std::vector<float> leftReference;
        std::vector<float> rightReference;
        const std::vector<float>* leftReferencePtr = nullptr;
        const std::vector<float>* rightReferencePtr = nullptr;
        if (referenceSamples.size() > 32)
        {
            const auto referenceMiddle = referenceSamples.size() / 2;
            leftReference.assign (referenceSamples.begin(), referenceSamples.begin() + (ptrdiff_t) referenceMiddle);
            rightReference.assign (referenceSamples.begin() + (ptrdiff_t) referenceMiddle, referenceSamples.end());
            leftReferencePtr = &leftReference;
            rightReferencePtr = &rightReference;
        }

        fillBandsFromSamples (profile.left, left, leftReferencePtr, sampleRate);
        fillBandsFromSamples (profile.right, right, rightReferencePtr, sampleRate);
        profile.mode = ProfileMode::dualMono;
    }
    else
    {
        const auto* referencePtr = referenceSamples.size() > 32 ? &referenceSamples : nullptr;
        fillBandsFromSamples (profile.left, monoSamples, referencePtr, sampleRate);
        profile.right = profile.left;
        profile.mode = ProfileMode::stereoLinked;
    }

    updateAutoGain (profile);
    return profile;
}

float SimpleProfileAnalyser::magnitudeAtFrequency (const std::vector<float>& samples, double sampleRate, double frequency)
{
    if (samples.empty())
        return 0.0f;

    const auto step = juce::MathConstants<double>::twoPi * frequency / sampleRate;
    double real = 0.0;
    double imag = 0.0;
    const auto stride = std::max<size_t> (1, samples.size() / (size_t) sampleRate / 20);

    for (size_t i = 0; i < samples.size(); i += stride)
    {
        const auto phase = step * (double) i;
        const auto window = 0.5 - 0.5 * std::cos (juce::MathConstants<double>::twoPi * (double) i / (double) samples.size());
        real += (double) samples[i] * window * std::cos (phase);
        imag -= (double) samples[i] * window * std::sin (phase);
    }

    return (float) std::sqrt (real * real + imag * imag);
}

float SimpleProfileAnalyser::bandMagnitudeDb (const std::vector<float>& samples, double sampleRate, double centreFrequency, double lowerFrequency, double upperFrequency)
{
    constexpr int probes = 15;
    double power = 0.0;

    for (int i = 0; i < probes; ++i)
    {
        const auto position = (double) i / (double) (probes - 1);
        const auto frequency = lowerFrequency * std::pow (upperFrequency / lowerFrequency, position);
        const auto magnitude = (double) magnitudeAtFrequency (samples, sampleRate, frequency);
        power += magnitude * magnitude;
    }

    power /= (double) probes;
    return juce::Decibels::gainToDecibels ((float) std::sqrt (power) + 1.0e-9f);
}

void SimpleProfileAnalyser::fillBandsFromSamples (std::array<Band, bandsPerChannel>& bands, const std::vector<float>& samples, const std::vector<float>* referenceSamples, double sampleRate)
{
    std::array<float, bandsPerChannel> responseDb {};
    std::array<bool, bandsPerChannel> validBand {};
    float averageDb = 0.0f;
    int validBands = 0;
    const auto analysisHighHz = effectiveHighHz (sampleRate);

    for (int i = 0; i < bandsPerChannel; ++i)
    {
        if (bands[(size_t) i].freq >= analysisHighHz)
            continue;

        const auto lower = i == 0
            ? lowHz
            : std::sqrt (bands[(size_t) (i - 1)].freq * bands[(size_t) i].freq);
        const auto upper = i == bandsPerChannel - 1
            ? analysisHighHz
            : std::sqrt (bands[(size_t) i].freq * bands[(size_t) (i + 1)].freq);
        const auto limitedLower = juce::jlimit (lowHz, analysisHighHz, lower);
        const auto limitedUpper = juce::jlimit (lowHz, analysisHighHz, upper);
        if (limitedUpper <= limitedLower)
            continue;

        const auto measuredDb = bandMagnitudeDb (samples, sampleRate, bands[(size_t) i].freq, limitedLower, limitedUpper);
        const auto referenceDb = referenceSamples != nullptr
            ? bandMagnitudeDb (*referenceSamples, sampleRate, bands[(size_t) i].freq, limitedLower, limitedUpper)
            : expectedBrownNoiseDb (bands[(size_t) i].freq, sampleRate);
        responseDb[(size_t) i] = measuredDb - referenceDb;
        averageDb += responseDb[(size_t) i];
        validBand[(size_t) i] = true;
        ++validBands;
    }

    if (validBands == 0)
        return;

    averageDb /= (float) validBands;

    for (int i = 0; i < bandsPerChannel; ++i)
    {
        if (! validBand[(size_t) i])
        {
            bands[(size_t) i].gainDb = 0.0f;
            continue;
        }

        const auto correction = averageDb - responseDb[(size_t) i];
        bands[(size_t) i].gainDb = clampGain (correction);
    }
}
}
