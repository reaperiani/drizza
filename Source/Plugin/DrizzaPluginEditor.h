#pragma once

#include "DrizzaPluginProcessor.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_extra/juce_gui_extra.h>

class DrizzaAudioProcessorEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit DrizzaAudioProcessorEditor (DrizzaAudioProcessor&);
    ~DrizzaAudioProcessorEditor() override = default;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void loadProfileClicked();

    DrizzaAudioProcessor& processor;
    juce::TextButton loadButton { "Load Profile" };
    juce::Slider amountSlider;
    juce::Slider outputTrimSlider;
    juce::ComboBox modeBox;
    juce::ToggleButton bypassButton { "Bypass" };
    juce::Label titleLabel;
    juce::Label statusLabel;
    juce::Label meterLabel;
    juce::Label autoGainLabel;
    std::unique_ptr<juce::FileChooser> chooser;

    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;
    using ComboAttachment = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    std::unique_ptr<SliderAttachment> amountAttachment;
    std::unique_ptr<SliderAttachment> outputTrimAttachment;
    std::unique_ptr<ButtonAttachment> bypassAttachment;
    std::unique_ptr<ComboAttachment> modeAttachment;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DrizzaAudioProcessorEditor)
};
