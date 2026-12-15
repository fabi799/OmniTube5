#include "tuner/OmniTuneEngine.h"
#include "core/AudioMath.h"

#include <algorithm>
#include <cmath>
#include <numeric>

namespace omnitube::tuner
{
OmniTuneEngine::OmniTuneEngine()
{
    prepare(48000.0);
}

void OmniTuneEngine::prepare(double sampleRate)
{
    currentSampleRate = (sampleRate > 0.0) ? sampleRate : 48000.0;
    warmupSamples = SignalConditioner::recommendedWarmup(currentSampleRate);
    analysisWindowSamples = kAnalysisWindowSamples;

    conditioner.prepare(currentSampleRate);
    // Cover 25 Hz (below B0 30.87 Hz) to 1600 Hz (above 1500 Hz §10.3 requirement)
    yinDetector.prepare(currentSampleRate, 25.0f, 1600.0f, analysisWindowSamples);
    mpmDetector.prepare(currentSampleRate, 25.0f, 1600.0f, analysisWindowSamples);

    const size_t totalNeeded = static_cast<size_t>(warmupSamples + analysisWindowSamples);
    rawPullBuffer.assign(totalNeeded, 0.0f);
    conditionedBuffer.assign(totalNeeded, 0.0f);
    resetTracking();
}

void OmniTuneEngine::resetTracking()
{
    medianFreqHistory.clear();
    recentCentsHistory.clear();
    hasSmoothedState = false;
    smoothedCents = 0.0;
    silentFrames = 0;
}

void OmniTuneEngine::setConfig(const TunerConfig& newConfig)
{
    const bool modeOrTuningChanged = (newConfig.mode != config.mode)
                                  || (newConfig.activeTuning.id != config.activeTuning.id)
                                  || (newConfig.manualStringIndex != config.manualStringIndex)
                                  || (newConfig.algorithm != config.algorithm);
    config = newConfig;
    config.a4Hz = std::clamp(config.a4Hz, 415.0, 466.0);
    config.toleranceCents = std::clamp(config.toleranceCents, 0.5, 10.0);
    config.smoothingAlpha = std::clamp(config.smoothingAlpha, 0.05f, 1.0f);
    config.strobeSensitivity = std::clamp(config.strobeSensitivity, 0.2f, 4.0f);

    if (modeOrTuningChanged)
        resetTracking();
}

TunerReading OmniTuneEngine::analyzeBuffer(const float* samplesWithWarmup,
                                           int totalSamples,
                                           int warmupCount,
                                           double dtSeconds)
{
    TunerReading reading;
    reading.strobePhaseCycles = strobePhase;

    if (samplesWithWarmup == nullptr || totalSamples <= warmupCount + 64)
        return reading;

    const int safeWarmup = std::max(0, warmupCount);
    const int activeLen = totalSamples - safeWarmup;
    const float* activeRaw = samplesWithWarmup + safeWarmup;

    const auto rawMetrics = math::measureBlockMetrics(activeRaw, activeLen);
    reading.inputRmsDbfs = math::linearToDbfs(rawMetrics.rms);

    // Fast-path for digital silence (<-100 dBFS): skip biquad conditioning & YIN/MPM entirely
    if (rawMetrics.peak < 1.0e-5f)
    {
        ++silentFrames;
        if (silentFrames >= 3)
            resetTracking();
        return reading;
    }

    if (static_cast<int>(conditionedBuffer.size()) < totalSamples)
        conditionedBuffer.resize(static_cast<size_t>(totalSamples), 0.0f);

    const bool aboveGate = conditioner.processAndNormalize(
        samplesWithWarmup, conditionedBuffer.data(), totalSamples, safeWarmup);

    if (!aboveGate)
    {
        ++silentFrames;
        if (silentFrames >= 3)
            resetTracking();
        return reading;
    }

    const float* analysisPtr = conditionedBuffer.data() + safeWarmup;
    PitchResult pitch = (config.algorithm == PitchAlgorithm::yin)
        ? yinDetector.process(analysisPtr, activeLen)
        : mpmDetector.process(analysisPtr, activeLen);

    if (!pitch.isPitched || pitch.frequency < 25.0f || pitch.frequency > 1600.0f || !std::isfinite(pitch.frequency))
    {
        ++silentFrames;
        if (silentFrames >= 3)
            resetTracking();
        return reading;
    }

    silentFrames = 0;

    // Fast response on note jump (> 60 cents resets median/smoothing history immediately — §10)
    const double rawHz = static_cast<double>(pitch.frequency);
    if (!medianFreqHistory.empty())
    {
        const double jumpCents = std::abs(math::frequencyToCents(rawHz, medianFreqHistory.back()));
        if (jumpCents > 60.0)
        {
            medianFreqHistory.clear();
            recentCentsHistory.clear();
            hasSmoothedState = false;
        }
    }

    medianFreqHistory.push_back(rawHz);
    while (medianFreqHistory.size() > 5)
        medianFreqHistory.pop_front();

    std::vector<double> sortedFreq(medianFreqHistory.begin(), medianFreqHistory.end());
    std::sort(sortedFreq.begin(), sortedFreq.end());
    const double filteredHz = sortedFreq[sortedFreq.size() / 2];

    reading.hasPitch = true;
    reading.measuredHz = filteredHz;
    reading.confidence = std::clamp(pitch.clarity, 0.0f, 1.0f);

    // Determine target frequency (chromatic vs guided instrument mode)
    if (config.mode == TunerMode::chromatic || config.activeTuning.strings.empty())
    {
        const int midi = math::frequencyToNearestMidiNote(filteredHz, config.a4Hz);
        reading.midiNote = midi;
        reading.targetHz = math::midiNoteToFrequency(midi, config.a4Hz);
        reading.fullNoteName = juce::String(math::midiNoteToName(midi));
        reading.octave = (midi / 12) - 1;
        reading.noteName = reading.fullNoteName.dropLastCharacters(
            reading.octave < 0 ? 2 : (reading.octave >= 10 ? 2 : 1));
        reading.matchedStringIndex = -1;
    }
    else
    {
        int chosenIdx = 0;
        if (config.mode == TunerMode::instrumentManual)
        {
            chosenIdx = std::clamp(config.manualStringIndex,
                                   0,
                                   static_cast<int>(config.activeTuning.strings.size()) - 1);
        }
        else
        {
            double bestAbsCents = 1.0e9;
            for (size_t i = 0; i < config.activeTuning.strings.size(); ++i)
            {
                const double sHz = computeStringTargetHz(config.activeTuning.strings[i], config.a4Hz);
                const double absC = std::abs(math::frequencyToCents(filteredHz, sHz));
                if (absC < bestAbsCents)
                {
                    bestAbsCents = absC;
                    chosenIdx = static_cast<int>(i);
                }
            }
        }

        const auto& targetStr = config.activeTuning.strings[static_cast<size_t>(chosenIdx)];
        reading.matchedStringIndex = chosenIdx;
        reading.matchedStringLabel = targetStr.label;
        reading.midiNote = targetStr.midiNote;
        reading.targetHz = computeStringTargetHz(targetStr, config.a4Hz);
        reading.fullNoteName = targetStr.label;
        reading.octave = (targetStr.midiNote / 12) - 1;
        reading.noteName = targetStr.label.retainCharacters("ABCDEFG#b");
    }

    reading.rawCents = math::frequencyToCents(reading.measuredHz, reading.targetHz);

    if (!hasSmoothedState)
    {
        smoothedCents = reading.rawCents;
        hasSmoothedState = true;
    }
    else
    {
        const double alpha = static_cast<double>(config.smoothingAlpha);
        smoothedCents = smoothedCents + alpha * (reading.rawCents - smoothedCents);
    }

    reading.smoothedCents = smoothedCents;

    // Stability metric [0..1] based on short-window cent standard deviation
    recentCentsHistory.push_back(reading.rawCents);
    while (recentCentsHistory.size() > 8)
        recentCentsHistory.pop_front();

    if (recentCentsHistory.size() >= 2)
    {
        const double mean = std::accumulate(recentCentsHistory.begin(), recentCentsHistory.end(), 0.0)
                          / static_cast<double>(recentCentsHistory.size());
        double varSum = 0.0;
        for (double c : recentCentsHistory)
            varSum += (c - mean) * (c - mean);
        const double stdDev = std::sqrt(varSum / static_cast<double>(recentCentsHistory.size()));
        reading.stability = static_cast<float>(std::clamp(1.0 - (stdDev / 10.0), 0.0, 1.0));
    }
    else
    {
        reading.stability = 0.5f;
    }

    reading.inTune = (std::abs(reading.smoothedCents) <= config.toleranceCents)
                  && (reading.confidence >= 0.60f);

    // Real phase-linked digital strobe (§10.2): velocity directly proportional to (measuredHz - targetHz)
    if (dtSeconds > 0.0 && reading.targetHz > 0.0)
    {
        const double deltaHz = reading.measuredHz - reading.targetHz;
        strobePhase += deltaHz * dtSeconds * static_cast<double>(config.strobeSensitivity);
        strobePhase -= std::floor(strobePhase); // Wrap cleanly into [0.0, 1.0)
    }
    reading.strobePhaseCycles = strobePhase;

    return reading;
}

TunerReading OmniTuneEngine::pollFromAudioEngine(const AudioEngine& engine, double dtSeconds)
{
    double sr = 48000.0;
    const int needed = warmupSamples + analysisWindowSamples;
    if (static_cast<int>(rawPullBuffer.size()) < needed)
        rawPullBuffer.resize(static_cast<size_t>(needed), 0.0f);

    if (!engine.copyRecentDiSamples(rawPullBuffer.data(), needed, sr))
        return {};

    if (sr > 0.0 && std::abs(sr - currentSampleRate) > 1.0)
    {
        prepare(sr);
        const int updatedNeeded = warmupSamples + analysisWindowSamples;
        if (!engine.copyRecentDiSamples(rawPullBuffer.data(), updatedNeeded, sr))
            return {};
    }

    return analyzeBuffer(rawPullBuffer.data(),
                         warmupSamples + analysisWindowSamples,
                         warmupSamples,
                         dtSeconds);
}
} // namespace omnitube::tuner
