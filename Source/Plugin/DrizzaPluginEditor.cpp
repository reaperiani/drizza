#include "DrizzaPluginEditor.h"

namespace
{
const auto cream = juce::Colour (0xfffbf5dd);
const auto sand = juce::Colour (0xffe7e1b1);
const auto green = juce::Colour (0xff306d29);
const auto darkGreen = juce::Colour (0xff0d530e);

void drawShadowText (juce::Graphics& g, const juce::String& text, int x, int y, int width, int height, juce::Justification justification)
{
    g.setColour (juce::Colours::black.withAlpha (0.18f));
    g.drawText (text, x + 1, y + 1, width, height, justification);
    g.setColour (darkGreen.withAlpha (0.82f));
    g.drawText (text, x, y, width, height, justification);
}
}

DrizzaAudioProcessorEditor::DrizzaAudioProcessorEditor (DrizzaAudioProcessor& p)
    : AudioProcessorEditor (&p), processor (p)
{
    setSize (520, 300);

    titleLabel.setText ("drizza", juce::dontSendNotification);
    titleLabel.setFont (juce::FontOptions (28.0f, juce::Font::bold));
    titleLabel.setJustificationType (juce::Justification::centredLeft);
    titleLabel.setColour (juce::Label::textColourId, darkGreen);
    addAndMakeVisible (titleLabel);

    loadButton.onClick = [this] { loadProfileClicked(); };
    loadButton.setColour (juce::TextButton::buttonColourId, green);
    loadButton.setColour (juce::TextButton::textColourOffId, cream);
    addAndMakeVisible (loadButton);

    amountSlider.setSliderStyle (juce::Slider::LinearHorizontal);
    amountSlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 70, 22);
    amountSlider.setTextValueSuffix (" %");
    addAndMakeVisible (amountSlider);

    outputTrimSlider.setSliderStyle (juce::Slider::LinearHorizontal);
    outputTrimSlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 70, 22);
    outputTrimSlider.setTextValueSuffix (" dB");
    addAndMakeVisible (outputTrimSlider);

    for (auto* slider : { &amountSlider, &outputTrimSlider })
    {
        slider->setColour (juce::Slider::thumbColourId, darkGreen);
        slider->setColour (juce::Slider::trackColourId, green);
        slider->setColour (juce::Slider::backgroundColourId, sand.darker (0.08f));
        slider->setColour (juce::Slider::textBoxTextColourId, darkGreen);
        slider->setColour (juce::Slider::textBoxBackgroundColourId, cream);
    }

    modeBox.addItem ("Stereo Linked", 1);
    modeBox.addItem ("Dual Mono", 2);
    addAndMakeVisible (modeBox);

    addAndMakeVisible (bypassButton);
    addAndMakeVisible (statusLabel);
    addAndMakeVisible (meterLabel);
    addAndMakeVisible (autoGainLabel);

    bypassButton.setColour (juce::ToggleButton::textColourId, darkGreen);
    for (auto* label : { &statusLabel, &meterLabel, &autoGainLabel })
        label->setColour (juce::Label::textColourId, darkGreen);

    amountAttachment = std::make_unique<SliderAttachment> (processor.getState(), "amount", amountSlider);
    outputTrimAttachment = std::make_unique<SliderAttachment> (processor.getState(), "outputTrim", outputTrimSlider);
    bypassAttachment = std::make_unique<ButtonAttachment> (processor.getState(), "bypass", bypassButton);
    modeAttachment = std::make_unique<ComboAttachment> (processor.getState(), "mode", modeBox);

    startTimerHz (12);
}

void DrizzaAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (cream);
    g.setColour (sand);
    g.fillRoundedRectangle (getLocalBounds().toFloat().reduced (12.0f), 10.0f);
    drawShadowText (g, "reaperiani", 150, 18, 140, 30, juce::Justification::centredLeft);

    drawShadowText (g, "Amount", 32, 92, 120, 22, juce::Justification::centredLeft);
    drawShadowText (g, "Output Trim", 32, 132, 120, 22, juce::Justification::centredLeft);
    drawShadowText (g, "Mode", 32, 172, 120, 22, juce::Justification::centredLeft);
}

void DrizzaAudioProcessorEditor::resized()
{
    titleLabel.setBounds (28, 18, 150, 34);
    loadButton.setBounds (350, 24, 140, 28);
    statusLabel.setBounds (28, 58, 462, 24);
    amountSlider.setBounds (150, 88, 340, 30);
    outputTrimSlider.setBounds (150, 128, 340, 30);
    modeBox.setBounds (150, 170, 150, 26);
    bypassButton.setBounds (330, 170, 120, 26);
    autoGainLabel.setBounds (28, 214, 220, 24);
    meterLabel.setBounds (260, 214, 230, 24);
}

void DrizzaAudioProcessorEditor::timerCallback()
{
    statusLabel.setText (processor.getStatusText(), juce::dontSendNotification);
    autoGainLabel.setText ("Auto gain: " + juce::String (processor.getCurrentAutoGainDb(), 1) + " dB", juce::dontSendNotification);
    const auto clip = processor.hasClipped() ? "  CLIP" : "";
    meterLabel.setText ("In " + juce::String (processor.getInputLevelDb(), 1) + " dBFS  Out "
                        + juce::String (processor.getOutputLevelDb(), 1) + " dBFS" + clip,
                        juce::dontSendNotification);
}

void DrizzaAudioProcessorEditor::loadProfileClicked()
{
    auto start = processor.getLastProfilePath().isNotEmpty()
        ? juce::File (processor.getLastProfilePath()).getParentDirectory()
        : juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("reaperiani/drizza");

    chooser = std::make_unique<juce::FileChooser> ("Load drizza profile", start, "*.json");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [this] (const juce::FileChooser& fc)
                          {
                              auto file = fc.getResult();
                              if (file.existsAsFile())
                                  processor.loadProfile (file);
                          });
}
