#pragma once
#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_audio_formats/juce_audio_formats.h>

namespace vm
{
// Un reproductor. load/play/stop se llaman desde la interfaz; render desde el hilo de audio.
class Deck
{
public:
    ~Deck() { transport.setSource (nullptr); }

    bool load (const juce::File& file, juce::AudioFormatManager& formats, juce::TimeSliceThread& readThread)
    {
        std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));
        if (reader == nullptr)
            return false;                        // formato no reconocido: se conserva la anterior

        const double fileRate = reader->sampleRate;
        auto next = std::make_unique<juce::AudioFormatReaderSource> (reader.release(), true);
        transport.stop();
        transport.setSource (next.get(), 32768, &readThread, fileRate);   // remuestrea si hace falta
        source = std::move (next);
        name = file.getFileNameWithoutExtension();
        return true;
    }

    void togglePlay()
    {
        if (transport.isPlaying())
            return transport.stop();             // pausa: conserva la posicion
        if (transport.hasStreamFinished())
            transport.setPosition (0.0);
        transport.start();
    }

    void stop()                                 { transport.stop(); transport.setPosition (0.0); }
    bool isLoaded() const                       { return source != nullptr; }
    bool isPlaying() const                      { return transport.isPlaying(); }
    double position() const                     { return transport.getCurrentPosition(); }
    double length() const                       { return transport.getLengthInSeconds(); }
    void setPosition (double seconds)           { transport.setPosition (seconds); }
    const juce::String& trackName() const       { return name; }

    void setVolume (float v) noexcept           { volume.store (v); }

    void prepare (int blockSize, double sampleRate)
    {
        transport.prepareToPlay (blockSize, sampleRate);
        gain.reset (sampleRate, 0.02);
        gain.setCurrentAndTargetValue (volume.load());
    }

    // Suma este reproductor a 'mix'. 'scratch' es memoria de trabajo ya reservada.
    void render (juce::AudioBuffer<float>& mix, juce::AudioBuffer<float>& scratch, int num, float crossGain) noexcept
    {
        juce::AudioSourceChannelInfo info (&scratch, 0, num);
        transport.getNextAudioBlock (info);
        gain.setTargetValue (volume.load() * crossGain);

        for (int i = 0; i < num; ++i)
        {
            const float g = gain.getNextValue();
            for (int c = 0; c < 2; ++c)
                mix.addSample (c, i, scratch.getSample (c, i) * g);
        }
    }

private:
    std::unique_ptr<juce::AudioFormatReaderSource> source;
    juce::AudioTransportSource transport;
    juce::SmoothedValue<float> gain;
    std::atomic<float> volume { 0.8f };
    juce::String name;
};
}
