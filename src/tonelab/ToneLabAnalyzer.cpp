#include "tonelab/ToneLabAnalyzer.h"
#include "core/AudioMath.h"

#include <algorithm>
#include <cmath>
#include <complex>

namespace omnitube::tonelab
{
namespace
{
constexpr double kPi = 3.14159265358979323846;
constexpr double kTwoPi = 6.28318530717958647692;
constexpr float kFloorDb = -120.0f;

int sanitizeFftSize(int requested) noexcept
{
    if (requested <= 1024) return 1024;
    if (requested <= 2048) return 2048;
    if (requested <= 4096) return 4096;
    return 8192;
}

void radix2FftInPlace(std::vector<std::complex<double>>& data)
{
    const size_t n = data.size();
    if (n <= 1)
        return;

    // Bit-reversal permutation
    for (size_t i = 1, j = 0; i < n; ++i)
    {
        size_t bit = n >> 1;
        for (; j & bit; bit >>= 1)
            j ^= bit;
        j ^= bit;
        if (i < j)
            std::swap(data[i], data[j]);
    }

    // Cooley-Tukey butterflies
    for (size_t len = 2; len <= n; len <<= 1)
    {
        const double angle = -kTwoPi / static_cast<double>(len);
        const std::complex<double> wLen(std::cos(angle), std::sin(angle));
        for (size_t i = 0; i < n; i += len)
        {
            std::complex<double> w(1.0, 0.0);
            const size_t half = len >> 1;
            for (size_t j = 0; j < half; ++j)
            {
                const auto u = data[i + j];
                const auto v = data[i + j + half] * w;
                data[i + j] = u + v;
                data[i + j + half] = u - v;
                w *= wLen;
            }
        }
    }
}

float peakNearFrequencyDb(const SpectrumResult& spec, double targetHz, double halfWidthHz)
{
    float best = kFloorDb;
    const size_t count = std::min(spec.frequenciesHz.size(), spec.magnitudesDb.size());
    for (size_t i = 0; i < count; ++i)
    {
        if (std::abs(static_cast<double>(spec.frequenciesHz[i]) - targetHz) <= halfWidthHz)
            best = std::max(best, spec.magnitudesDb[i]);
    }
    return best;
}
} // namespace

SpectrumResult computeSpectrum(const float* samples,
                               int numSamples,
                               double sampleRate,
                               int requestedFftSize,
                               WindowType windowType)
{
    SpectrumResult res;
    res.sampleRate = (sampleRate > 0.0) ? sampleRate : 48000.0;
    res.fftSize = sanitizeFftSize(requestedFftSize);

    const int n = res.fftSize;
    const int numBins = n / 2 + 1;
    res.frequenciesHz.resize(static_cast<size_t>(numBins), 0.0f);
    res.magnitudesDb.assign(static_cast<size_t>(numBins), kFloorDb);

    for (int k = 0; k < numBins; ++k)
        res.frequenciesHz[static_cast<size_t>(k)] = static_cast<float>(static_cast<double>(k) * res.sampleRate / static_cast<double>(n));

    if (samples == nullptr || numSamples <= 0)
        return res;

    // Measure time-domain metrics on the active analysis slice (most recent N samples)
    const int startIdx = std::max(0, numSamples - n);
    const int copyCount = std::min(numSamples, n);
    const auto stats = math::measureBlockMetrics(samples + startIdx, copyCount);
    res.rmsDbfs = static_cast<float>(math::linearToDbfs(stats.rms));
    res.peakDbfs = static_cast<float>(math::linearToDbfs(stats.peak));
    res.clipped = stats.clipped;

    std::vector<std::complex<double>> fftBuf(static_cast<size_t>(n), { 0.0, 0.0 });
    double windowSum = 0.0;

    for (int i = 0; i < n; ++i)
    {
        const double x = (i < copyCount) ? static_cast<double>(samples[startIdx + i]) : 0.0;
        const double phase = kTwoPi * static_cast<double>(i) / static_cast<double>(n);
        double w = 1.0;
        if (windowType == WindowType::blackmanHarris)
        {
            w = 0.35875
              - 0.48829 * std::cos(phase)
              + 0.14128 * std::cos(2.0 * phase)
              - 0.01168 * std::cos(3.0 * phase);
        }
        else
        {
            // Periodic Hann window
            w = 0.5 * (1.0 - std::cos(phase));
        }

        windowSum += w;
        fftBuf[static_cast<size_t>(i)] = { std::isfinite(x) ? (x * w) : 0.0, 0.0 };
    }

    radix2FftInPlace(fftBuf);

    // Coherent-gain normalization: full-scale 1.0 sine wave -> 0.0 dBFS peak
    const double invHalfWindowSum = (windowSum > 1.0e-12) ? (2.0 / windowSum) : 1.0;

    double centroidNum = 0.0;
    double centroidDen = 0.0;
    std::array<double, 6> bandPower {};
    std::array<int, 6> bandCounts {};

    for (int k = 0; k < numBins; ++k)
    {
        double mag = std::abs(fftBuf[static_cast<size_t>(k)]) * invHalfWindowSum;
        if (k == 0 || k == n / 2)
            mag *= 0.5;

        const float db = (mag > 1.0e-6)
                             ? std::max(kFloorDb, static_cast<float>(20.0 * std::log10(mag)))
                             : kFloorDb;
        res.magnitudesDb[static_cast<size_t>(k)] = db;

        const double freq = static_cast<double>(res.frequenciesHz[static_cast<size_t>(k)]);
        if (k > 0 && db > res.peakMagnitudeDb)
        {
            res.peakMagnitudeDb = db;
            res.peakFrequencyHz = freq;
        }

        if (k > 0 && freq >= 20.0 && freq <= 20000.0)
        {
            const double pwr = mag * mag;
            centroidNum += freq * pwr;
            centroidDen += pwr;

            int bandIdx = 5;
            if (freq < 80.0) bandIdx = 0;
            else if (freq < 250.0) bandIdx = 1;
            else if (freq < 800.0) bandIdx = 2;
            else if (freq < 2500.0) bandIdx = 3;
            else if (freq < 6000.0) bandIdx = 4;
            bandPower[static_cast<size_t>(bandIdx)] += pwr;
            bandCounts[static_cast<size_t>(bandIdx)] += 1;
        }
    }

    if (centroidDen > 1.0e-18)
        res.spectralCentroidHz = centroidNum / centroidDen;

    for (size_t b = 0; b < 6; ++b)
    {
        if (bandCounts[b] > 0 && bandPower[b] > 1.0e-12)
        {
            const double rmsBand = std::sqrt(bandPower[b] * 0.5);
            res.bandEnergiesDb[b] = std::max(kFloorDb, static_cast<float>(20.0 * std::log10(rmsBand)));
        }
        else
        {
            res.bandEnergiesDb[b] = kFloorDb;
        }
    }

    return res;
}

NoiseAnalysisResult analyzeNoiseFloor(const SpectrumResult& spectrum)
{
    NoiseAnalysisResult out;
    out.clipped = spectrum.clipped;
    out.disclaimer = juce::String::fromUTF8(
        "Aviso: el espectro orienta sobre ruido de fondo y zumbido de red (50 Hz y armónicos), "
        "pero no constituye un diagnóstico eléctrico concluyente por sí solo (§15).");

    if (spectrum.magnitudesDb.empty())
        return out;

    // Median magnitude across 200 Hz - 10 kHz as robust broadband floor estimate
    std::vector<float> midBins;
    midBins.reserve(spectrum.magnitudesDb.size());
    for (size_t i = 0; i < spectrum.magnitudesDb.size(); ++i)
    {
        const float f = spectrum.frequenciesHz[i];
        if (f >= 200.0f && f <= 10000.0f)
            midBins.push_back(spectrum.magnitudesDb[i]);
    }
    if (!midBins.empty())
    {
        std::nth_element(midBins.begin(), midBins.begin() + static_cast<ptrdiff_t>(midBins.size() / 2), midBins.end());
        out.broadbandFloorDbfs = midBins[midBins.size() / 2];
    }

    const double binWidth = (spectrum.fftSize > 0) ? (spectrum.sampleRate / static_cast<double>(spectrum.fftSize)) : 12.0;
    const double tolHz = std::max(4.0, binWidth * 1.25);
    out.hum50HzDb = peakNearFrequencyDb(spectrum, 50.0, tolHz);
    out.hum100HzDb = peakNearFrequencyDb(spectrum, 100.0, tolHz);
    out.hum150HzDb = peakNearFrequencyDb(spectrum, 150.0, tolHz);
    out.hum200HzDb = peakNearFrequencyDb(spectrum, 200.0, tolHz);

    return out;
}

SustainAnalysisResult analyzeSustain(const float* samples,
                                     int numSamples,
                                     double sampleRate)
{
    SustainAnalysisResult res;
    const double sr = (sampleRate > 0.0) ? sampleRate : 48000.0;
    if (samples == nullptr || numSamples < static_cast<int>(sr * 0.05))
        return res;

    const int winSamples = std::max(64, static_cast<int>(sr * 0.020)); // 20 ms RMS windows
    const int hopSamples = std::max(32, winSamples / 2);               // 10 ms hop

    std::vector<float> envDb;
    for (int pos = 0; pos + winSamples <= numSamples; pos += hopSamples)
    {
        const auto m = math::measureBlockMetrics(samples + pos, winSamples);
        envDb.push_back(static_cast<float>(math::linearToDbfs(m.rms)));
    }

    if (envDb.size() < 4)
        return res;

    // Estimate noise floor from the quietest 15% of windows
    std::vector<float> sorted = envDb;
    std::sort(sorted.begin(), sorted.end());
    res.noiseFloorDbfs = sorted[sorted.size() / 7];

    auto peakIt = std::max_element(envDb.begin(), envDb.end());
    const size_t peakIdx = static_cast<size_t>(std::distance(envDb.begin(), peakIt));
    res.peakRmsDbfs = *peakIt;

    const float dynamicMargin = res.peakRmsDbfs - res.noiseFloorDbfs;
    if (res.peakRmsDbfs < -55.0f || dynamicMargin < 12.0f)
        return res;

    res.attackDetected = true;
    const double hopSec = static_cast<double>(hopSamples) / sr;

    for (size_t i = peakIdx; i < envDb.size(); ++i)
    {
        const float relDb = envDb[i] - res.peakRmsDbfs;
        res.decayCurveDb.push_back(relDb);

        const double dt = static_cast<double>(i - peakIdx) * hopSec;
        if (!res.hasMinus20Db && relDb <= -20.0f && dynamicMargin >= 23.0f)
        {
            res.hasMinus20Db = true;
            res.timeToMinus20DbSec = dt;
        }
        if (!res.hasMinus40Db && relDb <= -40.0f && dynamicMargin >= 43.0f)
        {
            res.hasMinus40Db = true;
            res.timeToMinus40DbSec = dt;
        }
    }

    return res;
}

OscilloscopeFrame captureTriggeredWaveform(const float* samples,
                                           int numSamples,
                                           int displaySamples)
{
    OscilloscopeFrame frame;
    const int outLen = std::clamp(displaySamples, 64, 4096);
    frame.samples.assign(static_cast<size_t>(outLen), 0.0f);

    if (samples == nullptr || numSamples <= 0)
        return frame;

    const auto stats = math::measureBlockMetrics(samples, numSamples);
    frame.rmsDbfs = static_cast<float>(math::linearToDbfs(stats.rms));
    frame.peakDbfs = static_cast<float>(math::linearToDbfs(stats.peak));
    frame.clipped = stats.clipped;

    // Search for a rising zero-crossing trigger in the first half so a full frame fits after it
    int triggerIdx = std::max(0, numSamples - outLen);
    const int searchEnd = std::max(1, numSamples - outLen);
    const float minTriggerSlope = std::max(0.002f, stats.peak * 0.05f);

    for (int i = std::max(1, searchEnd - outLen); i < searchEnd; ++i)
    {
        if (samples[i - 1] <= 0.0f && samples[i] > 0.0f && (samples[i] - samples[i - 1]) >= minTriggerSlope)
        {
            triggerIdx = i;
            frame.triggered = true;
            break;
        }
    }

    const int available = std::min(outLen, numSamples - triggerIdx);
    for (int i = 0; i < available; ++i)
        frame.samples[static_cast<size_t>(i)] = samples[triggerIdx + i];

    return frame;
}

PickupSnapshot createPickupSnapshot(const float* samples,
                                    int numSamples,
                                    double sampleRate,
                                    const juce::String& guitarName,
                                    const juce::String& pickupPosition,
                                    const juce::String& stringName,
                                    const juce::String& noteName,
                                    const juce::String& gainSetting,
                                    const juce::String& pluckPosition)
{
    PickupSnapshot snap;
    snap.guitarName = guitarName;
    snap.pickupPosition = pickupPosition;
    snap.stringName = stringName;
    snap.noteName = noteName;
    snap.gainSetting = gainSetting;
    snap.pluckPosition = pluckPosition;
    snap.label = pickupPosition + " (" + noteName + ")";

    snap.spectrum = computeSpectrum(samples, numSamples, sampleRate, 4096, WindowType::hann);
    const auto sustain = analyzeSustain(samples, numSamples, sampleRate);
    snap.sustainT20Sec = sustain.hasMinus20Db ? sustain.timeToMinus20DbSec : 0.0;

    // Level-matched spectral curve (normalized to -20 dBFS RMS for objective spectral balance comparison)
    const float offsetDb = (snap.spectrum.rmsDbfs > -90.0f) ? (-20.0f - snap.spectrum.rmsDbfs) : 0.0f;
    snap.levelMatchedMagnitudesDb.resize(snap.spectrum.magnitudesDb.size());
    for (size_t i = 0; i < snap.spectrum.magnitudesDb.size(); ++i)
        snap.levelMatchedMagnitudesDb[i] = std::clamp(snap.spectrum.magnitudesDb[i] + offsetDb, kFloorDb, 6.0f);

    return snap;
}

void SpectrumSmoother::reset()
{
    averagedDb.clear();
    peakHoldDb.clear();
}

void SpectrumSmoother::resetPeakHold()
{
    peakHoldDb = averagedDb;
}

void SpectrumSmoother::update(const SpectrumResult& incoming, float smoothingAlpha)
{
    const float alpha = std::clamp(smoothingAlpha, 0.05f, 1.0f);
    const size_t n = incoming.magnitudesDb.size();
    if (n == 0)
        return;

    if (averagedDb.size() != n)
    {
        averagedDb = incoming.magnitudesDb;
        peakHoldDb = incoming.magnitudesDb;
        return;
    }

    for (size_t i = 0; i < n; ++i)
    {
        averagedDb[i] = averagedDb[i] + alpha * (incoming.magnitudesDb[i] - averagedDb[i]);
        peakHoldDb[i] = std::max(peakHoldDb[i], incoming.magnitudesDb[i]);
    }
}
} // namespace omnitube::tonelab
