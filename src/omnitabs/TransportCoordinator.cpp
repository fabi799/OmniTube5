#include "omnitabs/TransportCoordinator.h"

#include <algorithm>
#include <cmath>

namespace omnitube::omnitabs
{

double TransportCoordinator::clampSpeedForMode(SyncClockMode mode, double speed) noexcept
{
    if (!std::isfinite(speed))
        return 1.0;

    switch (mode)
    {
        case SyncClockMode::alphaTabSynth:
            return std::clamp(speed, 0.25, 2.0);
        case SyncClockMode::localAudioNative:
            return std::clamp(speed, 0.50, 1.50);
        case SyncClockMode::youtubeIframe:
            return std::clamp(speed, 0.25, 2.0);
    }
    return 1.0;
}

uint64_t TransportCoordinator::beginNewSession(SyncClockMode mode, double initialSpeed)
{
    ++snapshot.sessionGeneration;
    snapshot.mode = mode;
    snapshot.state = TransportState::stopped;
    snapshot.playbackSpeed = clampSpeedForMode(mode, initialSpeed);
    snapshot.mediaTimeMs = 0.0;
    snapshot.currentBarCoordinate = 0.0;
    snapshot.currentBarIndex = 0;
    snapshot.cursorFrozen = false;
    snapshot.completedLoops = 0;
    loopsSinceSpeedIncrement = 0;
    return snapshot.sessionGeneration;
}

void TransportCoordinator::setClockMode(SyncClockMode mode)
{
    if (snapshot.mode == mode)
        return;
    ++snapshot.sessionGeneration;
    snapshot.mode = mode;
    snapshot.state = TransportState::stopped;
    snapshot.playbackSpeed = clampSpeedForMode(mode, snapshot.playbackSpeed);
    snapshot.cursorFrozen = false;
}

void TransportCoordinator::setState(TransportState newState)
{
    snapshot.state = newState;
    snapshot.cursorFrozen = (newState == TransportState::buffering
                             || newState == TransportState::adBreak
                             || newState == TransportState::error);
}

void TransportCoordinator::setPlaybackSpeed(double speed)
{
    snapshot.playbackSpeed = clampSpeedForMode(snapshot.mode, speed);
}

void TransportCoordinator::setLoopRange(const LoopRangeBars& range)
{
    LoopRangeBars clean = range;
    clean.startBar = std::max(0, clean.startBar);
    clean.endBar = std::max(clean.startBar, clean.endBar);
    snapshot.loop = clean;
}

void TransportCoordinator::setSpeedTrainer(const SpeedTrainerSettings& settings)
{
    SpeedTrainerSettings clean = settings;
    clean.startSpeed = clampSpeedForMode(snapshot.mode, clean.startSpeed);
    clean.targetSpeed = clampSpeedForMode(snapshot.mode, clean.targetSpeed);
    if (clean.targetSpeed < clean.startSpeed)
        std::swap(clean.startSpeed, clean.targetSpeed);
    clean.stepPercent = std::clamp(clean.stepPercent, 0.01, 0.25);
    clean.loopsPerStep = std::clamp(clean.loopsPerStep, 1, 16);
    snapshot.speedTrainer = clean;
    if (clean.enabled)
    {
        snapshot.playbackSpeed = clean.startSpeed;
        loopsSinceSpeedIncrement = 0;
    }
}

bool TransportCoordinator::onClockTimeUpdate(uint64_t generation,
                                             double mediaTimeMs,
                                             const SyncMap& syncMap,
                                             double& outSeekBackToMs)
{
    outSeekBackToMs = -1.0;

    if (generation != snapshot.sessionGeneration)
        return false;
    if (snapshot.cursorFrozen)
        return false;
    if (!std::isfinite(mediaTimeMs) || mediaTimeMs < 0.0)
        return false;

    snapshot.mediaTimeMs = mediaTimeMs;
    snapshot.currentBarCoordinate = syncMap.mediaMsToBarCoordinate(mediaTimeMs);
    snapshot.currentBarIndex = std::max(0, static_cast<int>(std::floor(snapshot.currentBarCoordinate)));

    if (snapshot.state == TransportState::playing && snapshot.loop.enabled)
    {
        const double loopEndBarExclusive = static_cast<double>(snapshot.loop.endBar + 1);
        const double loopEndMs = syncMap.barCoordinateToMediaMs(loopEndBarExclusive);
        if (mediaTimeMs >= loopEndMs - 15.0)
        {
            const double loopStartMs = syncMap.barCoordinateToMediaMs(static_cast<double>(snapshot.loop.startBar));
            outSeekBackToMs = loopStartMs;
            snapshot.mediaTimeMs = loopStartMs;
            snapshot.currentBarCoordinate = static_cast<double>(snapshot.loop.startBar);
            snapshot.currentBarIndex = snapshot.loop.startBar;
            ++snapshot.completedLoops;

            if (snapshot.speedTrainer.enabled)
            {
                ++loopsSinceSpeedIncrement;
                if (loopsSinceSpeedIncrement >= snapshot.speedTrainer.loopsPerStep)
                {
                    loopsSinceSpeedIncrement = 0;
                    const double nextSpeed = std::min(snapshot.speedTrainer.targetSpeed,
                                                      snapshot.playbackSpeed + snapshot.speedTrainer.stepPercent);
                    snapshot.playbackSpeed = clampSpeedForMode(snapshot.mode, nextSpeed);
                }
            }
        }
    }

    return true;
}

double TransportCoordinator::computeSeekMediaMsForBar(double barCoordinate, const SyncMap& syncMap) const noexcept
{
    return syncMap.barCoordinateToMediaMs(std::max(0.0, barCoordinate));
}

} // namespace omnitube::omnitabs
