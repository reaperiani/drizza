#pragma once

#include "CalibratorProcessor.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_extra/juce_gui_extra.h>

#include <functional>

class DrizzaCalibratorEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit DrizzaCalibratorEditor (DrizzaCalibratorProcessor&);
    ~DrizzaCalibratorEditor() override = default;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void startCountdown();
    void exportWav();
    void exportProfile();
    void exportEqualizerApo();
    void exportVoiceMeeter();
    void runExport (const juce::File& file, const juce::String& label, std::function<juce::Result (const juce::File&)> exportFunction);
    bool isItalian() const;
    juce::String t (const juce::String& italian, const juce::String& english) const;

    DrizzaCalibratorProcessor& processor;
    juce::Label titleLabel;
    juce::Label instructionsLabel;
    juce::Label statusLabel;
    juce::Label meterLabel;
    juce::TextButton startButton;
    juce::TextButton exportWavButton;
    juce::TextButton exportProfileButton;
    juce::TextButton exportApoButton;
    juce::TextButton exportVoiceMeeterButton;
    juce::ToggleButton externalPlaybackToggle;
    juce::ToggleButton sequentialToggle;
    juce::ToggleButton proToggle;
    juce::Slider learnSecondsSlider;
    juce::Slider noiseLevelSlider;
    juce::ComboBox languageBox;
    juce::ComboBox smoothingBox;
    juce::ComboBox inputChannelBox;
    juce::ProgressBar progress;
    double progressValue = 0.0;
    int countdown = 0;
    bool countdownActive = false;
    bool exportActive = false;
    juce::String exportStatus;
    std::unique_ptr<juce::FileChooser> chooser;

    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ComboAttachment = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    std::unique_ptr<SliderAttachment> learnAttachment;
    std::unique_ptr<SliderAttachment> noiseLevelAttachment;
    std::unique_ptr<ComboAttachment> languageAttachment;
    std::unique_ptr<ComboAttachment> smoothingAttachment;
    std::unique_ptr<ComboAttachment> inputChannelAttachment;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DrizzaCalibratorEditor)
};
