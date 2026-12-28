#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "audio/AudioEngine.h"
#include "LevelMeter.h"
#include "DeckPanel.h"

namespace vm
{
class MainComponent : public juce::Component, private juce::Timer
{
public:
    MainComponent();
    ~MainComponent() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    struct Panel { juce::String title; int stage; juce::Rectangle<int> area {}; };

    void timerCallback() override;
    void openAudio();
    void preferLowLatencyDriver();
    void saveSettings();
    void showAudioSettings();
    void setupAutoTune();

    juce::ApplicationProperties properties;
    juce::AudioDeviceManager devices;
    AudioEngine engine;

    juce::TextButton settingsButton, monitorButton;
    juce::Slider monitorFader;
    juce::Label status, monitorLabel;
    LevelMeter inputMeter, outputMeter;
    std::vector<Panel> panels;
    juce::Rectangle<int> monitorArea, tuneArea, deckArea;

    DeckPanel deckA { engine, 0 }, deckB { engine, 1 };
    juce::Slider crossfader;
    juce::Label crossLabel;

    juce::TextButton tuneButton;
    juce::ComboBox keyBox, scaleBox;
    juce::Slider amountSlider, speedSlider;
    juce::Label amountLabel, speedLabel, noteLabel;
    juce::String audioError;
};
}
