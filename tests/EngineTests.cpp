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

    return failures == 0 ? 0 : 1;
}
