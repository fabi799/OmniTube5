#pragma once

#include "omnitabs/SyncMap.h"

#include <cstdint>

namespace omnitube::omnitabs
{

enum class SyncClockMode
{
    alphaTabSynth = 0,
    localAudioNative,
    youtubeIframe
};

enum class TransportState
{
    stopped = 0,
    playing,
    paused,
    buffering,
    adBreak,
    error
};

struct LoopRangeBars
{
    bool enabled = false;
    int startBar = 0; // 0-based inclusive
    int endBar = 3;   // 0-based inclusive
};

struct SpeedTrainerSettings
{
    bool enabled = false;
    double startSpeed = 0.70;
    double targetSpeed = 1.00;
    double stepPercent = 0.05; // +5% every N loops
    int loopsPerStep = 2;
};

struct TransportSnapshot
{
    uint64_t sessionGeneration = 0;
    SyncClockMode mode = SyncClockMode::alphaTabSynth;
    TransportState state = TransportState::stopped;
    double playbackSpeed = 1.0;
    double mediaTimeMs = 0.0;
    double currentBarCoordinate = 0.0;
    int currentBarIndex = 0;
    bool cursorFrozen = false;
    LoopRangeBars loop;
    SpeedTrainerSettings speedTrainer;
    int completedLoops = 0;
};

class TransportCoordinator
{
public:
    TransportCoordinator() = default;

    // Increments sessionGeneration so stale async events from previous songs/modes are ignored.
    uint64_t beginNewSession(SyncClockMode mode, double initialSpeed = 1.0);
    void setClockMode(SyncClockMode mode);
    void setState(TransportState newState);
    void setPlaybackSpeed(double speed);
    void setLoopRange(const LoopRangeBars& range);
    void setSpeedTrainer(const SpeedTrainerSettings& settings);

    // Feeds an authoritative time update from the active clock.
    // Returns true if the update was accepted (matching sessionGeneration and not frozen).
    // Sets outSeekBackToMs >= 0 when an A-B loop wrap occurs.
    bool onClockTimeUpdate(uint64_t generation,
                           double mediaTimeMs,
                           const SyncMap& syncMap,
                           double& outSeekBackToMs);

    // Converts a user click on a bar/beat in alphaTab to the target external media time (ms).
    [[nodiscard]] double computeSeekMediaMsForBar(double barCoordinate, const SyncMap& syncMap) const noexcept;

    [[nodiscard]] TransportSnapshot getSnapshot() const noexcept { return snapshot; }
    [[nodiscard]] uint64_t getSessionGeneration() const noexcept { return snapshot.sessionGeneration; }

    [[nodiscard]] static double clampSpeedForMode(SyncClockMode mode, double speed) noexcept;

private:
    TransportSnapshot snapshot;
    int loopsSinceSpeedIncrement = 0;
};

} // namespace omnitube::omnitabs
