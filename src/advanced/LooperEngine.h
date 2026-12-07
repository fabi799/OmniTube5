#pragma once

#include "practice/MetronomeEngine.h"

#include <juce_core/juce_core.h>

#include <atomic>
#include <vector>

namespace omnitube::advanced
{
enum class LooperState
{
    empty = 0,
    armed = 1,
    recording = 2,
    playing = 3,
    overdubbing = 4,
    stopped = 5
};

struct LooperTelemetry
{
    LooperState state = LooperState::empty;
    bool muted = false;
    bool barSyncEnabled = false;
    bool canUndo = false;
    double loopLengthSeconds = 0.0;
    double positionSeconds = 0.0;
    float volumeLinear = 0.80f;
};

// Real-time stereo Looper (PROJECT_SPEC.md §14):
// - Record, Play, Overdub, Stop, Undo, Clear, Mute, Bar-Sync, WAV Export
// - Preallocated buffers: ZERO heap allocations, ZERO locks, ZERO disk I/O in processBlock()
class LooperEngine
{
public:
    LooperEngine();

    void triggerRecordOrPlay() noexcept;
    void stop() noexcept;
    void clear() noexcept;
    void undoLastOverdub() noexcept;

    void setMuted(bool shouldMute) noexcept;
    [[nodiscard]] bool isMuted() const noexcept { return muted.load(std::memory_order_relaxed); }

    void setBarSyncEnabled(bool enabled) noexcept;
    [[nodiscard]] bool isBarSyncEnabled() const noexcept { return barSyncEnabled.load(std::memory_order_relaxed); }

    void setVolumeLinear(float gain) noexcept;
    [[nodiscard]] float getVolumeLinear() const noexcept { return volumeLinear.load(std::memory_order_relaxed); }

    // RT audio thread ONLY: records clean Wet guitar and blends loop playback post-VST3
    void processBlock(float* wetLeft,
                      float* wetRight,
                      int numSamples,
                      double sampleRate,
                      const practice::MetronomeTelemetry& metroTel) noexcept;

    [[nodiscard]] LooperTelemetry getTelemetry() const noexcept;

    // Off-RT export (call when paused/stopped) to 24-bit PCM stereo WAV
    [[nodiscard]] bool exportLoopToWav(const juce::File& destWav,
                                       double sampleRate,
                                       juce::String& outError) const;

private:
    static constexpr int kMaxLoopSamples = 48000 * 60; // 60 s stereo @ 48 kHz

    std::vector<float> mainL;
    std::vector<float> mainR;
    std::vector<float> undoL;
    std::vector<float> undoR;

    // RT-thread-only state
    LooperState rtState = LooperState::empty;
    int loopLengthSamples = 0;
    int playheadSample = 0;
    bool hasUndoSnapshot = false;
    bool prevDownbeat = false;

    // Atomic commands (Message Thread -> RT Thread)
    std::atomic<bool> cmdRecPlay { false };
    std::atomic<bool> cmdStop { false };
    std::atomic<bool> cmdClear { false };
    std::atomic<bool> cmdUndo { false };

    // Shared parameters / telemetry
    std::atomic<bool> muted { false };
    std::atomic<bool> barSyncEnabled { false };
    std::atomic<float> volumeLinear { 0.80f };

    std::atomic<int> telState { static_cast<int>(LooperState::empty) };
    std::atomic<bool> telCanUndo { false };
    std::atomic<double> telLoopLenSec { 0.0 };
    std::atomic<double> telPosSec { 0.0 };
};
} // namespace omnitube::advanced
