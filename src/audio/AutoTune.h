#pragma once
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <vector>

namespace vm
{
// Auto-Tune para una sola voz. C++ puro, sin memoria dinamica en el hilo de audio.
// 1) detecta el tono (YIN sobre una copia a ~12 kHz)
// 2) elige la nota mas cercana de la escala
// 3) cambia el tono con una linea de retardo que salta periodos completos
class AutoTune
{
public:
    enum Scale { chromatic = 0, major, minor };

    // --- Seguras entre hilos ---
    void setEnabled (bool b) noexcept      { enabled.store (b); }
    void setKey (int k) noexcept           { key.store (((k % 12) + 12) % 12); }   // 0 = Do
    void setScale (int s) noexcept         { scale.store (s); }
    void setAmount (float a) noexcept      { amount.store (std::clamp (a, 0.0f, 1.0f)); }
    void setSpeedMs (float ms) noexcept    { speedMs.store (std::max (0.0f, ms)); }
    int detectedNote() const noexcept      { return shownNote.load(); }            // MIDI, -1 = sin voz
    int targetNote() const noexcept        { return shownTarget.load(); }

    // Llamar antes de iniciar el audio (reserva memoria).
    void prepare (double newSampleRate)
    {
        sampleRate = newSampleRate > 0 ? newSampleRate : 48000.0;
        ring.assign (16384, 0.0f);
        write = 0;

        decim = std::max (1, (int) std::lround (sampleRate / 12000.0));
        lowRate = sampleRate / decim;
        minLag = std::max (2, (int) (lowRate / 1000.0));
        maxLag = (int) (lowRate / 70.0);
        window = (int) (lowRate * 0.032);
        history.assign ((size_t) (window + maxLag + 1), 0.0f);
        frame = history;
        diff.assign ((size_t) maxLag + 2, 1.0f);
        histPos = decimCount = hopCount = 0;
        lp1 = lp2 = 0.0f;
        lpCoef = 1.0f - (float) std::exp (-2.0 * 3.14159265358979 * 2000.0 / sampleRate);

        period = sampleRate / 200.0;
        delay = oldDelay = minDelay;
        fadeLeft = 0;
        mix = 0.0f;
        correction = wanted = 0.0f;
        ratio = 1.0;
        lastTarget = -1;
        shownNote.store (-1);
        shownTarget.store (-1);
    }

    float process (float x) noexcept
    {
        if (ring.empty())
            return x;

        ring[(size_t) write] = x;
        analyse (x);

        // La correccion se acerca a la nota objetivo segun la velocidad elegida
        const double ms = speedMs.load();
        const float k = ms < 1.0 ? 1.0f : (float) (1.0 - std::exp (-1000.0 / (ms * sampleRate)));
        correction += (wanted - correction) * k;
        ratio = std::pow (2.0, (double) correction / 12.0);

        delay += 1.0 - ratio;
        if (fadeLeft > 0)
            oldDelay += 1.0 - ratio;
        else if (delay < minDelay)
            jump (delay + period);
        else if (delay > minDelay + period)
            jump (delay - period);

        float y = read (delay);
        if (fadeLeft > 0)
        {
            const float t = (float) fadeLeft / (float) fadeLength;
            y += (read (oldDelay) - y) * t;
            --fadeLeft;
        }
        write = (write + 1) & mask;

        // Mezcla suave al activar o desactivar
        const float goal = enabled.load() ? 1.0f : 0.0f;
        const float step = (float) (1.0 / (0.02 * sampleRate));
        mix = goal > mix ? std::min (goal, mix + step) : std::max (goal, mix - step);
        return x + (y - x) * mix;
    }

private:
    static constexpr int mask = 16383;
    static constexpr double minDelay = 64.0;

    void jump (double newDelay) noexcept
    {
        oldDelay = delay;
        delay = newDelay;
        fadeLength = fadeLeft = std::max (16, (int) (period * 0.5));
    }

    float read (double d) const noexcept
    {
        double pos = (double) write - std::max (1.0, d);
        if (pos < 0.0)
            pos += (double) ring.size();
        const int i = (int) pos;
        const float f = (float) (pos - i);
        return ring[(size_t) (i & mask)] * (1.0f - f) + ring[(size_t) ((i + 1) & mask)] * f;
    }

