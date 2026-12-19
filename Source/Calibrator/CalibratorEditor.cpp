#include "CalibratorEditor.h"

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

DrizzaCalibratorEditor::DrizzaCalibratorEditor (DrizzaCalibratorProcessor& p)
    : AudioProcessorEditor (&p), processor (p), progress (progressValue)
{
    setSize (620, 430);

    titleLabel.setText ("Drizza Calibrator", juce::dontSendNotification);
    titleLabel.setFont (juce::FontOptions (26.0f, juce::Font::bold));
    titleLabel.setColour (juce::Label::textColourId, darkGreen);
    addAndMakeVisible (titleLabel);

    for (auto* label : { &instructionsLabel, &statusLabel, &meterLabel })
        label->setColour (juce::Label::textColourId, darkGreen);

    for (auto* button : { &startButton, &exportWavButton, &exportProfileButton, &exportApoButton, &exportVoiceMeeterButton })
    {
        button->setColour (juce::TextButton::buttonColourId, green);
        button->setColour (juce::TextButton::buttonOnColourId, darkGreen);
        button->setColour (juce::TextButton::textColourOffId, cream);
        button->setColour (juce::TextButton::textColourOnId, cream);
    }

    for (auto* toggle : { &externalPlaybackToggle, &sequentialToggle, &proToggle })
        toggle->setColour (juce::ToggleButton::textColourId, darkGreen);

    startButton.onClick = [this] { startCountdown(); };
    exportWavButton.onClick = [this] { exportWav(); };
    exportProfileButton.onClick = [this] { exportProfile(); };
    exportApoButton.onClick = [this] { exportEqualizerApo(); };
    exportVoiceMeeterButton.onClick = [this] { exportVoiceMeeter(); };

    learnSecondsSlider.setSliderStyle (juce::Slider::LinearHorizontal);
    learnSecondsSlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 70, 22);
    learnSecondsSlider.setTextValueSuffix (" s");

    noiseLevelSlider.setSliderStyle (juce::Slider::LinearHorizontal);
    noiseLevelSlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 70, 22);
    noiseLevelSlider.setTextValueSuffix (" dBFS");

    for (auto* slider : { &learnSecondsSlider, &noiseLevelSlider })
    {
        slider->setColour (juce::Slider::thumbColourId, darkGreen);
        slider->setColour (juce::Slider::trackColourId, green);
        slider->setColour (juce::Slider::backgroundColourId, sand.darker (0.08f));
        slider->setColour (juce::Slider::textBoxTextColourId, darkGreen);
        slider->setColour (juce::Slider::textBoxBackgroundColourId, cream);
    }

    languageBox.addItem ("IT", 1);
    languageBox.addItem ("EN", 2);
    smoothingBox.addItem ("1/3", 1);
    smoothingBox.addItem ("1/6", 2);
    smoothingBox.addItem ("1/12", 3);
    inputChannelBox.addItem ("1+2", 1);
    inputChannelBox.addItem ("Input 1", 2);
    inputChannelBox.addItem ("Input 2", 3);
    proToggle.setToggleState (true, juce::dontSendNotification);

    std::array<juce::Component*, 17> components { &instructionsLabel, &statusLabel, &meterLabel, &startButton,
                                                   &exportWavButton, &exportProfileButton, &externalPlaybackToggle,
                                                   &exportApoButton, &exportVoiceMeeterButton,
                                                   &sequentialToggle, &proToggle, &learnSecondsSlider, &noiseLevelSlider,
                                                   &languageBox, &smoothingBox, &inputChannelBox, &progress };
    for (auto* c : components)
        addAndMakeVisible (c);

    learnAttachment = std::make_unique<SliderAttachment> (processor.getState(), "learnSeconds", learnSecondsSlider);
    noiseLevelAttachment = std::make_unique<SliderAttachment> (processor.getState(), "noiseLevel", noiseLevelSlider);
    languageAttachment = std::make_unique<ComboAttachment> (processor.getState(), "language", languageBox);
    smoothingAttachment = std::make_unique<ComboAttachment> (processor.getState(), "smoothing", smoothingBox);
    inputChannelAttachment = std::make_unique<ComboAttachment> (processor.getState(), "inputChannel", inputChannelBox);

    startTimerHz (10);
}

bool DrizzaCalibratorEditor::isItalian() const
{
    return processor.getState().getRawParameterValue ("language")->load() < 0.5f;
}

juce::String DrizzaCalibratorEditor::t (const juce::String& italian, const juce::String& english) const
{
    return isItalian() ? italian : english;
}

