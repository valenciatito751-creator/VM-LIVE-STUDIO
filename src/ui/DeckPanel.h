#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "audio/AudioEngine.h"
#include "Theme.h"

namespace vm
{
// Controles de un reproductor.
class DeckPanel : public juce::Component
{
public:
    DeckPanel (AudioEngine& e, int deckIndex) : engine (e), index (deckIndex), deck (e.deck (deckIndex))
    {
        loadButton.setButtonText (juce::String ("CARGAR DECK ") + (index == 0 ? "A" : "B"));
        loadButton.onClick = [this] { chooseFile(); };
        playButton.onClick = [this] { deck.togglePlay(); };
        stopButton.setButtonText ("DETENER");
        stopButton.onClick = [this] { deck.stop(); };

        positionSlider.setSliderStyle (juce::Slider::LinearHorizontal);
        positionSlider.setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
        positionSlider.onValueChange = [this] { deck.setPosition (positionSlider.getValue()); };

        volumeSlider.setSliderStyle (juce::Slider::LinearHorizontal);
        volumeSlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 56, 22);
        volumeSlider.setRange (0.0, 100.0, 1.0);
        volumeSlider.setTextValueSuffix (" %");
        volumeSlider.onValueChange = [this] { deck.setVolume ((float) volumeSlider.getValue() / 100.0f); };
        volumeSlider.setValue (80.0, juce::sendNotificationSync);

        volumeLabel.setText ("Volumen", juce::dontSendNotification);
        nameLabel.setText (juce::String::fromUTF8 ("Sin canción"), juce::dontSendNotification);
        nameLabel.setJustificationType (juce::Justification::centred);
        timeLabel.setJustificationType (juce::Justification::centred);

        for (auto* c : std::initializer_list<juce::Component*> { &loadButton, &playButton, &stopButton, &positionSlider,
                                                                 &volumeSlider, &volumeLabel, &nameLabel, &timeLabel })
            addAndMakeVisible (c);
        refresh();
    }

    void refresh()
    {
        const bool loaded = deck.isLoaded();
        playButton.setButtonText (deck.isPlaying() ? "PAUSA" : "PLAY");
        playButton.setEnabled (loaded);
        stopButton.setEnabled (loaded);
        positionSlider.setEnabled (loaded);
        if (! positionSlider.isMouseButtonDown())
            positionSlider.setValue (deck.position(), juce::dontSendNotification);
        timeLabel.setText (clock (deck.position()) + " / " + clock (deck.length()), juce::dontSendNotification);
    }

    void resized() override
    {
        auto r = getLocalBounds();
        const int line = juce::jmin (34, r.getHeight() / 7);
        loadButton.setBounds (r.removeFromTop (line));
        nameLabel.setBounds (r.removeFromTop (line));
        positionSlider.setBounds (r.removeFromTop (line));
        timeLabel.setBounds (r.removeFromTop (line));
        auto buttons = r.removeFromTop (line);
        playButton.setBounds (buttons.removeFromLeft (buttons.getWidth() / 2).withTrimmedRight (3));
        stopButton.setBounds (buttons.withTrimmedLeft (3));
        r.removeFromTop (8);
        auto volume = r.removeFromTop (line);
        volumeLabel.setBounds (volume.removeFromLeft (72));
        volumeSlider.setBounds (volume);
    }

private:
    static juce::String clock (double seconds)
    {
        const int s = juce::jmax (0, (int) seconds);
        return juce::String (s / 60) + ":" + juce::String (s % 60).paddedLeft ('0', 2);
    }

    void chooseFile()
    {
        chooser = std::make_unique<juce::FileChooser> (juce::String::fromUTF8 ("Elige una canción"),
                      juce::File::getSpecialLocation (juce::File::userMusicDirectory),
                      engine.supportedFiles());
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [this] (const juce::FileChooser& fc)
        {
            const auto file = fc.getResult();
            if (file == juce::File())
                return;
            if (engine.loadTrack (index, file))
            {
                nameLabel.setText (deck.trackName(), juce::dontSendNotification);
                positionSlider.setRange (0.0, juce::jmax (0.1, deck.length()), 0.0);
            }
            else
                nameLabel.setText ("No se pudo abrir ese archivo", juce::dontSendNotification);
            refresh();
        });
    }

    AudioEngine& engine;
    const int index;
    Deck& deck;
    juce::TextButton loadButton, playButton, stopButton;
    juce::Slider positionSlider, volumeSlider;
    juce::Label nameLabel, timeLabel, volumeLabel;
    std::unique_ptr<juce::FileChooser> chooser;
};
}
