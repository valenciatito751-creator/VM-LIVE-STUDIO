#pragma once
#include <juce_audio_devices/juce_audio_devices.h>
#include "AutoTune.h"
#include "Deck.h"

namespace vm
{
// Motor de audio. Sin dependencias de la interfaz grafica (reutilizable en VST3).
// Etapa 3: entrada de microfono -> monitor estereo, con medidores de pico.
class AudioEngine : public juce::AudioIODeviceCallback
{
public:
    AutoTune autoTune;

    AudioEngine()
    {
        formats.registerBasicFormats();
        readThread.startThread();                // lee los archivos fuera del hilo de audio
    }

    // --- Reproductores A (0) y B (1) ---
    Deck& deck (int i) noexcept                  { return decks[(size_t) i]; }
    bool loadTrack (int i, const juce::File& f)  { return deck (i).load (f, formats, readThread); }
    juce::String supportedFiles() const          { return formats.getWildcardForAllFormats(); }
    void setCrossfade (float x) noexcept         { crossfade.store (juce::jlimit (0.0f, 1.0f, x)); }  // 0 = A, 1 = B

    // --- Llamadas desde la interfaz (seguras entre hilos) ---
    void setMonitoring (bool on) noexcept        { monitoring.store (on); }
    bool isMonitoring() const noexcept           { return monitoring.load(); }
    void setMonitorGainDb (float db) noexcept    { gainDb.store (db); }

    // Devuelven el pico acumulado desde la ultima lectura y lo ponen a cero.
    float readInputPeak() noexcept               { return inputPeak.exchange (0.0f); }
    float readOutputPeak() noexcept              { return outputPeak.exchange (0.0f); }

    void prepare (double sampleRate, int blockSize = 512)
    {
        maxBlock = juce::jmax (1, blockSize);
        mixBuffer.setSize (2, maxBlock);
        scratch.setSize (2, maxBlock);
        for (auto& d : decks)
            d.prepare (maxBlock, sampleRate);
        gain.reset (sampleRate, 0.02);           // rampa de 20 ms: evita clics
        gain.setCurrentAndTargetValue (0.0f);
        autoTune.prepare (sampleRate);
    }

    void audioDeviceAboutToStart (juce::AudioIODevice* d) override
    {
        prepare (d->getCurrentSampleRate(), d->getCurrentBufferSizeSamples());
    }

    void audioDeviceStopped() override {}

    void audioDeviceIOCallbackWithContext (const float* const* in, int numIn,
                                           float* const* out, int numOut, int numSamples,
                                           const juce::AudioIODeviceCallbackContext&) override
    {
        juce::ScopedNoDenormals noDenormals;

        const float* mic = nullptr;              // primer canal de entrada activo
        for (int c = 0; c < numIn && mic == nullptr; ++c)
            mic = in[c];

        gain.setTargetValue (monitoring.load() ? juce::Decibels::decibelsToGain (gainDb.load(), -60.0f)
                                               : 0.0f);
        float inPk = 0.0f, outPk = 0.0f;
        const float angle = crossfade.load() * juce::MathConstants<float>::halfPi;
        const float crossA = std::cos (angle), crossB = std::sin (angle);   // potencia constante

        // Por trozos: el controlador puede pedir mas muestras de las anunciadas
        for (int start = 0; start < numSamples && maxBlock > 0; start += maxBlock)
        {
            const int num = juce::jmin (maxBlock, numSamples - start);
            mixBuffer.clear();
            decks[0].render (mixBuffer, scratch, num, crossA);
            decks[1].render (mixBuffer, scratch, num, crossB);

            for (int i = 0; i < num; ++i)
            {
                const float x = mic != nullptr ? mic[start + i] : 0.0f;
                const float voice = autoTune.process (x) * gain.getNextValue();
                const float left  = juce::jlimit (-1.0f, 1.0f, voice + mixBuffer.getSample (0, i));
                const float right = juce::jlimit (-1.0f, 1.0f, voice + mixBuffer.getSample (1, i));
                inPk  = juce::jmax (inPk,  std::abs (x));
                outPk = juce::jmax (outPk, std::abs (left), std::abs (right));

                for (int c = 0; c < numOut; ++c)
                    if (out[c] != nullptr)
                        out[c][start + i] = numOut == 1 ? 0.5f * (left + right) : (c % 2 == 0 ? left : right);
            }
        }

        storeMax (inputPeak, inPk);
        storeMax (outputPeak, outPk);
    }

private:
    static void storeMax (std::atomic<float>& target, float v) noexcept
    {
        auto old = target.load();
        while (v > old && ! target.compare_exchange_weak (old, v)) {}
    }

    juce::AudioFormatManager formats;
    juce::TimeSliceThread readThread { "lector de canciones" };   // debe vivir mas que los decks
    std::array<Deck, 2> decks;
    juce::AudioBuffer<float> mixBuffer, scratch;
    int maxBlock = 0;
    std::atomic<float> crossfade { 0.5f };

    std::atomic<bool>  monitoring { false };     // siempre arranca apagado (acople)
    std::atomic<float> gainDb { -6.0f };
    std::atomic<float> inputPeak { 0.0f }, outputPeak { 0.0f };
    juce::SmoothedValue<float> gain;
};
}
