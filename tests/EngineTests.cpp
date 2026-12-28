#include "audio/AudioEngine.h"
#include <cstdio>

static int failures = 0;
static void check (bool ok, const char* what)
{
    std::printf ("%s  %s\n", ok ? "OK   " : "FALLO", what);
    if (! ok) ++failures;
}

int main()
{
    vm::AudioEngine e;
    e.prepare (48000.0);

    constexpr int n = 4800;
    std::vector<float> in (n, 0.5f), l (n, 1.0f), r (n, 1.0f);
    const float* ins[] { nullptr, in.data() };          // primer canal inactivo
    float* outs[] { l.data(), r.data() };
    auto run = [&] { e.audioDeviceIOCallbackWithContext (ins, 2, outs, 2, n, {}); };

    run();
    check (l[n - 1] == 0.0f && r[n - 1] == 0.0f, "monitor apagado: salida en silencio");
    check (std::abs (e.readInputPeak() - 0.5f) < 1.0e-6f, "medidor de entrada lee 0.5");

    e.setMonitorGainDb (0.0f);
    e.setMonitoring (true);
    run();
    check (l[0] < 0.01f, "sin salto brusco al activar (rampa)");
    check (std::abs (l[n - 1] - 0.5f) < 1.0e-4f && l[n - 1] == r[n - 1], "0 dB: entrada mono en ambos canales");

    e.setMonitorGainDb (12.0f);
    run();
    check (l[n - 1] == 1.0f, "la salida se limita a 0 dBFS");

    e.setMonitoring (false);
    run();
    check (l[n - 1] == 0.0f, "al apagar vuelve al silencio");

    // --- Auto-Tune: se mide la frecuencia de salida por cruces por cero ---
    auto tuned = [] (double sr, double hz, int key, int scale, bool on)
    {
        vm::AutoTune a;
        a.setKey (key);
        a.setScale (scale);
        a.setSpeedMs (10.0f);
        a.setEnabled (on);
        a.prepare (sr);
        const int total = (int) (sr * 3.0), from = (int) sr;
        float prev = 0.0f;
        double first = -1.0, last = -1.0;
        int count = 0;
        for (int i = 0; i < total; ++i)
        {
            const float y = a.process (0.5f * (float) std::sin (2.0 * 3.14159265358979 * hz * i / sr));
            if (i > from && prev < 0.0f && y >= 0.0f)
            {
                const double at = i - 1 + prev / (prev - y);
                if (first < 0) first = at; else ++count;
                last = at;
            }
            prev = y;
        }
        return count * sr / (last - first);
    };
    auto near = [] (double got, double want) { std::printf ("     %.2f Hz (esperado %.2f)\n", got, want);
                                               return std::abs (1200.0 * std::log2 (got / want)) < 10.0; };

    check (near (tuned (48000.0, 450.0, 0, 0, true), 440.0), "auto-tune: 450 Hz sube/baja a La (440)");
    check (near (tuned (44100.0, 215.0, 0, 0, true), 220.0), "auto-tune a 44.1 kHz: 215 Hz a 220");
    check (near (tuned (48000.0, 112.0, 0, 0, true), 110.0), "auto-tune en voz grave: 112 Hz a 110");
    check (near (tuned (96000.0, 887.0, 0, 0, true), 880.0), "auto-tune en voz aguda a 96 kHz");
    check (near (tuned (48000.0, 311.13, 0, 1, true), 293.66)
           || near (tuned (48000.0, 311.13, 0, 1, true), 329.63), "Do mayor: Re# pasa a Re o Mi");
    check (near (tuned (48000.0, 450.0, 0, 0, false), 450.0), "apagado no cambia el tono");

    return failures == 0 ? 0 : 1;
}