    void analyse (float x) noexcept
    {
        lp1 += (x - lp1) * lpCoef;
        lp2 += (lp1 - lp2) * lpCoef;
        if (++decimCount < decim)
            return;
        decimCount = 0;

        history[(size_t) histPos] = lp2;
        histPos = (histPos + 1) % (int) history.size();

        if (++hopCount < (int) (lowRate * 0.005))     // analiza cada 5 ms
            return;
        hopCount = 0;
        retarget (detectPeriod());
    }

    // YIN. Devuelve el periodo en muestras de baja frecuencia, o 0 si no hay tono.
    double detectPeriod() noexcept
    {
        const int size = (int) history.size();
        for (int i = 0; i < size; ++i)
            frame[(size_t) i] = history[(size_t) ((histPos + i) % size)];

        float energy = 0.0f;
        for (int i = 0; i < window; ++i)
            energy += frame[(size_t) (size - 1 - i)] * frame[(size_t) (size - 1 - i)];
        if (energy / (float) window < 1.0e-5f)        // menos de -50 dB: silencio
            return 0.0;

        float sum = 0.0f;
        diff[0] = 1.0f;
        for (int lag = 1; lag <= maxLag + 1; ++lag)
        {
            float d = 0.0f;
            for (int i = 0; i < window; ++i)
            {
                const int a = size - 1 - i;
                const int b = a - std::min (lag, maxLag);
                const float e = frame[(size_t) a] - frame[(size_t) b];
                d += e * e;
            }
            sum += d;
            diff[(size_t) lag] = sum > 0.0f ? d * (float) lag / sum : 1.0f;
        }

        for (int lag = minLag; lag < maxLag; ++lag)
        {
            if (diff[(size_t) lag] >= 0.15f)
                continue;
            while (lag + 1 < maxLag && diff[(size_t) lag + 1] < diff[(size_t) lag])
                ++lag;

            const float a = diff[(size_t) lag - 1], b = diff[(size_t) lag], c = diff[(size_t) lag + 1];
            const float den = a - 2.0f * b + c;
            return lag + (std::abs (den) > 1.0e-9f ? 0.5f * (a - c) / den : 0.0f);
        }
        return 0.0;
    }

    void retarget (double lowPeriod) noexcept
    {
        if (lowPeriod <= 0.0)
        {
            wanted = 0.0f;
            lastTarget = -1;
            shownNote.store (-1);
            shownTarget.store (-1);
            return;
        }

        period = lowPeriod * decim;
        const double note = 69.0 + 12.0 * std::log2 (lowRate / lowPeriod / 440.0);
        const int target = nearestInScale (note);

        // Histeresis: evita saltar entre dos notas cuando la voz esta en medio
        if (lastTarget < 0 || ! inScale (lastTarget)
            || std::abs (note - target) + 0.15 < std::abs (note - lastTarget))
            lastTarget = target;

        wanted = (float) (lastTarget - note) * amount.load();
        shownNote.store ((int) std::lround (note));
        shownTarget.store (lastTarget);
    }

    bool inScale (int note) const noexcept
    {
        static constexpr std::array<bool, 12> maj { 1,0,1,0,1,1,0,1,0,1,0,1 };
        static constexpr std::array<bool, 12> min { 1,0,1,1,0,1,0,1,1,0,1,0 };
        const int s = scale.load();
        const size_t degree = (size_t) (((note - key.load()) % 12 + 12) % 12);
        return s == major ? maj[degree] : s == minor ? min[degree] : true;
    }

    int nearestInScale (double note) const noexcept
    {
        const int base = (int) std::floor (note);
        int best = base;
        double bestDistance = 100.0;
        for (int n = base - 2; n <= base + 3; ++n)
            if (inScale (n) && std::abs (note - n) < bestDistance)
            {
                best = n;
                bestDistance = std::abs (note - n);
            }
        return best;
    }

    std::atomic<bool> enabled { false };
    std::atomic<int> key { 0 }, scale { chromatic }, shownNote { -1 }, shownTarget { -1 };
    std::atomic<float> amount { 1.0f }, speedMs { 20.0f };

    std::vector<float> ring, history, frame, diff;
    double sampleRate = 48000.0, lowRate = 12000.0, period = 240.0, delay = minDelay, oldDelay = minDelay, ratio = 1.0;
    int write = 0, decim = 4, decimCount = 0, hopCount = 0, histPos = 0;
    int minLag = 12, maxLag = 171, window = 384, fadeLeft = 0, fadeLength = 16, lastTarget = -1;
    float lp1 = 0.0f, lp2 = 0.0f, lpCoef = 0.2f, mix = 0.0f, correction = 0.0f, wanted = 0.0f;
};
}
