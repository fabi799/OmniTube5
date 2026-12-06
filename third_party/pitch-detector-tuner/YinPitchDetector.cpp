#include "YinPitchDetector.h"
#include "WindowedCorrelation.h"
#include <cmath>
#include <algorithm>

YinPitchDetector::YinPitchDetector(float threshold)
    : yinThreshold(threshold)
{
}

void YinPitchDetector::prepare(double sampleRate, float minFrequency, float maxFrequency,
                               int maxAnalysisSamples)
{
    currentSampleRate = sampleRate;

    minPeriod = std::max(2, static_cast<int>(sampleRate / maxFrequency));
    maxPeriod = static_cast<int>(sampleRate / minFrequency);

    bufferSize = maxPeriod * 2;

    differenceBuffer.assign(maxPeriod, 0.0f);
    cmndfBuffer.assign(maxPeriod, 0.0f);

    // Ver la nota equivalente en MpmPitchDetector::prepare: reservar por el
    // tamano real del analisis evita que el resize corra en el camino caliente.
    cumSq.assign(std::max(maxPeriod * 4 + 1, maxAnalysisSamples + 1), 0.0f);
}

void YinPitchDetector::difference(const float* buffer, int bufferLen)
{
    int halfLen = std::min(maxPeriod, bufferLen / 2);
    if (halfLen <= 0)
        return;

    if (static_cast<int>(cumSq.size()) < bufferLen + 1)
        cumSq.resize(bufferLen + 1, 0.0f);

    cumSq[0] = 0.0f;
    for (int i = 0; i < bufferLen; ++i)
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
        float dVal = (energy0 + energyTau) - 2.0f * acf;
        differenceBuffer[tau] = std::max(0.0f, dVal);
    }
}

void YinPitchDetector::cumulativeMeanNormalizedDifference()
{
    cmndfBuffer[0] = 1.0f;
    float runningSum = 0.0f;

    for (int tau = 1; tau < static_cast<int>(cmndfBuffer.size()); ++tau)
    {
        runningSum += differenceBuffer[tau];
        if (runningSum > 0.0f)
            cmndfBuffer[tau] = differenceBuffer[tau] * static_cast<float>(tau) / runningSum;
        else
            cmndfBuffer[tau] = 1.0f;
    }
}

int YinPitchDetector::absoluteThreshold()
{
    int tau;
    int size = static_cast<int>(cmndfBuffer.size());

    // 1. Buscar el primer valor por debajo del umbral a partir de minPeriod
    for (tau = minPeriod; tau < size; ++tau)
    {
        if (cmndfBuffer[tau] < yinThreshold)
        {
            while (tau + 1 < size && cmndfBuffer[tau + 1] < cmndfBuffer[tau])
            {
                tau++;
            }
            return tau;
        }
    }

    // 2. Si ninguno cruza el umbral estricto, buscar el mínimo global absoluto
    int bestTau = -1;
    float minVal = 1000.0f;
    for (tau = minPeriod; tau < size; ++tau)
    {
        if (cmndfBuffer[tau] < minVal)
        {
            minVal = cmndfBuffer[tau];
            bestTau = tau;
        }
    }

    if (minVal < 0.45f)
        return bestTau;

    return -1;
}

float YinPitchDetector::parabolicInterpolation(int tauEstimate)
{
    if (tauEstimate <= 0 || tauEstimate >= static_cast<int>(cmndfBuffer.size()) - 1)
        return static_cast<float>(tauEstimate);

    float s0 = cmndfBuffer[tauEstimate - 1];
    float s1 = cmndfBuffer[tauEstimate];
    float s2 = cmndfBuffer[tauEstimate + 1];

    float denominator = 2.0f * (2.0f * s1 - s0 - s2);
    if (std::abs(denominator) < 1e-6f)
        return static_cast<float>(tauEstimate);

    float delta = (s2 - s0) / denominator;
    return static_cast<float>(tauEstimate) + delta;
}

PitchResult YinPitchDetector::process(const float* audioBuffer, int numSamples)
{
    PitchResult result;
    if (audioBuffer == nullptr || numSamples < maxPeriod * 2)
        return result;

    difference(audioBuffer, numSamples);
    cumulativeMeanNormalizedDifference();
    int tauEstimate = absoluteThreshold();

    if (tauEstimate > 0)
    {
        float refinedTau = parabolicInterpolation(tauEstimate);
        if (refinedTau > 0.0f)
        {
            result.frequency = static_cast<float>(currentSampleRate) / refinedTau;
            float cmndfVal = (tauEstimate < static_cast<int>(cmndfBuffer.size())) ? cmndfBuffer[tauEstimate] : 1.0f;
            result.clarity = std::max(0.0f, 1.0f - cmndfVal);
            result.isPitched = (result.clarity >= 0.50f);
        }
    }

    return result;
}
