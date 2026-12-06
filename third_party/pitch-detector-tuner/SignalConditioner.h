#pragma once

#include <vector>
#include <cmath>
#include <algorithm>

/**
 * @brief Universal pre-processing conditioner for guitar and bass signals.
 * - 18 Hz High-Pass filter: preserves sub-bass B0 fundamental without phase cancellation.
 * - 1000 Hz smooth Low-Pass filter: attenuates high harmonics and fret buzz while preserving guitar range.
 * - Dynamic AGC: block-level peak normalization with adaptive boost up to +41 dB (120x) for low pickups/decay notes.
 * - Noise Floor Gate at -66 dBFS to reject room and converter hiss.
 *
 * POR QUE EXISTE EL CEBADO
 * ------------------------
 * Los dos filtros guardan estado entre llamadas, pero cada frame que analiza el
 * afinador empieza en un punto distinto del anillo: el estado que quedo de la
 * vez anterior corresponde a audio que NO es contiguo con el que viene ahora.
 * Eso arranca cada frame con un transitorio de filtro, justo en la ventana que
 * la autocorrelacion va a mirar.
 *
 * El pasaaltos esta en 18 Hz, o sea una constante de tiempo de 8,8 ms: unas 424
 * muestras a 48 kHz, y hacen falta cuatro o cinco constantes para que se
 * asiente. No es un detalle: es un corrimiento lento de la linea de base al
 * principio de la ventana, y la autocorrelacion a periodos largos -- que es
 * justo donde busca las notas graves -- lo ve.
 *
 * La solucion es cebar: se resetean los filtros, se les da un tramo de audio
 * ANTERIOR a la ventana para que se asienten, y recien despues empieza lo que
 * se analiza. Con un anillo de 65536 muestras ese tramo sale gratis.
 */
class SignalConditioner
{
public:
    SignalConditioner() = default;

    /** Muestras de cebado recomendadas: cinco constantes de tiempo del
        pasaaltos de 18 Hz, redondeado a potencia de dos. */
    static int recommendedWarmup(double sampleRate)
    {
        const int cinco = static_cast<int>(5.0 * sampleRate / (2.0 * 3.14159265358979323846 * 18.0));
        int n = 1;
        while (n < cinco) n <<= 1;
        return n;
    }

    void reset()
    {
        hpPrevIn = 0.0f;
        hpPrevOut = 0.0f;
        lpPrevOut = 0.0f;
    }

    void prepare(double sampleRate)
    {
        currentSampleRate = sampleRate;
        
        // High-Pass at 18 Hz (B0 fundamental is ~30.87 Hz)
        float hpCutoff = 18.0f;
        float hpW = 2.0f * 3.14159265358979323846f * hpCutoff / static_cast<float>(sampleRate);
        hpAlpha = 1.0f / (1.0f + hpW);
        hpPrevIn = 0.0f;
        hpPrevOut = 0.0f;

        // Smooth Low-Pass at 1000 Hz
        float lpCutoff = 1000.0f;
        float lpW = 2.0f * 3.14159265358979323846f * lpCutoff / static_cast<float>(sampleRate);
        lpAlpha = lpW / (1.0f + lpW);
        lpPrevOut = 0.0f;
    }

    bool processAndNormalize(const float* inBuffer, float* outBuffer, int numSamples,
                             int warmupSamples = 0)
    {
        if (inBuffer == nullptr || outBuffer == nullptr || numSamples <= 0)
            return false;

        warmupSamples = std::max(0, std::min(warmupSamples, numSamples - 1));

        // Estado limpio: el que quedo del frame anterior corresponde a audio
        // que no es contiguo con este. El cebado se encarga de asentarlo.
        reset();

        float maxPeak = 0.0f;
        float sumSq = 0.0f;

        for (int i = 0; i < numSamples; ++i)
        {
            float sample = inBuffer[i];

            // HP 18 Hz
            float hpOut = hpAlpha * (hpPrevOut + sample - hpPrevIn);
            hpPrevIn = sample;
            hpPrevOut = (std::abs(hpOut) > 1e-15f) ? hpOut : 0.0f;

            // LP 1000 Hz
            float lpOut = lpPrevOut + lpAlpha * (hpOut - lpPrevOut);
            lpPrevOut = (std::abs(lpOut) > 1e-15f) ? lpOut : 0.0f;

            outBuffer[i] = lpOut;

            // El tramo de cebado se filtra pero no se mide: sus muestras son
            // transitorio de filtro, no senal.
            if (i < warmupSamples)
                continue;

            float absVal = std::abs(lpOut);
            if (absVal > maxPeak)
                maxPeak = absVal;

            sumSq += lpOut * lpOut;
        }

        const int analizadas = numSamples - warmupSamples;
        float rms = std::sqrt(sumSq / static_cast<float>(analizadas));

        constexpr float noiseFloorRMS = 0.0004f;
        constexpr float noiseFloorPeak = 0.0008f;

        if (rms < noiseFloorRMS || maxPeak < noiseFloorPeak)
            return false;

        constexpr float targetPeak = 0.85f;
        constexpr float maxBoostGain = 120.0f;
        
        float gain = targetPeak / maxPeak;
        if (gain > maxBoostGain)
            gain = maxBoostGain;

        for (int i = 0; i < numSamples; ++i)
        {
            outBuffer[i] *= gain;
        }

        return true;
    }

private:
    double currentSampleRate = 44100.0;
    
    float hpAlpha = 0.0f;
    float hpPrevIn = 0.0f;
    float hpPrevOut = 0.0f;

    float lpAlpha = 0.0f;
    float lpPrevOut = 0.0f;
};
