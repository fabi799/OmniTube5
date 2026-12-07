#include "omnitabs/LocalAudioAligner.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace omnitube::omnitabs
{
namespace
{
// Computes rectified short-time energy flux envelope at 10 ms hop resolution.
std::vector<float> computeOnsetEnvelope(const float* samples,
                                        int numSamples,
                                        double sampleRate,
                                        double& outHopMs,
                                        const std::atomic<bool>* cancelFlag)
{
    const int hop = std::max(64, static_cast<int>(std::round(sampleRate * 0.010))); // 10 ms
    const int win = hop * 2;
    outHopMs = (static_cast<double>(hop) / sampleRate) * 1000.0;

    if (numSamples < win)
        return {};

    const int numFrames = (numSamples - win) / hop + 1;
    std::vector<float> energy(static_cast<size_t>(numFrames), 0.0f);

    for (int f = 0; f < numFrames; ++f)
    {
        if (cancelFlag != nullptr && cancelFlag->load(std::memory_order_relaxed))
            return {};

        const int start = f * hop;
        double sumSq = 0.0;
        for (int i = 0; i < win; ++i)
        {
            const double s = static_cast<double>(samples[start + i]);
            sumSq += s * s;
        }
        energy[static_cast<size_t>(f)] = static_cast<float>(std::sqrt(sumSq / static_cast<double>(win)));
    }

    std::vector<float> flux(static_cast<size_t>(numFrames), 0.0f);
    float maxFlux = 1e-6f;
    for (int f = 1; f < numFrames; ++f)
    {
        const float diff = energy[static_cast<size_t>(f)] - energy[static_cast<size_t>(f - 1)];
        flux[static_cast<size_t>(f)] = diff > 0.0f ? diff : 0.0f;
        maxFlux = std::max(maxFlux, flux[static_cast<size_t>(f)]);
    }

    for (auto& v : flux)
        v /= maxFlux;

    return flux;
}
} // namespace

AlignmentResult LocalAudioAligner::alignMonoSamples(const float* samples,
                                                    int numSamples,
                                                    double sampleRate,
                                                    const AlignmentRequest& request,
                                                    const std::atomic<bool>* cancelFlag)
{
    AlignmentResult res;
    if (samples == nullptr || numSamples <= 0 || sampleRate < 8000.0)
    {
        res.statusMessage = juce::String::fromUTF8("Audio local vacío o frecuencia de muestreo inválida.");
        return res;
    }

    const int barCount = std::clamp(request.barCount, 1, 2000);
    const double bpm = std::clamp(request.nominalTempoBpm, 30.0, 300.0);
    const int beatsPerBar = std::clamp(request.beatsPerBar, 1, 16);
    const int stride = std::max(1, request.anchorEveryNBars);

    double hopMs = 10.0;
    const auto flux = computeOnsetEnvelope(samples, numSamples, sampleRate, hopMs, cancelFlag);
    if (cancelFlag != nullptr && cancelFlag->load(std::memory_order_relaxed))
    {
        res.cancelled = true;
        res.statusMessage = juce::String::fromUTF8("Alineación cancelada por el usuario.");
        return res;
    }
    if (flux.size() < 8)
    {
        res.statusMessage = juce::String::fromUTF8("El audio es demasiado corto para detectar transitorios.");
        return res;
    }

    // 1. Detect initial lead-in offset (first strong onset >= 20% of peak flux)
    int firstOnsetFrame = 0;
    for (size_t i = 1; i < flux.size(); ++i)
    {
        if (flux[i] >= 0.20f)
        {
            firstOnsetFrame = static_cast<int>(i);
            break;
        }
    }
    const double leadInMs = static_cast<double>(firstOnsetFrame) * hopMs;
    res.estimatedLeadInMs = leadInMs;

    // 2. DP / DTW-constrained bar downbeat tracking around nominal bar spacing
    const double nominalBarMs = (60000.0 / bpm) * static_cast<double>(beatsPerBar);
    const double nominalBarFrames = nominalBarMs / hopMs;
    const double audioDurationMs = (static_cast<double>(numSamples) / sampleRate) * 1000.0;

    std::vector<int> anchorBars;
    for (int b = 0; b < barCount; b += stride)
    {
        const double expectedMs = leadInMs + static_cast<double>(b) * nominalBarMs;
        if (expectedMs > audioDurationMs + nominalBarMs * 0.5)
            break;
        anchorBars.push_back(b);
    }

    if (anchorBars.empty())
    {
        res.statusMessage = juce::String::fromUTF8("No se encontraron compases dentro de la duración del audio.");
        return res;
    }

    const int searchRadiusFrames = std::max(3, static_cast<int>(std::round(nominalBarFrames * 0.18)));
    double confidenceSum = 0.0;
    int prevFrame = firstOnsetFrame;

    for (size_t idx = 0; idx < anchorBars.size(); ++idx)
    {
        if (cancelFlag != nullptr && cancelFlag->load(std::memory_order_relaxed))
        {
            res.cancelled = true;
            res.candidatePoints.clear();
            res.statusMessage = juce::String::fromUTF8("Alineación cancelada.");
            return res;
        }

        const int barIdx = anchorBars[idx];
        int bestFrame = firstOnsetFrame;
        float bestScore = -1.0f;
        float bestFlux = 0.0f;

        if (idx == 0)
        {
            bestFrame = firstOnsetFrame;
            bestFlux = flux[static_cast<size_t>(std::clamp(bestFrame, 0, static_cast<int>(flux.size()) - 1))];
        }
        else
        {
            const int barDelta = barIdx - anchorBars[idx - 1];
            const int expectedFrame = prevFrame + static_cast<int>(std::round(static_cast<double>(barDelta) * nominalBarFrames));
            const int lo = std::max(prevFrame + 1, expectedFrame - searchRadiusFrames);
            const int hi = std::min(static_cast<int>(flux.size()) - 1, expectedFrame + searchRadiusFrames);

            if (lo > hi)
                break;

            for (int f = lo; f <= hi; ++f)
            {
                const float distNorm = static_cast<float>(std::abs(f - expectedFrame))
                                       / static_cast<float>(std::max(1, searchRadiusFrames));
                // Combine onset strength with smooth DTW tempo-continuity penalty
                const float score = flux[static_cast<size_t>(f)] - 0.35f * distNorm * distNorm;
                if (score > bestScore)
                {
                    bestScore = score;
                    bestFrame = f;
                    bestFlux = flux[static_cast<size_t>(f)];
                }
            }
        }

        prevFrame = bestFrame;
        SyncPoint pt;
        pt.barIndex = barIdx;
        pt.barPosition = 0.0;
        pt.barOccurrence = 0;
        pt.mediaTimeMs = std::max(0.0, static_cast<double>(bestFrame) * hopMs);
        pt.source = SyncPointSource::assistedAligner;
        pt.confidence = std::clamp(static_cast<double>(bestFlux), 0.15, 0.98);
        confidenceSum += pt.confidence;
        res.candidatePoints.push_back(pt);
    }

    res.ok = !res.candidatePoints.empty();
    res.averageConfidence = res.ok ? (confidenceSum / static_cast<double>(res.candidatePoints.size())) : 0.0;
    res.statusMessage = res.ok
        ? juce::String::fromUTF8("Propuesta heurística generada (") + juce::String(res.candidatePoints.size())
              + juce::String::fromUTF8(" puntos, confianza media ") + juce::String(static_cast<int>(std::round(res.averageConfidence * 100.0)))
              + juce::String::fromUTF8("%). Revisa y ajusta manualmente si es necesario.")
        : juce::String::fromUTF8("No se pudieron alinear compases.");
    return res;
}

AlignmentResult LocalAudioAligner::alignAudioFile(const AlignmentRequest& request,
                                                  const std::atomic<bool>* cancelFlag)
{
    AlignmentResult res;
    if (!request.localAudioFile.existsAsFile())
    {
        res.statusMessage = juce::String::fromUTF8("El archivo de audio local no existe.");
        return res;
    }

    juce::AudioFormatManager fm;
    fm.registerBasicFormats();

    std::unique_ptr<juce::AudioFormatReader> reader(fm.createReaderFor(request.localAudioFile));
    if (reader == nullptr)
    {
        res.statusMessage = juce::String::fromUTF8("Formato de audio local no soportado o corrupto.");
        return res;
    }

    // Cap analysis to first 12 minutes to keep memory bounded
    const int64_t maxSamples = static_cast<int64_t>(reader->sampleRate * 720.0);
    const int numSamples = static_cast<int>(std::min<int64_t>(reader->lengthInSamples, maxSamples));
    if (numSamples <= 0)
    {
        res.statusMessage = juce::String::fromUTF8("El archivo de audio local no contiene muestras.");
        return res;
    }

    const int channels = std::clamp(static_cast<int>(reader->numChannels), 1, 2);
    juce::AudioBuffer<float> buf(channels, numSamples);
    if (!reader->read(&buf, 0, numSamples, 0, true, channels > 1))
    {
        res.statusMessage = juce::String::fromUTF8("Error al decodificar el archivo de audio local.");
        return res;
    }

    std::vector<float> mono(static_cast<size_t>(numSamples), 0.0f);
    if (channels == 1)
    {
        const float* ch0 = buf.getReadPointer(0);
        std::copy(ch0, ch0 + numSamples, mono.begin());
    }
    else
    {
        const float* ch0 = buf.getReadPointer(0);
        const float* ch1 = buf.getReadPointer(1);
        for (int i = 0; i < numSamples; ++i)
            mono[static_cast<size_t>(i)] = 0.5f * (ch0[i] + ch1[i]);
    }

    return alignMonoSamples(mono.data(), numSamples, reader->sampleRate, request, cancelFlag);
}

} // namespace omnitube::omnitabs
