#pragma once
#include <juce_audio_devices/juce_audio_devices.h>
#include "AutoTune.h"

namespace vm
{
// Motor de audio. Sin dependencias de la interfaz grafica (reutilizable en VST3).
// Etapa 3: entrada de microfono -> monitor estereo, con medidores de pico.
class AudioEngine : public juce::AudioIODeviceCallback
{
public:
    AutoTune autoTune;

    // --- Llamadas desde la interfaz (seguras entre hilos) ---
    void setMonitoring (bool on) noexcept        { monitoring.store (on); }
    bool isMonitoring() const noexcept           { return monitoring.load(); }
    void setMonitorGainDb (float db) noexcept    { gainDb.store (db); }

    // Devuelven el pico acumulado desde la ultima lectura y lo ponen a cero.
    float readInputPeak() noexcept               { return inputPeak.exchange (0.0f); }
    float readOutputPeak() noexcept              { return outputPeak.exchange (0.0f); }

    void prepare (double sampleRate)
    {
        gain.reset (sampleRate, 0.02);           // rampa de 20 ms: evita clics
        gain.setCurrentAndTargetValue (0.0f);
        autoTune.prepare (sampleRate);
    }

    void audioDeviceAboutToStart (juce::AudioIODevice* d) override
    {
        prepare (d->getCurrentSampleRate());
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

        for (int i = 0; i < numSamples; ++i)
        {
            const float x = mic != nullptr ? mic[i] : 0.0f;
            const float y = juce::jlimit (-1.0f, 1.0f, autoTune.process (x) * gain.getNextValue());
            inPk  = juce::jmax (inPk,  std::abs (x));
            outPk = juce::jmax (outPk, std::abs (y));

            for (int c = 0; c < numOut; ++c)
                if (out[c] != nullptr)
                    out[c][i] = y;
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

    std::atomic<bool>  monitoring { false };     // siempre arranca apagado (acople)
    std::atomic<float> gainDb { -6.0f };
    std::atomic<float> inputPeak { 0.0f }, outputPeak { 0.0f };
    juce::SmoothedValue<float> gain;
};
}