void DrizzaCalibratorEditor::paint (juce::Graphics& g)
{
    g.fillAll (cream);
    g.setColour (sand);
    g.fillRoundedRectangle (getLocalBounds().toFloat().reduced (12.0f), 10.0f);
    drawShadowText (g, "reaperiani", 430, 22, 150, 24, juce::Justification::centredRight);
    drawShadowText (g, t ("Learn", "Learn"), 34, 148, 80, 22, juce::Justification::centredLeft);

    if (proToggle.getToggleState())
    {
        drawShadowText (g, "Noise", 34, 188, 80, 22, juce::Justification::centredLeft);
        drawShadowText (g, "Input", 34, 228, 90, 22, juce::Justification::centredLeft);
        drawShadowText (g, "Smoothing", 250, 228, 90, 22, juce::Justification::centredLeft);
    }

    const auto meterBounds = juce::Rectangle<float> (30.0f, 304.0f, 540.0f, 12.0f);
    const auto inputDb = processor.getInputLevelDb();
    const auto normalised = juce::jlimit (0.0f, 1.0f, (inputDb + 60.0f) / 60.0f);
    const auto fill = meterBounds.withWidth (meterBounds.getWidth() * normalised);

    g.setColour (cream.darker (0.08f));
    g.fillRoundedRectangle (meterBounds, 4.0f);
    g.setColour (inputDb > -3.0f ? juce::Colour (0xffff4c4c) : inputDb > -12.0f ? juce::Colour (0xffffcc33) : green);
    g.fillRoundedRectangle (fill, 4.0f);
    g.setColour (darkGreen.withAlpha (0.35f));
    g.drawRoundedRectangle (meterBounds, 4.0f, 1.0f);
}

void DrizzaCalibratorEditor::resized()
{
    titleLabel.setBounds (30, 20, 260, 34);
    languageBox.setBounds (500, 58, 70, 24);
    instructionsLabel.setBounds (30, 64, 470, 50);
    statusLabel.setBounds (30, 112, 540, 24);
    learnSecondsSlider.setBounds (130, 144, 300, 30);
    startButton.setBounds (450, 144, 120, 30);
    progress.setBounds (30, 370, 540, 18);
    meterLabel.setBounds (30, 392, 540, 24);

    externalPlaybackToggle.setBounds (30, 332, 190, 24);
    sequentialToggle.setBounds (230, 332, 170, 24);
    proToggle.setBounds (430, 332, 120, 24);

    noiseLevelSlider.setBounds (130, 184, 300, 30);
    inputChannelBox.setBounds (130, 226, 100, 26);
    smoothingBox.setBounds (340, 226, 80, 26);
    exportWavButton.setBounds (30, 260, 130, 28);
    exportProfileButton.setBounds (170, 260, 130, 28);
    exportApoButton.setBounds (310, 260, 130, 28);
    exportVoiceMeeterButton.setBounds (450, 260, 130, 28);

    const auto showPro = proToggle.getToggleState();
    noiseLevelSlider.setVisible (showPro);
    inputChannelBox.setVisible (showPro);
    smoothingBox.setVisible (showPro);
}

void DrizzaCalibratorEditor::timerCallback()
{
    startButton.setButtonText (t ("Start learn", "Start learn"));
    exportWavButton.setButtonText (t ("Esporta WAV", "Export WAV"));
    exportProfileButton.setButtonText (t ("Esporta JSON", "Export JSON"));
    exportApoButton.setButtonText ("EQ APO");
    exportVoiceMeeterButton.setButtonText ("VoiceMeeter");
    externalPlaybackToggle.setButtonText (t ("Playback esterno", "External playback"));
    sequentialToggle.setButtonText (t ("Left poi Right", "Left then Right"));
    proToggle.setButtonText ("Pro");
    instructionsLabel.setText (t ("Muovi lentamente il microfono durante la misura. Countdown 5 secondi prima del learn.",
                                  "Move the microphone slowly during measurement. 5 second countdown before learn."),
                               juce::dontSendNotification);

    if (countdownActive)
    {
        statusLabel.setText (t ("Countdown: ", "Countdown: ") + juce::String (countdown), juce::dontSendNotification);
    }
    else if (exportActive)
    {
        statusLabel.setText (exportStatus, juce::dontSendNotification);
    }
    else
    {
        statusLabel.setText (processor.getStatusText(), juce::dontSendNotification);
    }

    progressValue = exportActive ? -1.0 : processor.isLearning() ? processor.getProgress() : 0.0;
    const auto exportsEnabled = ! exportActive;
    exportWavButton.setEnabled (exportsEnabled);
    exportProfileButton.setEnabled (exportsEnabled);
    exportApoButton.setEnabled (exportsEnabled);
    exportVoiceMeeterButton.setEnabled (exportsEnabled);
    auto meter = "Mic " + juce::String (processor.getInputLevelDb(), 1) + " dBFS";
    if (processor.getInputClippedAndClear())
        meter += t ("  CLIP INPUT", "  INPUT CLIP");
    meterLabel.setText (meter, juce::dontSendNotification);

    repaint();
    resized();
}

