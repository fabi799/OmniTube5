#pragma once

#include <juce_core/juce_core.h>

#include <vector>

namespace omnitube::advanced
{
struct BendVibratoResult
{
    bool valid = false;
    double peakBendCents = 0.0;
    double targetBendCents = 200.0;
    double bendErrorCents = 0.0;
    double stabilityStdCents = 0.0;
    double vibratoRateHz = 0.0;
    double vibratoDepthCents = 0.0;
};

struct RhythmicTimingResult
{
    bool reliable = false;
    int detectedOnsets = 0;
    double meanOffsetMs = 0.0; // Negative = rushing (adelantado), Positive = dragging (retrasado)
    double stdDevMs = 0.0;
    juce::String tendency { "Insuficiente" };
};

// Quantitative bend & vibrato analysis from pitch contour (PROJECT_SPEC.md §12)
[[nodiscard]] BendVibratoResult analyzeBendAndVibrato(const std::vector<double>& pitchHistoryHz,
                                                      double baseNoteHz,
                                                      double targetBendCents,
                                                      double samplePeriodSec);

// Quantitative rhythmic attack timing vs metronome grid with latency calibration (§12).
// Explicitly refuses to fabricate scores when fewer than 3 clear onsets are detected (§12 L687).
[[nodiscard]] RhythmicTimingResult analyzeRhythmicTiming(const float* diSamples,
                                                         int numSamples,
                                                         double sampleRate,
                                                         double bpm,
                                                         double latencyCalibrationMs = 0.0);
} // namespace omnitube::advanced
