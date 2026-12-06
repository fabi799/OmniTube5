#include "audio/AudioEngine.h"
#include "core/AudioMath.h"

#include <algorithm>
#include <cmath>

namespace omnitube
{
AudioEngine::AudioEngine() = default;

AudioEngine::~AudioEngine()
{
    shutdown();
}

juce::String AudioEngine::initialiseDefaultDevice()
{
    // Safe startup defaults (§7, §32.1)
    emergencyMuted.store(true, std::memory_order_relaxed);
    softwareMonitoringEnabled.store(false, std::memory_order_relaxed);

    juce::String initError = deviceManager.initialiseWithDefaultDevices(1, 2);

    // Prefer Behringer UMC204HD if available in current device types (without forcing incompatible settings)
    const auto& types = deviceManager.getAvailableDeviceTypes();
    for (auto* type : types)
    {
        if (type == nullptr)
            continue;

        type->scanForDevices();
        const auto inputs = type->getDeviceNames(true);
        const auto outputs = type->getDeviceNames(false);

        juce::String matchedIn;
        juce::String matchedOut;
        for (const auto& name : inputs)
        {
            if (name.containsIgnoreCase("UMC") || name.containsIgnoreCase("Behringer"))
            {
                matchedIn = name;
                break;
            }
        }
        for (const auto& name : outputs)
        {
            if (name.containsIgnoreCase("UMC") || name.containsIgnoreCase("Behringer"))
            {
                matchedOut = name;
                break;
            }
        }

        if (matchedIn.isNotEmpty() && matchedOut.isNotEmpty())
        {
            deviceManager.setCurrentAudioDeviceType(type->getTypeName(), true);
            auto setup = deviceManager.getAudioDeviceSetup();
            setup.inputDeviceName = matchedIn;
            setup.outputDeviceName = matchedOut;
            setup.useDefaultInputChannels = false;
            setup.useDefaultOutputChannels = false;
            setup.inputChannels.clear();
            setup.inputChannels.setBit(0);
            setup.outputChannels.clear();
            setup.outputChannels.setBit(0);
            setup.outputChannels.setBit(1);

            const auto applyErr = deviceManager.setAudioDeviceSetup(setup, true);
            if (applyErr.isEmpty())
            {
                initError.clear();
                break;
            }
        }
    }

    if (!callbackRegistered)
    {
        deviceManager.addAudioCallback(this);
        callbackRegistered = true;
    }

    return initError;
}

void AudioEngine::shutdown()
{
    if (callbackRegistered)
    {
        deviceManager.removeAudioCallback(this);
        callbackRegistered = false;
    }
    deviceManager.closeAudioDevice();
}

void AudioEngine::suspendForExternalApp()
{
    emergencyMuted.store(true, std::memory_order_relaxed);
    deviceManager.closeAudioDevice();
    suspendedForExternal = true;
}

void AudioEngine::resumeAfterExternalApp()
{
    if (!suspendedForExternal)
        return;

    suspendedForExternal = false;
    deviceManager.restartLastAudioDevice();
}

void AudioEngine::setEmergencyMute(bool shouldMute) noexcept
{
    emergencyMuted.store(shouldMute, std::memory_order_relaxed);
}

bool AudioEngine::isEmergencyMuted() const noexcept
{
    return emergencyMuted.load(std::memory_order_relaxed);
}

void AudioEngine::setInputGainLinear(float gain) noexcept
{
    targetInputGain.store(std::clamp(gain, 0.0f, 4.0f), std::memory_order_relaxed);
}

void AudioEngine::setOutputGainLinear(float gain) noexcept
{
    targetOutputGain.store(std::clamp(gain, 0.0f, 1.5f), std::memory_order_relaxed);
}

float AudioEngine::getOutputGainLinear() const noexcept
{
    return targetOutputGain.load(std::memory_order_relaxed);
}

void AudioEngine::setSoftwareMonitoringEnabled(bool enabled) noexcept
{
    softwareMonitoringEnabled.store(enabled, std::memory_order_relaxed);
}

bool AudioEngine::isSoftwareMonitoringEnabled() const noexcept
{
    return softwareMonitoringEnabled.load(std::memory_order_relaxed);
}

void AudioEngine::resetClipIndicators() noexcept
{
    diClipped.store(false, std::memory_order_relaxed);
    outClipped.store(false, std::memory_order_relaxed);
}

AudioTelemetrySnapshot AudioEngine::getTelemetrySnapshot() const
{
    AudioTelemetrySnapshot snap;
    if (auto* dev = deviceManager.getCurrentAudioDevice())
    {
        snap.deviceOpen = dev->isOpen();
        snap.deviceName = dev->getName();
        snap.audioApiName = dev->getTypeName();
        snap.sampleRate = dev->getCurrentSampleRate();
        snap.bufferSize = dev->getCurrentBufferSizeSamples();
        snap.reportedInputLatencySamples = dev->getInputLatencyInSamples();
        snap.reportedOutputLatencySamples = dev->getOutputLatencyInSamples();
        snap.xrunCount = dev->getXRunCount();
    }

    snap.cpuUsagePercent = deviceManager.getCpuUsage() * 100.0;
    snap.diRms = diRms.load(std::memory_order_relaxed);
    snap.diPeak = diPeak.load(std::memory_order_relaxed);
    snap.diClipped = diClipped.load(std::memory_order_relaxed);
    snap.outRms = outRms.load(std::memory_order_relaxed);
    snap.outPeak = outPeak.load(std::memory_order_relaxed);
    snap.outClipped = outClipped.load(std::memory_order_relaxed);
    snap.blocksProcessed = blocksProcessed.load(std::memory_order_relaxed);
    snap.nonFiniteBlocks = nonFiniteBlocks.load(std::memory_order_relaxed);
    snap.emergencyMuted = emergencyMuted.load(std::memory_order_relaxed);
    snap.outputGainLinear = targetOutputGain.load(std::memory_order_relaxed);
    return snap;
}

void AudioEngine::audioDeviceAboutToStart(juce::AudioIODevice* device)
{
    const double sr = (device != nullptr && device->getCurrentSampleRate() > 0.0)
                          ? device->getCurrentSampleRate()
                          : 48000.0;

    smoothedInputGain.reset(sr, 0.020);
    smoothedOutputGain.reset(sr, 0.020);
    smoothedMuteGain.reset(sr, 0.020);

    smoothedInputGain.setCurrentAndTargetValue(targetInputGain.load(std::memory_order_relaxed));
    smoothedOutputGain.setCurrentAndTargetValue(targetOutputGain.load(std::memory_order_relaxed));
    smoothedMuteGain.setCurrentAndTargetValue(emergencyMuted.load(std::memory_order_relaxed) ? 0.0f : 1.0f);
}

void AudioEngine::audioDeviceStopped()
{
    diRms.store(0.0f, std::memory_order_relaxed);
    diPeak.store(0.0f, std::memory_order_relaxed);
    outRms.store(0.0f, std::memory_order_relaxed);
    outPeak.store(0.0f, std::memory_order_relaxed);
}

void AudioEngine::audioDeviceIOCallbackWithContext(const float* const* inputChannelData,
                                                   int numInputChannels,
                                                   float* const* outputChannelData,
                                                   int numOutputChannels,
                                                   int numSamples,
                                                   const juce::AudioIODeviceCallbackContext&)
{
    juce::ScopedNoDenormals noDenormals;

    // Clear all outputs first for absolute safety
    for (int ch = 0; ch < numOutputChannels; ++ch)
    {
        if (outputChannelData[ch] != nullptr)
            juce::FloatVectorOperations::clear(outputChannelData[ch], numSamples);
    }

    const float* diChannel = (numInputChannels > 0 && inputChannelData != nullptr) ? inputChannelData[0] : nullptr;

    smoothedInputGain.setTargetValue(targetInputGain.load(std::memory_order_relaxed));
    smoothedOutputGain.setTargetValue(targetOutputGain.load(std::memory_order_relaxed));
    const bool muted = emergencyMuted.load(std::memory_order_relaxed);
    const bool monitorOn = softwareMonitoringEnabled.load(std::memory_order_relaxed);
    smoothedMuteGain.setTargetValue((muted || !monitorOn) ? 0.0f : 1.0f);

    // Measure DI input
    if (diChannel != nullptr)
    {
        const auto diStats = math::measureBlockMetrics(diChannel, numSamples);
        diRms.store(diStats.rms, std::memory_order_relaxed);
        diPeak.store(diStats.peak, std::memory_order_relaxed);
        if (diStats.clipped)
            diClipped.store(true, std::memory_order_relaxed);
        if (!diStats.allFinite)
            nonFiniteBlocks.fetch_add(1, std::memory_order_relaxed);
    }
    else
    {
        diRms.store(0.0f, std::memory_order_relaxed);
        diPeak.store(0.0f, std::memory_order_relaxed);
    }

    // Safe mono-DI -> stereo output routing with click-free gain & mute ramps
    double outSumSq = 0.0;
    float outPeakVal = 0.0f;
    bool outClip = false;
    bool blockFinite = true;

    for (int i = 0; i < numSamples; ++i)
    {
        const float inGain = smoothedInputGain.getNextValue();
        const float outGain = smoothedOutputGain.getNextValue();
        const float muteGain = smoothedMuteGain.getNextValue();

        float sample = (diChannel != nullptr) ? (diChannel[i] * inGain) : 0.0f;
        sample *= (outGain * muteGain);

        if (!std::isfinite(sample))
        {
            sample = 0.0f;
            blockFinite = false;
        }

        // Hard safety ceiling at +-1.0f to protect ears/monitors
        sample = std::clamp(sample, -1.0f, 1.0f);

        const float absOut = std::abs(sample);
        if (absOut > outPeakVal)
            outPeakVal = absOut;
        if (absOut >= math::kClipThreshold)
            outClip = true;
        outSumSq += static_cast<double>(sample) * static_cast<double>(sample);

        if (numOutputChannels > 0 && outputChannelData[0] != nullptr)
            outputChannelData[0][i] = sample;
        if (numOutputChannels > 1 && outputChannelData[1] != nullptr)
            outputChannelData[1][i] = sample;
    }

    outRms.store(numSamples > 0 ? static_cast<float>(std::sqrt(outSumSq / static_cast<double>(numSamples))) : 0.0f,
                 std::memory_order_relaxed);
    outPeak.store(outPeakVal, std::memory_order_relaxed);
    if (outClip)
        outClipped.store(true, std::memory_order_relaxed);
    if (!blockFinite)
        nonFiniteBlocks.fetch_add(1, std::memory_order_relaxed);

    blocksProcessed.fetch_add(1, std::memory_order_relaxed);
}
} // namespace omnitube
