#pragma once

#include <juce_core/juce_core.h>
#include <vector>

namespace omnitube::tuner
{
struct StringTarget
{
    juce::String label;
    int midiNote = 69;
    double offsetCents = 0.0;
};

struct TuningPreset
{
    juce::String id;
    juce::String name;
    juce::String instrument; // "Guitarra 6c", "Guitarra 7c", "Guitarra 8c", "Bajo 4c", "Bajo 5c"
    std::vector<StringTarget> strings;
};

[[nodiscard]] const std::vector<TuningPreset>& getBuiltInTunings();
[[nodiscard]] TuningPreset findTuningByNameOrDefault(const juce::String& name);
[[nodiscard]] double computeStringTargetHz(const StringTarget& target, double a4Hz = 440.0) noexcept;
} // namespace omnitube::tuner
