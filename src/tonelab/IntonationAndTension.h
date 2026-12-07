#pragma once

#include "tuner/TuningDefinitions.h"

#include <juce_core/juce_core.h>

#include <vector>

namespace omnitube::tonelab
{
struct IntonationMeasurement
{
    juce::String stringName;
    double openHz = 0.0;
    double harmonic12Hz = 0.0;
    double fretted12Hz = 0.0;
    double deviationCents = 0.0;
    juce::String directionCode; // "ok", "lengthen", "shorten", "invalid"
    juce::String recommendation;
};

struct StringTensionEntry
{
    juce::String stringName;
    double gaugeInches = 0.010;
    bool wound = false;
    double frequencyHz = 82.41;
    double tensionKg = 0.0;
    double tensionLbs = 0.0;
};

struct SetTensionResult
{
    double scaleLengthInches = 25.5;
    double totalTensionKg = 0.0;
    double totalTensionLbs = 0.0;
    std::vector<StringTensionEntry> strings;
};

// Evaluates 12th-fret harmonic vs 12th-fret fretted pitch and returns physical saddle guidance (§11).
// Never fabricates an exact number of screw turns without knowing bridge thread geometry (§11 L646).
[[nodiscard]] IntonationMeasurement evaluateIntonation(const juce::String& stringName,
                                                       double openHz,
                                                       double harmonic12Hz,
                                                       double fretted12Hz,
                                                       double toleranceCents = 1.5);

// Approximate physical string tension using Mersenne's equation T = mu * (2 * L * f)^2 (§11 L658).
[[nodiscard]] double computeStringTensionKg(double gaugeInches,
                                            bool wound,
                                            double scaleLengthInches,
                                            double frequencyHz) noexcept;

// Computes per-string and total neck tension for standard 6-string sets ("9-42", "10-46", "11-49")
[[nodiscard]] SetTensionResult computeStandardSetTension(const juce::String& gaugeSetId,
                                                         double scaleLengthInches,
                                                         const tuner::TuningPreset& tuning,
                                                         double a4Hz = 440.0);
} // namespace omnitube::tonelab
