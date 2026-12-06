#pragma once

#include <atomic>
#include <cstdint>
#include <deque>

namespace omnitube::practice
{
struct MetronomeTelemetry
{
    bool running = false;
    bool inCountIn = false;
    int currentBeatInBar = 0;      // 0-based: 0..beatsPerBar-1
    int currentSubdivision = 0;    // 0-based: 0..subdivision-1
    int beatsPerBar = 4;
    std::uint64_t totalBeatsTriggered = 0;
};

// Sample-clock accurate metronome (PROJECT_SPEC.md §12).
// RT audio rules: ZERO heap allocations, ZERO locks, ZERO disk/UI calls in renderBlockAdd().
class MetronomeEngine
{
public:
    MetronomeEngine() = default;

    void prepare(double sampleRate) noexcept;

    void setRunning(bool shouldRun) noexcept;
    [[nodiscard]] bool isRunning() const noexcept;

    void setBpm(double newBpm) noexcept;
    [[nodiscard]] double getBpm() const noexcept;

    void setTimeSignature(int beatsPerBar, int beatUnit) noexcept;
    [[nodiscard]] int getBeatsPerBar() const noexcept;
    [[nodiscard]] int getBeatUnit() const noexcept;

    void setSubdivision(int subdiv) noexcept; // 1=quarters, 2=eighths, 3=triplets, 4=sixteenths
    [[nodiscard]] int getSubdivision() const noexcept;

    void setAccentFirstBeat(bool enabled) noexcept;
    [[nodiscard]] bool isAccentFirstBeat() const noexcept;

    void setSwingPercent(double swingPct) noexcept; // 0.0 to 66.0 (applies when subdivision == 2)
    [[nodiscard]] double getSwingPercent() const noexcept;

    void setCountInBars(int bars) noexcept; // 0, 1, or 2
    [[nodiscard]] int getCountInBars() const noexcept;

    void setVolumeLinear(float gain) noexcept; // clamped 0..1, scaled to safe max 0.50f peak
    [[nodiscard]] float getVolumeLinear() const noexcept;

    // Message-thread tap tempo helper; returns updated BPM
    double registerTapTempo(double nowSeconds);

    // Renders click audio directly into outLeft/outRight (additive) on the RT audio thread
    void renderBlockAdd(float* outLeft, float* outRight, int numSamples) noexcept;

    [[nodiscard]] MetronomeTelemetry getTelemetry() const noexcept;

private:
    void triggerClick(double freqHz, float amp) noexcept;
    [[nodiscard]] double computeSubdivisionSamples(int subdivIndex, int subdivCount, double samplesPerBeat) const noexcept;

    // Shared parameters (Message Thread -> Audio Thread)
    std::atomic<bool> running { false };
    std::atomic<bool> resetRequested { false };
    std::atomic<double> bpm { 120.0 };
    std::atomic<int> beatsPerBar { 4 };
    std::atomic<int> beatUnit { 4 };
    std::atomic<int> subdivision { 1 };
    std::atomic<bool> accentFirstBeat { true };
    std::atomic<double> swingPercent { 0.0 };
    std::atomic<int> countInBars { 0 };
    std::atomic<float> volumeLinear { 0.45f };

    // Lock-free telemetry (Audio Thread -> Message Thread)
    std::atomic<bool> telInCountIn { false };
    std::atomic<int> telCurrentBeat { 0 };
    std::atomic<int> telCurrentSubdiv { 0 };
    std::atomic<std::uint64_t> telTotalBeats { 0 };

    // Audio-thread-only state
    double currentSampleRate = 48000.0;
    bool wasRunning = false;
    double samplesUntilNextTick = 0.0;
    int beatIndex = 0;
    int subdivIndex = 0;
    int remainingCountInBeats = 0;

    // Synthesized damped sine click state
    int clickSamplesRemaining = 0;
    int clickTotalSamples = 1;
    double clickPhase = 0.0;
    double clickPhaseInc = 0.0;
    float clickAmplitude = 0.0f;

    // Message-thread-only Tap Tempo history
    std::deque<double> tapTimestamps;
};
} // namespace omnitube::practice
