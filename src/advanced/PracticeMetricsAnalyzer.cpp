#include "advanced/PracticeMetricsAnalyzer.h"
#include "core/AudioMath.h"

#include <algorithm>
#include <cmath>
#include <numeric>

namespace omnitube::advanced
{
BendVibratoResult analyzeBendAndVibrato(const std::vector<double>& pitchHistoryHz,
                                        double baseNoteHz,
                                        double targetBendCents,
                                        double samplePeriodSec)
{
    BendVibratoResult res;
    res.targetBendCents = targetBendCents;

    if (pitchHistoryHz.size() < 8 || baseNoteHz <= 20.0 || samplePeriodSec <= 0.0)
        return res;

    std::vector<double> cents;
    cents.reserve(pitchHistoryHz.size());
    for (double hz : pitchHistoryHz)
    {
        if (hz > 20.0 && std::isfinite(hz))
            cents.push_back(math::frequencyToCents(hz, baseNoteHz));
    }
    if (cents.size() < 8)
        return res;

    res.valid = true;
    res.peakBendCents = *std::max_element(cents.begin(), cents.end());
    res.bendErrorCents = res.peakBendCents - targetBendCents;

    // Analyze hold/vibrato segment (second half of contour after initial bend rise)
    const size_t startHold = cents.size() / 3;
    const size_t holdLen = cents.size() - startHold;
    if (holdLen >= 6)
    {
        double sum = 0.0;
        double minC = cents[startHold];
        double maxC = cents[startHold];
        for (size_t i = startHold; i < cents.size(); ++i)
        {
            sum += cents[i];
            minC = std::min(minC, cents[i]);
            maxC = std::max(maxC, cents[i]);
        }
        const double mean = sum / static_cast<double>(holdLen);

        double var = 0.0;
        int risingCrossings = 0;
        for (size_t i = startHold; i < cents.size(); ++i)
        {
            const double d = cents[i] - mean;
            var += d * d;
            if (i > startHold && (cents[i - 1] - mean) <= 0.0 && d > 0.0)
                ++risingCrossings;
        }
        res.stabilityStdCents = std::sqrt(var / static_cast<double>(holdLen));
        res.vibratoDepthCents = maxC - minC;

        const double holdDurationSec = static_cast<double>(holdLen - 1) * samplePeriodSec;
        if (holdDurationSec > 0.1 && res.vibratoDepthCents >= 8.0 && risingCrossings >= 1)
            res.vibratoRateHz = static_cast<double>(risingCrossings) / holdDurationSec;
    }

    return res;
}

RhythmicTimingResult analyzeRhythmicTiming(const float* diSamples,
                                           int numSamples,
                                           double sampleRate,
                                           double bpm,
                                           double latencyCalibrationMs)
{
    RhythmicTimingResult res;
    if (diSamples == nullptr || numSamples <= 0 || sampleRate <= 0.0 || bpm < 30.0 || bpm > 300.0)
        return res;

    // 5 ms RMS envelope for crisp attack onset detection
    const int hop = std::max(16, static_cast<int>(sampleRate * 0.005));
    std::vector<float> env;
    float globalMax = 0.0f;
    for (int pos = 0; pos + hop <= numSamples; pos += hop)
    {
        const auto m = math::measureBlockMetrics(diSamples + pos, hop);
        env.push_back(m.rms);
        globalMax = std::max(globalMax, m.rms);
    }

    if (globalMax < 0.01f || env.size() < 10)
        return res;

    const float thresh = globalMax * 0.30f;
    const double beatSec = 60.0 / bpm;
    const int minGapHops = std::max(4, static_cast<int>((beatSec * 0.35) * sampleRate / static_cast<double>(hop)));

    std::vector<double> onsetTimesSec;
    int lastOnsetHop = -minGapHops;
    for (size_t i = 1; i < env.size(); ++i)
    {
        if (env[i] >= thresh && env[i - 1] < thresh && (static_cast<int>(i) - lastOnsetHop) >= minGapHops)
        {
            const double tSec = (static_cast<double>(i) * static_cast<double>(hop)) / sampleRate;
            onsetTimesSec.push_back(tSec - latencyCalibrationMs * 0.001);
            lastOnsetHop = static_cast<int>(i);
        }
    }

    res.detectedOnsets = static_cast<int>(onsetTimesSec.size());
    if (res.detectedOnsets < 3)
    {
        res.reliable = false;
        res.tendency = "Insuficiente";
        return res;
    }

    std::vector<double> offsetsMs;
    offsetsMs.reserve(onsetTimesSec.size());
    for (double t : onsetTimesSec)
    {
        const double nearestBeat = std::round(t / beatSec) * beatSec;
        offsetsMs.push_back((t - nearestBeat) * 1000.0);
    }

    const double mean = std::accumulate(offsetsMs.begin(), offsetsMs.end(), 0.0) / static_cast<double>(offsetsMs.size());
    double var = 0.0;
    for (double o : offsetsMs)
        var += (o - mean) * (o - mean);

    res.reliable = true;
    res.meanOffsetMs = mean;
    res.stdDevMs = std::sqrt(var / static_cast<double>(offsetsMs.size()));

    if (mean < -6.0)
        res.tendency = "Adelantado";
    else if (mean > 6.0)
        res.tendency = "Retrasado";
    else
        res.tendency = "A tiempo";

    return res;
}
} // namespace omnitube::advanced