void DrizzaCalibratorEditor::startCountdown()
{
    if (processor.isLearning())
    {
        processor.stopLearning();
        return;
    }

    countdown = 5;
    countdownActive = true;
    juce::Timer::callAfterDelay (1000, [safe = juce::Component::SafePointer<DrizzaCalibratorEditor> (this)]
    {
        if (safe != nullptr)
        {
            safe->countdown = 4;
            juce::Timer::callAfterDelay (1000, [safe]
            {
                if (safe != nullptr)
                {
                    safe->countdown = 3;
                    juce::Timer::callAfterDelay (1000, [safe]
                    {
                        if (safe != nullptr)
                        {
                            safe->countdown = 2;
                            juce::Timer::callAfterDelay (1000, [safe]
                            {
                                if (safe != nullptr)
                                {
                                    safe->countdown = 1;
                                    juce::Timer::callAfterDelay (1000, [safe]
                                    {
                                        if (safe != nullptr)
                                        {
                                            safe->countdownActive = false;
                                            safe->processor.startLearning (safe->externalPlaybackToggle.getToggleState(),
                                                                           safe->sequentialToggle.getToggleState());
                                        }
                                    });
                                }
                            });
                        }
                    });
                }
            });
        }
    });
}

void DrizzaCalibratorEditor::exportWav()
{
    auto folder = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("reaperiani/drizza");
    folder.createDirectory();
    chooser = std::make_unique<juce::FileChooser> (t ("Esporta brown noise", "Export brown noise"),
                                                   folder.getChildFile ("drizza-brown-noise-30s.wav"), "*.wav");
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles,
                          [this] (const juce::FileChooser& fc)
                          {
                              auto file = fc.getResult();
                              if (file != juce::File())
                                  runExport (file, t ("Esporto WAV...", "Exporting WAV..."), [this] (const juce::File& target) { return processor.exportBrownNoise (target); });
                          });
}

void DrizzaCalibratorEditor::exportProfile()
{
    auto folder = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("reaperiani/drizza");
    folder.createDirectory();
    chooser = std::make_unique<juce::FileChooser> (t ("Esporta profilo drizza", "Export drizza profile"),
                                                   folder.getChildFile ("drizza-profile.json"), "*.json");
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles,
                          [this] (const juce::FileChooser& fc)
                          {
                              auto file = fc.getResult();
                              if (file != juce::File())
                                  runExport (file, t ("Esporto JSON...", "Exporting JSON..."), [this] (const juce::File& target) { return processor.exportProfile (target); });
                          });
}

void DrizzaCalibratorEditor::exportEqualizerApo()
{
    auto folder = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("reaperiani/drizza");
    folder.createDirectory();
    chooser = std::make_unique<juce::FileChooser> ("Export Equalizer APO",
                                                   folder.getChildFile ("drizza-equalizer-apo.txt"), "*.txt");
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles,
                          [this] (const juce::FileChooser& fc)
                          {
                              auto file = fc.getResult();
                              if (file != juce::File())
                                  runExport (file, "Exporting Equalizer APO...", [this] (const juce::File& target) { return processor.exportEqualizerApo (target); });
                          });
}

void DrizzaCalibratorEditor::exportVoiceMeeter()
{
    auto folder = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("reaperiani/drizza");
    folder.createDirectory();
    chooser = std::make_unique<juce::FileChooser> ("Export VoiceMeeter",
                                                   folder.getChildFile ("drizza-voicemeeter.xml"), "*.xml");
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles,
                          [this] (const juce::FileChooser& fc)
                          {
                              auto file = fc.getResult();
                              if (file != juce::File())
                                  runExport (file, "Exporting VoiceMeeter...", [this] (const juce::File& target) { return processor.exportVoiceMeeter (target); });
                          });
}

void DrizzaCalibratorEditor::runExport (const juce::File& file, const juce::String& label, std::function<juce::Result (const juce::File&)> exportFunction)
{
    exportActive = true;
    exportStatus = label;
    progressValue = -1.0;

    juce::Thread::launch ([safe = juce::Component::SafePointer<DrizzaCalibratorEditor> (this), file, exportFunction]
    {
        const auto result = exportFunction (file);
        juce::MessageManager::callAsync ([safe, result, name = file.getFileName()]
        {
            if (safe == nullptr)
                return;

            safe->exportActive = false;
            safe->progressValue = 0.0;
            safe->exportStatus = result.wasOk() ? "Exported: " + name : result.getErrorMessage();
            safe->processor.setStatusText (safe->exportStatus);
        });
    });
}
