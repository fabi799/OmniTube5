#include "MpmPitchDetector.h"
#include "WindowedCorrelation.h"
#include <cmath>
#include <algorithm>

MpmPitchDetector::MpmPitchDetector(float clarityThreshold)
    : clarityCutoff(clarityThreshold)
{
}

void MpmPitchDetector::prepare(double sampleRate, float minFrequency, float maxFrequency,
                               int maxAnalysisSamples)
{
    currentSampleRate = sampleRate;
    minPeriod = std::max(2, static_cast<int>(sampleRate / maxFrequency));
    maxPeriod = static_cast<int>(sampleRate / minFrequency);

    nsdfBuffer.assign(maxPeriod, 0.0f);

    // El acumulado de energia necesita numSamples+1 posiciones. Antes se
    // reservaba maxPeriod*4+1 = 7681 y se le pasaban 8192 muestras, asi que el
    // resize de calculateNSDF corria SIEMPRE en la primera llamada: una
    // reserva de memoria en el camino caliente del worker. Ahora se reserva
    // por el tamano real del analisis.
    cumSq.assign(std::max(maxPeriod * 4 + 1, maxAnalysisSamples + 1), 0.0f);
    maxPositions.reserve(64);
    periodEstimates.reserve(64);
    ampEstimates.reserve(64);
}

void MpmPitchDetector::calculateNSDF(const float* buffer, int numSamples)
{
    int halfLen = std::min(maxPeriod, numSamples / 2);
    if (halfLen <= 0)
        return;

    if (static_cast<int>(cumSq.size()) < numSamples + 1)
        cumSq.resize(numSamples + 1, 0.0f);

    cumSq[0] = 0.0f;
    for (int i = 0; i < numSamples; ++i)
    {
        cumSq[i + 1] = cumSq[i] + buffer[i] * buffer[i];
    }

    float energy0 = cumSq[halfLen] - cumSq[0];

    for (int tau = 0; tau < halfLen; ++tau)
    {
        // Ocho acumuladores en vez de uno: rompe la cadena de dependencia y
        // deja que el bucle se vectorice. Ver WindowedCorrelation.h.
        const float acf = dsp_util::windowedDotProduct(buffer, buffer + tau, halfLen);

        float energyTau = cumSq[tau + halfLen] - cumSq[tau];
        float divisorM = energy0 + energyTau;

        if (divisorM > 1e-6f)
            nsdfBuffer[tau] = 2.0f * acf / divisorM;
        else
            nsdfBuffer[tau] = 0.0f;
    }
}

float MpmPitchDetector::parabolicInterpolation(int peakIndex, float& outAmp)
{
    if (peakIndex <= 0 || peakIndex >= static_cast<int>(nsdfBuffer.size()) - 1)
    {
        outAmp = nsdfBuffer[peakIndex];
        return static_cast<float>(peakIndex);
    }

    float alpha = nsdfBuffer[peakIndex - 1];
    float beta  = nsdfBuffer[peakIndex];
    float gamma = nsdfBuffer[peakIndex + 1];

    float denominator = 2.0f * (2.0f * beta - alpha - gamma);
    if (std::abs(denominator) < 1e-6f)
    {
        outAmp = beta;
        return static_cast<float>(peakIndex);
    }

    float delta = (gamma - alpha) / denominator;
    outAmp = beta + 0.25f * (gamma - alpha) * delta;
    return static_cast<float>(peakIndex) + delta;
}

void MpmPitchDetector::findPeaks()
{
    maxPositions.clear();
    int size = static_cast<int>(nsdfBuffer.size());
    int pos = 0; // Start at tau=0 to skip only the central lobe (fixes octave skip near maxFrequency)

    // Buscar cruce por cero positivo
    while (pos < size && nsdfBuffer[pos] > 0.0f)
        pos++;

    while (pos < size)
    {
        // Avanzar hasta siguiente cruce positivo
        while (pos < size && nsdfBuffer[pos] <= 0.0f)
            pos++;

        if (pos >= size) break;

        // Buscar el máximo en este lóbulo positivo
        int peakPos = pos;
        while (pos < size && nsdfBuffer[pos] > 0.0f)
        {
            if (nsdfBuffer[pos] > nsdfBuffer[peakPos])
                peakPos = pos;
            pos++;
        }

        if (peakPos > minPeriod && peakPos < size - 1)
            maxPositions.push_back(peakPos);
    }
}

PitchResult MpmPitchDetector::process(const float* audioBuffer, int numSamples)
{
    PitchResult result;
    if (audioBuffer == nullptr || numSamples < maxPeriod * 2)
        return result;

    calculateNSDF(audioBuffer, numSamples);
    findPeaks();

    if (maxPositions.empty())
        return result;

    periodEstimates.clear();
    ampEstimates.clear();

    float highestAmp = 0.0f;
    for (int peakPos : maxPositions)
    {
        float amp = 0.0f;
        float period = parabolicInterpolation(peakPos, amp);
        periodEstimates.push_back(period);
        ampEstimates.push_back(amp);
        if (amp > highestAmp)
            highestAmp = amp;
    }

    result.clarity = highestAmp;

    // Umbral de claridad MPM (k * highestAmp)
    float threshold = highestAmp * clarityCutoff;
    for (size_t i = 0; i < periodEstimates.size(); ++i)
    {
        if (ampEstimates[i] >= threshold && periodEstimates[i] > 0.0f)
        {
            result.frequency = static_cast<float>(currentSampleRate) / periodEstimates[i];
            result.isPitched = (result.clarity >= 0.65f);
            break;
        }
    }

    return result;
}
