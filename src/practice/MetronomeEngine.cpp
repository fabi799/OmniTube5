#include "practice/MetronomeEngine.h"

#include <algorithm>
#include <cmath>

namespace omnitube::practice
{
namespace
{
constexpr double kTwoPi = 6.283185307179586476925286766559;
}

void MetronomeEngine::prepare(double sampleRate) noexcept
{
    currentSampleRate = (sampleRate > 0.0) ? sampleRate : 48000.0;
    clickSamplesRemaining = 0;
    clickPhase = 0.0;
    samplesUntilNextTick = 0.0;
    wasRunning = false;
}

void MetronomeEngine::setRunning(bool shouldRun) noexcept
{
    if (shouldRun && !running.load(std::memory_order_relaxed))
        resetRequested.store(true, std::memory_order_release);
    running.store(shouldRun, std::memory_order_release);
}

bool MetronomeEngine::isRunning() const noexcept
{
    return running.load(std::memory_order_relaxed);
}

void MetronomeEngine::setBpm(double newBpm) noexcept
{
    bpm.store(std::clamp(newBpm, 30.0, 300.0), std::memory_order_relaxed);
}

double MetronomeEngine::getBpm() const noexcept
{
    return bpm.load(std::memory_order_relaxed);
}

void MetronomeEngine::setTimeSignature(int bpb, int unit) noexcept
{
    beatsPerBar.store(std::clamp(bpb, 1, 12), std::memory_order_relaxed);
    beatUnit.store((unit == 8) ? 8 : 4, std::memory_order_relaxed);
}

int MetronomeEngine::getBeatsPerBar() const noexcept
{
    return beatsPerBar.load(std::memory_order_relaxed);
}

int MetronomeEngine::getBeatUnit() const noexcept
{
    return beatUnit.load(std::memory_order_relaxed);
}

void MetronomeEngine::setSubdivision(int subdiv) noexcept
{
    subdivision.store(std::clamp(subdiv, 1, 4), std::memory_order_relaxed);
}

int MetronomeEngine::getSubdivision() const noexcept
{
    return subdivision.load(std::memory_order_relaxed);
}

void MetronomeEngine::setAccentFirstBeat(bool enabled) noexcept
{
    accentFirstBeat.store(enabled, std::memory_order_relaxed);
}

bool MetronomeEngine::isAccentFirstBeat() const noexcept
{
    return accentFirstBeat.load(std::memory_order_relaxed);
}

void MetronomeEngine::setSwingPercent(double swingPct) noexcept
{
    swingPercent.store(std::clamp(swingPct, 0.0, 66.0), std::memory_order_relaxed);
}

double MetronomeEngine::getSwingPercent() const noexcept
{
    return swingPercent.load(std::memory_order_relaxed);
}

void MetronomeEngine::setCountInBars(int bars) noexcept
{
    countInBars.store(std::clamp(bars, 0, 2), std::memory_order_relaxed);
}

int MetronomeEngine::getCountInBars() const noexcept
{
    return countInBars.load(std::memory_order_relaxed);
}

void MetronomeEngine::setVolumeLinear(float gain) noexcept
{
    volumeLinear.store(std::clamp(gain, 0.0f, 1.0f), std::memory_order_relaxed);
}

float MetronomeEngine::getVolumeLinear() const noexcept
{
    return volumeLinear.load(std::memory_order_relaxed);
}

void MetronomeEngine::setSpeedTrainerConfig(const SpeedTrainerConfig& cfg) noexcept
{
    stStartBpm.store(std::clamp(cfg.startBpm, 30.0, 300.0), std::memory_order_relaxed);
    stTargetBpm.store(std::clamp(cfg.targetBpm, 30.0, 300.0), std::memory_order_relaxed);
    stStepBpm.store(std::clamp(cfg.stepBpm, 1.0, 50.0), std::memory_order_relaxed);
    stBarsPerRound.store(std::clamp(cfg.barsPerRound, 1, 64), std::memory_order_relaxed);
    stEnabled.store(cfg.enabled, std::memory_order_release);
}

SpeedTrainerConfig MetronomeEngine::getSpeedTrainerConfig() const noexcept
{
    SpeedTrainerConfig cfg;
    cfg.enabled = stEnabled.load(std::memory_order_relaxed);
    cfg.startBpm = stStartBpm.load(std::memory_order_relaxed);
    cfg.targetBpm = stTargetBpm.load(std::memory_order_relaxed);
    cfg.stepBpm = stStepBpm.load(std::memory_order_relaxed);
    cfg.barsPerRound = stBarsPerRound.load(std::memory_order_relaxed);
    return cfg;
}

double MetronomeEngine::registerTapTempo(double nowSeconds)
{
    if (!tapTimestamps.empty() && (nowSeconds - tapTimestamps.back()) > 2.5)
        tapTimestamps.clear();

    tapTimestamps.push_back(nowSeconds);
    while (tapTimestamps.size() > 5)
        tapTimestamps.pop_front();

    if (tapTimestamps.size() >= 2)
    {
        const double totalSpan = tapTimestamps.back() - tapTimestamps.front();
        const double avgInterval = totalSpan / static_cast<double>(tapTimestamps.size() - 1);
        if (avgInterval > 0.05)
        {
            const double computedBpm = std::clamp(60.0 / avgInterval, 30.0, 300.0);
            setBpm(computedBpm);
            return computedBpm;
        }
    }

    return getBpm();
}

void MetronomeEngine::triggerClick(double freqHz, float amp) noexcept
{
    clickTotalSamples = std::max(1, static_cast<int>(currentSampleRate * 0.022)); // 22 ms crisp click
    clickSamplesRemaining = clickTotalSamples;
    clickPhase = 0.0;
    clickPhaseInc = kTwoPi * freqHz / currentSampleRate;
    clickAmplitude = amp;
}

double MetronomeEngine::computeSubdivisionSamples(int sIdx, int sCount, double samplesPerBeat) const noexcept
{
    if (sCount <= 1)
        return samplesPerBeat;

    if (sCount == 2)
    {
        const double swing = swingPercent.load(std::memory_order_relaxed);
        // 0% swing = 50/50 split; 66% swing = 66/34 triplet feel
        const double firstRatio = std::clamp(0.5 + (swing / 200.0) * 0.5, 0.5, 0.72);
        return (sIdx == 0) ? (samplesPerBeat * firstRatio) : (samplesPerBeat * (1.0 - firstRatio));
    }

    return samplesPerBeat / static_cast<double>(sCount);
}

void MetronomeEngine::renderBlockAdd(float* outLeft, float* outRight, int numSamples) noexcept
{
    if (numSamples <= 0)
        return;

    const bool isRun = running.load(std::memory_order_acquire);
    if (!isRun)
    {
        wasRunning = false;
        clickSamplesRemaining = 0;
        telInCountIn.store(false, std::memory_order_relaxed);
        return;
    }

    const int bpb = beatsPerBar.load(std::memory_order_relaxed);
    const int sCount = subdivision.load(std::memory_order_relaxed);
    const bool accent = accentFirstBeat.load(std::memory_order_relaxed);
    const float vol = volumeLinear.load(std::memory_order_relaxed) * 0.50f; // Safe peak ceiling
    const bool speedTrainerOn = stEnabled.load(std::memory_order_acquire);

    const bool shouldReset = resetRequested.exchange(false, std::memory_order_acq_rel);
    if (!wasRunning || shouldReset)
    {
        wasRunning = true;
        beatIndex = 0;
        subdivIndex = 0;
        remainingCountInBeats = countInBars.load(std::memory_order_relaxed) * bpb;
        samplesUntilNextTick = 0.0;
        ppqAccum = 0.0;
        completedBars = 0;
        barsInCurrentRound = 0;
        clickSamplesRemaining = 0;
        telTotalBeats.store(0, std::memory_order_relaxed);
        telCompletedBars.store(0, std::memory_order_relaxed);
        telPpqPosition.store(0.0, std::memory_order_relaxed);

        if (speedTrainerOn)
            bpm.store(stStartBpm.load(std::memory_order_relaxed), std::memory_order_relaxed);
    }

    double curBpm = bpm.load(std::memory_order_relaxed);
    double samplesPerBeat = (60.0 / curBpm) * currentSampleRate;

    for (int i = 0; i < numSamples; ++i)
    {
        if (samplesUntilNextTick <= 0.0)
        {
            const bool inCountIn = (remainingCountInBeats > 0);
            telInCountIn.store(inCountIn, std::memory_order_relaxed);
            telCurrentBeat.store(beatIndex, std::memory_order_relaxed);
            telCurrentSubdiv.store(subdivIndex, std::memory_order_relaxed);

            if (subdivIndex == 0)
            {
                if (inCountIn)
                {
                    triggerClick(1750.0, 0.90f);
                    --remainingCountInBeats;
                }
                else if (beatIndex == 0 && accent)
                {
                    triggerClick(1400.0, 1.00f);
                }
                else
                {
                    triggerClick(950.0, 0.72f);
                }
                telTotalBeats.fetch_add(1, std::memory_order_relaxed);
            }
            else if (!inCountIn)
            {
                triggerClick(680.0, 0.42f);
            }

            const double step = inCountIn ? samplesPerBeat : computeSubdivisionSamples(subdivIndex, sCount, samplesPerBeat);
            samplesUntilNextTick += step;

            if (inCountIn)
            {
                beatIndex = (beatIndex + 1) % bpb;
                subdivIndex = 0;
            }
            else
            {
                ++subdivIndex;
                if (subdivIndex >= sCount)
                {
                    subdivIndex = 0;
                    const int nextBeat = (beatIndex + 1) % bpb;
                    beatIndex = nextBeat;

                    // Completed a full bar -> update Speed Trainer if enabled
                    if (nextBeat == 0)
                    {
                        ++completedBars;
                        ++barsInCurrentRound;
                        telCompletedBars.store(completedBars, std::memory_order_relaxed);

                        if (speedTrainerOn)
                        {
                            const int barsTarget = stBarsPerRound.load(std::memory_order_relaxed);
                            if (barsInCurrentRound >= barsTarget)
                            {
                                barsInCurrentRound = 0;
                                const double target = stTargetBpm.load(std::memory_order_relaxed);
                                const double delta = stStepBpm.load(std::memory_order_relaxed);
                                if (curBpm < target)
                                    curBpm = std::min(target, curBpm + delta);
                                else if (curBpm > target)
                                    curBpm = std::max(target, curBpm - delta);
                                curBpm = std::clamp(curBpm, 30.0, 300.0);
                                bpm.store(curBpm, std::memory_order_relaxed);
                                samplesPerBeat = (60.0 / curBpm) * currentSampleRate;
                            }
                        }
                    }
                }
            }
        }

        samplesUntilNextTick -= 1.0;
        if (currentSampleRate > 0.0)
            ppqAccum += curBpm / (60.0 * currentSampleRate);

        if (clickSamplesRemaining > 0)
        {
            const double progress = 1.0 - (static_cast<double>(clickSamplesRemaining) / static_cast<double>(clickTotalSamples));
            const float env = static_cast<float>(std::exp(-6.5 * progress));
            const float sample = static_cast<float>(std::sin(clickPhase)) * clickAmplitude * env * vol;
            clickPhase += clickPhaseInc;
            --clickSamplesRemaining;

            if (outLeft != nullptr)
                outLeft[i] = std::clamp(outLeft[i] + sample, -1.0f, 1.0f);
            if (outRight != nullptr)
                outRight[i] = std::clamp(outRight[i] + sample, -1.0f, 1.0f);
        }
    }

    telPpqPosition.store(ppqAccum, std::memory_order_relaxed);
}

MetronomeTelemetry MetronomeEngine::getTelemetry() const noexcept
{
    MetronomeTelemetry t;
    t.running = running.load(std::memory_order_relaxed);
    t.inCountIn = telInCountIn.load(std::memory_order_relaxed);
    t.currentBeatInBar = telCurrentBeat.load(std::memory_order_relaxed);
    t.currentSubdivision = telCurrentSubdiv.load(std::memory_order_relaxed);
    t.beatsPerBar = beatsPerBar.load(std::memory_order_relaxed);
    t.beatUnit = beatUnit.load(std::memory_order_relaxed);
    t.currentBpm = bpm.load(std::memory_order_relaxed);
    t.ppqPosition = telPpqPosition.load(std::memory_order_relaxed);
    t.completedBars = telCompletedBars.load(std::memory_order_relaxed);
    t.speedTrainerEnabled = stEnabled.load(std::memory_order_relaxed);
    t.totalBeatsTriggered = telTotalBeats.load(std::memory_order_relaxed);
    return t;
}
} // namespace omnitube::practice
