#pragma once

#include "audio/AudioEngine.h"
#include "tuner/TuningDefinitions.h"

#include <MpmPitchDetector.h>
#include <SignalConditioner.h>
#include <YinPitchDetector.h>

#include <deque>
#include <vector>

namespace omnitube::tuner
{
enum class PitchAlgorithm
{
    yin,
    mpm
};

enum class TunerMode
{
    chromatic,
    instrumentAuto,
    instrumentManual
};

struct TunerConfig
{
    PitchAlgorithm algorithm = PitchAlgorithm::yin;
    TunerMode mode = TunerMode::chromatic;
    double a4Hz = 440.0;
    double toleranceCents = 2.0;
    float smoothingAlpha = 0.28f;
    float strobeSensitivity = 1.0f;
    int manualStringIndex = 0;
    TuningPreset activeTuning = getBuiltInTunings().front();
};

struct TunerReading
{
    bool hasPitch = false;
    int midiNote = -1;
    juce::String noteName { "--" };
    int octave = 0;
    juce::String fullNoteName { "--" };

    double measuredHz = 0.0;
    double targetHz = 0.0;
    double rawCents = 0.0;
    double smoothedCents = 0.0;

    float confidence = 0.0f;
    float stability = 0.0f;
    bool inTune = false;
    double inputRmsDbfs = -120.0;

    int matchedStringIndex = -1;
    juce::String matchedStringLabel;

    // Wrapped [0.0, 1.0), driven directly by (measuredHz - targetHz) * dt * sensitivity (§10.2)
    double strobePhaseCycles = 0.0;
};

// Professional decoupled tuner engine running OUTSIDE the RT audio callback (§10, §22).
class OmniTuneEngine
{
public:
    OmniTuneEngine();

    void prepare(double sampleRate);
    void resetTracking();

    void setConfig(const TunerConfig& newConfig);
    [[nodiscard]] const TunerConfig& getConfig() const noexcept { return config; }

    [[nodiscard]] int getAnalysisWindowSamples() const noexcept { return analysisWindowSamples; }
    [[nodiscard]] int getRecommendedWarmupSamples() const noexcept { return warmupSamples; }

    // Direct buffer analysis for deterministic quantitative tests and offline validation
    [[nodiscard]] TunerReading analyzeBuffer(const float* samplesWithWarmup,
                                             int totalSamples,
                                             int warmupCount,
                                             double dtSeconds);

    // Pulls the latest clean DI window from AudioEngine's wait-free ring buffer
    [[nodiscard]] TunerReading pollFromAudioEngine(const AudioEngine& engine, double dtSeconds);

private:
    static constexpr int kAnalysisWindowSamples = 4096;

    double currentSampleRate = 48000.0;
    int analysisWindowSamples = kAnalysisWindowSamples;
    int warmupSamples = 2048;

    TunerConfig config;
    SignalConditioner conditioner;
    YinPitchDetector yinDetector { 0.15f };
    MpmPitchDetector mpmDetector { 0.80f };

    std::vector<float> rawPullBuffer;
    std::vector<float> conditionedBuffer;

    std::deque<double> medianFreqHistory;
    std::deque<double> recentCentsHistory;
    bool hasSmoothedState = false;
    double smoothedCents = 0.0;
    double strobePhase = 0.0;
    int silentFrames = 0;
};
} // namespace omnitube::tuner
