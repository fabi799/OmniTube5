#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <limits>
#include <string>

namespace omnitube::math
{
inline constexpr double kMinDbfs = -120.0;
inline constexpr float kClipThreshold = 0.999f;

struct BlockMetrics
{
    float rms = 0.0f;
    float peak = 0.0f;
    bool clipped = false;
    bool allFinite = true;
};

[[nodiscard]] inline double linearToDbfs(double linearAmplitude) noexcept
{
    const double absVal = std::abs(linearAmplitude);
    if (!std::isfinite(absVal) || absVal <= 1.0e-6)
        return kMinDbfs;

    return std::max(kMinDbfs, 20.0 * std::log10(absVal));
}

[[nodiscard]] inline float dbfsToLinear(double dbfs) noexcept
{
    if (!std::isfinite(dbfs) || dbfs <= kMinDbfs)
        return 0.0f;

    return static_cast<float>(std::pow(10.0, dbfs / 20.0));
}

// Formula from PROJECT_SPEC.md §10: cents = 1200 * log2(measured / target)
[[nodiscard]] inline double frequencyToCents(double measuredHz, double targetHz) noexcept
{
    if (!std::isfinite(measuredHz) || !std::isfinite(targetHz) || measuredHz <= 0.0 || targetHz <= 0.0)
        return 0.0;

    return 1200.0 * std::log2(measuredHz / targetHz);
}

[[nodiscard]] inline double midiNoteToFrequency(int midiNote, double a4Hz = 440.0) noexcept
{
    if (!std::isfinite(a4Hz) || a4Hz <= 0.0)
        return 0.0;

    return a4Hz * std::pow(2.0, (static_cast<double>(midiNote) - 69.0) / 12.0);
}

[[nodiscard]] inline int frequencyToNearestMidiNote(double frequencyHz, double a4Hz = 440.0) noexcept
{
    if (!std::isfinite(frequencyHz) || !std::isfinite(a4Hz) || frequencyHz <= 0.0 || a4Hz <= 0.0)
        return -1;

    return static_cast<int>(std::llround(69.0 + 12.0 * std::log2(frequencyHz / a4Hz)));
}

[[nodiscard]] inline std::string midiNoteToName(int midiNote)
{
    if (midiNote < 0 || midiNote > 127)
        return "--";

    static constexpr std::array<const char*, 12> kNoteNames {
        "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"
    };

    const int pitchClass = midiNote % 12;
    const int octave = (midiNote / 12) - 1;
    return std::string(kNoteNames[static_cast<std::size_t>(pitchClass)]) + std::to_string(octave);
}

[[nodiscard]] inline bool isFiniteBuffer(const float* samples, int numSamples) noexcept
{
    if (samples == nullptr || numSamples < 0)
        return false;

    for (int i = 0; i < numSamples; ++i)
    {
        if (!std::isfinite(samples[i]))
            return false;
    }

    return true;
}

[[nodiscard]] inline BlockMetrics measureBlockMetrics(const float* samples, int numSamples) noexcept
{
    BlockMetrics metrics;
    if (samples == nullptr || numSamples <= 0)
        return metrics;

    double sumSquares = 0.0;
    float peak = 0.0f;

    for (int i = 0; i < numSamples; ++i)
    {
        const float sample = samples[i];
        if (!std::isfinite(sample))
        {
            metrics.allFinite = false;
            continue;
        }

        const float absVal = std::abs(sample);
        if (absVal > peak)
            peak = absVal;
        if (absVal >= kClipThreshold)
            metrics.clipped = true;

        sumSquares += static_cast<double>(sample) * static_cast<double>(sample);
    }

    metrics.peak = peak;
    metrics.rms = static_cast<float>(std::sqrt(sumSquares / static_cast<double>(numSamples)));
    return metrics;
}
} // namespace omnitube::math
