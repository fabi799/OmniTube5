#include "audio/AudioEngine.h"
#include "advanced/ReampEngine.h"
#include "core/AudioMath.h"

#include <algorithm>
#include <cmath>

namespace omnitube
{
AudioEngine::AudioEngine(const AppPaths& paths)
    : sessionRecorder(paths),
      midiController(paths)
{
    pluginHost.setPlayHead(&hostPlayHead);
    prepareInternalBuffers(currentSampleRate, currentBlockSize);
}

AudioEngine::~AudioEngine()
{
    shutdown();
}

void AudioEngine::prepareInternalBuffers(double sampleRate, int blockSize)
{
    currentSampleRate = (sampleRate > 0.0) ? sampleRate : 48000.0;
    currentBlockSize = (blockSize > 0) ? blockSize : 256;
    atomicSampleRate.store(currentSampleRate, std::memory_order_relaxed);

    const int pluginCh = std::max({ 2,
                                    pluginHost.getTotalNumInputChannels(),
                                    pluginHost.getTotalNumOutputChannels() });
    const int allocSamples = std::max(4096, currentBlockSize);
    pluginProcessBuffer.setSize(pluginCh, allocSamples, false, true, false);
    pluginMidiBuffer.ensureSize(2048);

    smoothedInputGain.reset(currentSampleRate, 0.020);
    smoothedOutputGain.reset(currentSampleRate, 0.020);
    smoothedMuteGain.reset(currentSampleRate, 0.020);
    smoothedRefToneGain.reset(currentSampleRate, 0.020);

    metronomeEngine.prepare(currentSampleRate);

    smoothedInputGain.setCurrentAndTargetValue(targetInputGain.load(std::memory_order_relaxed));
    smoothedOutputGain.setCurrentAndTargetValue(targetOutputGain.load(std::memory_order_relaxed));
    const bool muted = emergencyMuted.load(std::memory_order_relaxed)
                    || tunerMuted.load(std::memory_order_relaxed)
                    || transitionMuted.load(std::memory_order_relaxed)
                    || !softwareMonitoringEnabled.load(std::memory_order_relaxed);
    smoothedMuteGain.setCurrentAndTargetValue(muted ? 0.0f : 1.0f);
    smoothedRefToneGain.setCurrentAndTargetValue(0.0f);
}

template <typename Fn>
void AudioEngine::withAudioCallbackPaused(Fn&& fn)
{
    const bool wasRegistered = callbackRegistered;
    const bool deviceRunning = (deviceManager.getCurrentAudioDevice() != nullptr
                                && deviceManager.getCurrentAudioDevice()->isPlaying());

    transitionMuted.store(true, std::memory_order_relaxed);
    if (wasRegistered && deviceRunning)
        juce::Thread::sleep(25); // Allow click-free 20 ms fade-out before pausing RT callback

    if (wasRegistered)
    {
        deviceManager.removeAudioCallback(this);
        callbackRegistered = false;
    }

    fn();

    if (auto* dev = deviceManager.getCurrentAudioDevice())
    {
        currentSampleRate = dev->getCurrentSampleRate() > 0.0 ? dev->getCurrentSampleRate() : currentSampleRate;
        currentBlockSize = dev->getCurrentBufferSizeSamples() > 0 ? dev->getCurrentBufferSizeSamples() : currentBlockSize;
    }

    if (pluginHost.isLoaded())
        pluginHost.prepareForAudio(currentSampleRate, currentBlockSize);
    prepareInternalBuffers(currentSampleRate, currentBlockSize);

    if (wasRegistered && !suspendedForExternal)
    {
        deviceManager.addAudioCallback(this);
        callbackRegistered = true;
    }

    transitionMuted.store(false, std::memory_order_relaxed);
}

int AudioEngine::computeActiveCallbackSlot(const juce::BigInteger& activeInputChannels,
                                           int selectedHardwareChannel) noexcept
{
    if (selectedHardwareChannel < 0 || !activeInputChannels[selectedHardwareChannel])
        return -1;

    int slot = 0;
    for (int ch = 0; ch < selectedHardwareChannel; ++ch)
    {
        if (activeInputChannels[ch])
            ++slot;
    }
    return slot;
}

void AudioEngine::setGuitarInputChannel(int hwChannelIndex)
{
    hwChannelIndex = std::max(0, hwChannelIndex);

    if (auto* dev = deviceManager.getCurrentAudioDevice())
    {
        const auto inNames = dev->getInputChannelNames();
        if (inNames.size() > 0)
            hwChannelIndex = std::clamp(hwChannelIndex, 0, inNames.size() - 1);

        selectedGuitarInputChannel.store(hwChannelIndex, std::memory_order_relaxed);

        auto activeIn = dev->getActiveInputChannels();
        if (!activeIn[hwChannelIndex])
        {
            auto setup = deviceManager.getAudioDeviceSetup();
            setup.useDefaultInputChannels = false;
            setup.inputChannels.setBit(hwChannelIndex);
            deviceManager.setAudioDeviceSetup(setup, true);

            if (auto* updatedDev = deviceManager.getCurrentAudioDevice())
                activeIn = updatedDev->getActiveInputChannels();
        }

        const int slot = computeActiveCallbackSlot(activeIn, hwChannelIndex);
        activeDiCallbackChannelIndex.store(slot, std::memory_order_relaxed);
    }
    else
    {
        selectedGuitarInputChannel.store(hwChannelIndex, std::memory_order_relaxed);
        activeDiCallbackChannelIndex.store(hwChannelIndex, std::memory_order_relaxed);
    }
}

int AudioEngine::getGuitarInputChannel() const noexcept
{
    return selectedGuitarInputChannel.load(std::memory_order_relaxed);
}

juce::StringArray AudioEngine::getAvailableInputChannelNames() const
{
    if (auto* dev = deviceManager.getCurrentAudioDevice())
        return dev->getInputChannelNames();

    return {};
}

juce::String AudioEngine::initialiseDefaultDevice(int preferredGuitarChannel)
{
    // Safe startup defaults (§7, §32.1)
    emergencyMuted.store(true, std::memory_order_relaxed);
    softwareMonitoringEnabled.store(true, std::memory_order_relaxed);
    selectedGuitarInputChannel.store(std::max(0, preferredGuitarChannel), std::memory_order_relaxed);

    juce::String initError = deviceManager.initialiseWithDefaultDevices(2, 2);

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
            setup.inputChannels.setBit(1);
            setup.outputChannels.clear();
            setup.outputChannels.setBit(0);
            setup.outputChannels.setBit(1);

            auto applyErr = deviceManager.setAudioDeviceSetup(setup, true);
            if (applyErr.isNotEmpty())
            {
                // Fallback to 1 input channel if driver rejects 2
                setup.inputChannels.clear();
                setup.inputChannels.setBit(0);
                applyErr = deviceManager.setAudioDeviceSetup(setup, true);
            }

            if (applyErr.isEmpty())
            {
                initError.clear();
                break;
            }
        }
    }

    setGuitarInputChannel(preferredGuitarChannel);

    if (!callbackRegistered)
    {
        deviceManager.addAudioCallback(this);
        callbackRegistered = true;
    }

    return initError;
}

void AudioEngine::shutdown()
{
    midiController.closeMidiInput();
    sessionRecorder.stopRecordingIfActive();
    backingTrackPlayer.setPlaying(false);
    if (callbackRegistered)
    {
        deviceManager.removeAudioCallback(this);
        callbackRegistered = false;
    }
    pluginHost.unloadPlugin();
    deviceManager.closeAudioDevice();
}

bool AudioEngine::loadBackingTrackFile(const juce::File& file, juce::String& outError)
{
    bool ok = false;
    withAudioCallbackPaused([&]
    {
        ok = backingTrackPlayer.loadAudioFile(file, outError);
    });
    return ok;
}

void AudioEngine::unloadBackingTrack()
{
    withAudioCallbackPaused([&]
    {
        backingTrackPlayer.unload();
    });
}

bool AudioEngine::loadStemSet(const ai::StemSetRecord& stemSet, juce::String& outError)
{
    bool ok = false;
    withAudioCallbackPaused([&]
    {
        ok = stemPlayer.loadStemSet(stemSet, outError);
    });
    return ok;
}

void AudioEngine::unloadStemSet()
{
    withAudioCallbackPaused([&]
    {
        stemPlayer.unload();
    });
}

bool AudioEngine::reampDiFileOffline(const juce::File& sourceDiWav,
                                     const juce::File& destWetWav,
                                     juce::String& outError)
{
    if (!pluginHost.isLoaded() || pluginHost.getRawInstance() == nullptr)
    {
        outError = juce::String::fromUTF8("Carga primero AmpliTube 5 VST3 (y tu escena) antes de reampear.");
        return false;
    }

    bool ok = false;
    withAudioCallbackPaused([&]
    {
        ok = advanced::reampDiFileThroughPlugin(sourceDiWav,
                                                destWetWav,
                                                *pluginHost.getRawInstance(),
                                                targetInputGain.load(std::memory_order_relaxed),
                                                targetOutputGain.load(std::memory_order_relaxed),
                                                outError);
    });
    return ok;
}

void AudioEngine::suspendForExternalApp()
{
    emergencyMuted.store(true, std::memory_order_relaxed);
    if (callbackRegistered)
    {
        deviceManager.removeAudioCallback(this);
        callbackRegistered = false;
    }
    deviceManager.closeAudioDevice();
    suspendedForExternal = true;
}

void AudioEngine::resumeAfterExternalApp()
{
    if (!suspendedForExternal)
        return;

    emergencyMuted.store(true, std::memory_order_relaxed); // Always reclaim muted for ear safety
    suspendedForExternal = false;
    deviceManager.restartLastAudioDevice();
    if (!callbackRegistered)
    {
        deviceManager.addAudioCallback(this);
        callbackRegistered = true;
    }
}

bool AudioEngine::loadVst3Plugin(const juce::PluginDescription& description, juce::String& outError)
{
    bool ok = false;
    withAudioCallbackPaused([&]
    {
        pluginBlocksProcessed.store(0, std::memory_order_relaxed);
        nonFiniteBlocks.store(0, std::memory_order_relaxed);
        ok = pluginHost.loadPlugin(description, currentSampleRate, currentBlockSize, outError);
    });
    return ok;
}

bool AudioEngine::loadPluginInstanceForTest(std::unique_ptr<juce::AudioPluginInstance> testInstance,
                                            const juce::PluginDescription& description,
                                            double sampleRate,
                                            int maxBlockSize)
{
    bool ok = false;
    withAudioCallbackPaused([&]
    {
        currentSampleRate = sampleRate > 0.0 ? sampleRate : 48000.0;
        currentBlockSize = maxBlockSize > 0 ? maxBlockSize : 256;
        pluginBlocksProcessed.store(0, std::memory_order_relaxed);
        nonFiniteBlocks.store(0, std::memory_order_relaxed);
        ok = pluginHost.loadPluginInstanceForTest(std::move(testInstance), description, currentSampleRate, currentBlockSize);
    });
    return ok;
}

void AudioEngine::unloadVst3Plugin()
{
    withAudioCallbackPaused([&]
    {
        pluginHost.unloadPlugin();
        pluginBlocksProcessed.store(0, std::memory_order_relaxed);
    });
}

bool AudioEngine::capturePluginState(juce::MemoryBlock& outState)
{
    bool ok = false;
    withAudioCallbackPaused([&]
    {
        ok = pluginHost.captureState(outState);
    });
    return ok;
}

bool AudioEngine::restorePluginState(const juce::MemoryBlock& state, juce::String& outError)
{
    bool ok = false;
    withAudioCallbackPaused([&]
    {
        pluginBlocksProcessed.store(0, std::memory_order_relaxed);
        nonFiniteBlocks.store(0, std::memory_order_relaxed);
        ok = pluginHost.restoreState(state, outError);
    });
    return ok;
}

bool AudioEngine::enqueueAutomationMidiMessage(const juce::MidiMessage& msg) noexcept
{
    const int sz = msg.getRawDataSize();
    if (sz <= 0 || sz > 3)
        return false;

    const auto scope = automationMidiFifo.write(1);
    if (scope.blockSize1 <= 0)
        return false;

    const auto* raw = msg.getRawData();
    auto& slot = automationMidiRing[static_cast<size_t>(scope.startIndex1)];
    slot.b0 = raw[0];
    slot.b1 = (sz >= 2) ? raw[1] : 0;
    slot.b2 = (sz >= 3) ? raw[2] : 0;
    slot.size = static_cast<std::uint8_t>(sz);
    return true;
}

bool AudioEngine::restoreAutomatedSceneState(const juce::MemoryBlock& state,
                                             float inputGainLinear,
                                             float safeOutputGainLinear,
                                             juce::String& outError)
{
    if (!restorePluginState(state, outError))
        return false;

    // Never unmute emergencyMute; clamp output gain strictly to a safe automated ceiling
    setInputGainLinear(std::clamp(std::isfinite(inputGainLinear) ? inputGainLinear : 1.0f, 0.0f, 2.0f));
    setOutputGainLinear(std::clamp(std::isfinite(safeOutputGainLinear) ? safeOutputGainLinear : 0.25f, 0.0f, 0.50f));
    return true;
}

void AudioEngine::drainAutomationMidiToRtBuffer(juce::MidiBuffer& destBuffer) noexcept
{
    const int ready = automationMidiFifo.getNumReady();
    if (ready <= 0)
        return;

    const auto scope = automationMidiFifo.read(ready);
    for (int i = 0; i < scope.blockSize1; ++i)
    {
        const auto& ev = automationMidiRing[static_cast<size_t>(scope.startIndex1 + i)];
        if (ev.size >= 1 && ev.size <= 3)
        {
            const std::uint8_t raw[3] = { ev.b0, ev.b1, ev.b2 };
            destBuffer.addEvent(raw, static_cast<int>(ev.size), 0);
        }
    }
    for (int i = 0; i < scope.blockSize2; ++i)
    {
        const auto& ev = automationMidiRing[static_cast<size_t>(scope.startIndex2 + i)];
        if (ev.size >= 1 && ev.size <= 3)
        {
            const std::uint8_t raw[3] = { ev.b0, ev.b1, ev.b2 };
            destBuffer.addEvent(raw, static_cast<int>(ev.size), 0);
        }
    }
}

void AudioEngine::setPluginBypassed(bool bypassed) noexcept
{
    pluginBypassed.store(bypassed, std::memory_order_relaxed);
}

bool AudioEngine::isPluginBypassed() const noexcept
{
    return pluginBypassed.load(std::memory_order_relaxed);
}

void AudioEngine::setEmergencyMute(bool shouldMute) noexcept
{
    emergencyMuted.store(shouldMute, std::memory_order_relaxed);
}

bool AudioEngine::isEmergencyMuted() const noexcept
{
    return emergencyMuted.load(std::memory_order_relaxed);
}

void AudioEngine::setTunerMute(bool shouldMute) noexcept
{
    tunerMuted.store(shouldMute, std::memory_order_relaxed);
}

bool AudioEngine::isTunerMuteActive() const noexcept
{
    return tunerMuted.load(std::memory_order_relaxed);
}

void AudioEngine::setReferenceTone(bool enabled, double frequencyHz, float gainLinear) noexcept
{
    referenceToneFrequencyHz.store(std::clamp(frequencyHz, 25.0, 2000.0), std::memory_order_relaxed);
    // Hard safety cap at 0.12f (-18.4 dBFS) for comfortable ear-safe tuning reference (§10)
    referenceToneGainLinear.store(std::clamp(gainLinear, 0.0f, 0.12f), std::memory_order_relaxed);
    referenceToneEnabled.store(enabled, std::memory_order_relaxed);
}

bool AudioEngine::isReferenceToneEnabled() const noexcept
{
    return referenceToneEnabled.load(std::memory_order_relaxed);
}

bool AudioEngine::copyRecentDiSamples(float* destBuffer, int numSamples, double& outSampleRate) const noexcept
{
    outSampleRate = atomicSampleRate.load(std::memory_order_relaxed);
    if (destBuffer == nullptr || numSamples <= 0 || static_cast<size_t>(numSamples) > kDiRingCapacity)
        return false;

    const std::uint64_t written = diRingWriteCount.load(std::memory_order_acquire);
    if (written < static_cast<std::uint64_t>(numSamples))
        return false;

    const std::uint64_t startPos = written - static_cast<std::uint64_t>(numSamples);
    for (int i = 0; i < numSamples; ++i)
    {
        const size_t idx = static_cast<size_t>((startPos + static_cast<std::uint64_t>(i)) & (kDiRingCapacity - 1));
        destBuffer[i] = diRingBuffer[idx];
    }

    return true;
}

bool AudioEngine::copyRecentWetSamples(float* destBuffer, int numSamples, double& outSampleRate) const noexcept
{
    outSampleRate = atomicSampleRate.load(std::memory_order_relaxed);
    if (destBuffer == nullptr || numSamples <= 0 || static_cast<size_t>(numSamples) > kDiRingCapacity)
        return false;

    const std::uint64_t written = wetRingWriteCount.load(std::memory_order_acquire);
    if (written < static_cast<std::uint64_t>(numSamples))
        return false;

    const std::uint64_t startPos = written - static_cast<std::uint64_t>(numSamples);
    for (int i = 0; i < numSamples; ++i)
    {
        const size_t idx = static_cast<size_t>((startPos + static_cast<std::uint64_t>(i)) & (kDiRingCapacity - 1));
        destBuffer[i] = wetRingBuffer[idx];
    }

    return true;
}

void AudioEngine::setInputGainLinear(float gain) noexcept
{
    targetInputGain.store(std::clamp(gain, 0.0f, 4.0f), std::memory_order_relaxed);
}

float AudioEngine::getInputGainLinear() const noexcept
{
    return targetInputGain.load(std::memory_order_relaxed);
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
    snap.suspendedForStandalone = suspendedForExternal;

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

    snap.pluginLoaded = pluginHost.isLoaded();
    snap.pluginBypassed = pluginBypassed.load(std::memory_order_relaxed);
    if (snap.pluginLoaded)
    {
        snap.pluginName = pluginHost.getLoadedDescription().name;
        snap.pluginVersion = pluginHost.getLoadedDescription().version;
        snap.pluginLatencySamples = pluginHost.getLatencySamples();
    }
    snap.pluginBlocksProcessed = pluginBlocksProcessed.load(std::memory_order_relaxed);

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
    snap.softwareMonitoringEnabled = softwareMonitoringEnabled.load(std::memory_order_relaxed);
    snap.inputGainLinear = targetInputGain.load(std::memory_order_relaxed);
    snap.outputGainLinear = targetOutputGain.load(std::memory_order_relaxed);

    snap.selectedGuitarInputChannel = selectedGuitarInputChannel.load(std::memory_order_relaxed);
    if (auto* dev = deviceManager.getCurrentAudioDevice())
    {
        const auto names = dev->getInputChannelNames();
        if (snap.selectedGuitarInputChannel >= 0 && snap.selectedGuitarInputChannel < names.size())
            snap.selectedGuitarInputName = names[snap.selectedGuitarInputChannel];
    }
    if (snap.selectedGuitarInputName.isEmpty())
        snap.selectedGuitarInputName = "IN " + juce::String(snap.selectedGuitarInputChannel + 1);
    return snap;
}

void AudioEngine::audioDeviceAboutToStart(juce::AudioIODevice* device)
{
    const double sr = (device != nullptr && device->getCurrentSampleRate() > 0.0)
                          ? device->getCurrentSampleRate()
                          : 48000.0;
    const int bs = (device != nullptr && device->getCurrentBufferSizeSamples() > 0)
                       ? device->getCurrentBufferSizeSamples()
                       : 256;

    if (device != nullptr)
    {
        const auto activeIn = device->getActiveInputChannels();
        const int desiredHw = selectedGuitarInputChannel.load(std::memory_order_relaxed);
        int slot = computeActiveCallbackSlot(activeIn, desiredHw);
        const auto inNames = device->getInputChannelNames();
        if (slot < 0 && inNames.size() > 0 && desiredHw >= inNames.size() && activeIn.countNumberOfSetBits() > 0)
            slot = 0;
        activeDiCallbackChannelIndex.store(slot, std::memory_order_relaxed);
    }

    if (pluginHost.isLoaded())
        pluginHost.prepareForAudio(sr, bs);

    prepareInternalBuffers(sr, bs);
}

void AudioEngine::audioDeviceStopped()
{
    diRms.store(0.0f, std::memory_order_relaxed);
    diPeak.store(0.0f, std::memory_order_relaxed);
    outRms.store(0.0f, std::memory_order_relaxed);
    outPeak.store(0.0f, std::memory_order_relaxed);
}

void AudioEngine::processSyntheticBlockForTest(const float* monoDiIn,
                                               float* outLeft,
                                               float* outRight,
                                               int numSamples)
{
    // Snap smoothers for deterministic single-block unit assertions
    smoothedInputGain.setCurrentAndTargetValue(targetInputGain.load(std::memory_order_relaxed));
    smoothedOutputGain.setCurrentAndTargetValue(targetOutputGain.load(std::memory_order_relaxed));
    const bool muted = emergencyMuted.load(std::memory_order_relaxed)
                    || tunerMuted.load(std::memory_order_relaxed)
                    || transitionMuted.load(std::memory_order_relaxed)
                    || !softwareMonitoringEnabled.load(std::memory_order_relaxed);
    smoothedMuteGain.setCurrentAndTargetValue(muted ? 0.0f : 1.0f);
    const bool refActive = referenceToneEnabled.load(std::memory_order_relaxed)
                        && !emergencyMuted.load(std::memory_order_relaxed);
    smoothedRefToneGain.setCurrentAndTargetValue(refActive ? referenceToneGainLinear.load(std::memory_order_relaxed) : 0.0f);

    processAudioBlockInternal(monoDiIn, outLeft, outRight, numSamples);
}

void AudioEngine::processMultiChannelSyntheticBlockForTest(const float* const* inputChannels,
                                                           int numInputChannels,
                                                           float* outLeft,
                                                           float* outRight,
                                                           int numSamples)
{
    const int diSlot = activeDiCallbackChannelIndex.load(std::memory_order_relaxed);
    const float* diChannel = (inputChannels != nullptr && diSlot >= 0 && diSlot < numInputChannels)
                                 ? inputChannels[diSlot]
                                 : nullptr;
    processSyntheticBlockForTest(diChannel, outLeft, outRight, numSamples);
}

void AudioEngine::processAudioBlockInternal(const float* diChannel,
                                            float* outLeft,
                                            float* outRight,
                                            int numSamples) noexcept
{
    if (numSamples <= 0)
        return;

    const std::int64_t cbStartTicks = juce::Time::getHighResolutionTicks();
    atomicBlockSize.store(numSamples, std::memory_order_relaxed);

    smoothedInputGain.setTargetValue(targetInputGain.load(std::memory_order_relaxed));
    smoothedOutputGain.setTargetValue(targetOutputGain.load(std::memory_order_relaxed));
    const bool muted = emergencyMuted.load(std::memory_order_relaxed)
                    || tunerMuted.load(std::memory_order_relaxed)
                    || transitionMuted.load(std::memory_order_relaxed)
                    || !softwareMonitoringEnabled.load(std::memory_order_relaxed);
    smoothedMuteGain.setTargetValue(muted ? 0.0f : 1.0f);

    const bool refActive = referenceToneEnabled.load(std::memory_order_relaxed)
                        && !emergencyMuted.load(std::memory_order_relaxed);
    smoothedRefToneGain.setTargetValue(refActive ? referenceToneGainLinear.load(std::memory_order_relaxed) : 0.0f);

    // 1. Measure clean DI input & push into wait-free DI ring buffer for OmniTune (pre-gain, pre-VST3)
    if (diChannel != nullptr)
    {
        std::uint64_t wPos = diRingWriteCount.load(std::memory_order_relaxed);
        for (int i = 0; i < numSamples; ++i)
        {
            const float raw = std::isfinite(diChannel[i]) ? diChannel[i] : 0.0f;
            diRingBuffer[static_cast<size_t>(wPos & (kDiRingCapacity - 1))] = raw;
            ++wPos;
        }
        diRingWriteCount.store(wPos, std::memory_order_release);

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

    // 2. Populate pre-allocated working buffer with gained DI (zero allocations)
    const int safeSamples = std::min(numSamples, pluginProcessBuffer.getNumSamples());
    const int bufChannels = pluginProcessBuffer.getNumChannels();
    for (int ch = 0; ch < bufChannels; ++ch)
        pluginProcessBuffer.clear(ch, 0, safeSamples);

    float* ch0 = pluginProcessBuffer.getWritePointer(0);
    float* ch1 = (bufChannels > 1) ? pluginProcessBuffer.getWritePointer(1) : nullptr;
    const bool duplicateInputToCh1 = (pluginHost.isLoaded() && pluginHost.getTotalNumInputChannels() > 1);

    for (int i = 0; i < safeSamples; ++i)
    {
        const float inGain = smoothedInputGain.getNextValue();
        float s = (diChannel != nullptr) ? (diChannel[i] * inGain) : 0.0f;
        if (!std::isfinite(s))
            s = 0.0f;
        ch0[i] = s;
        if (ch1 != nullptr)
            ch1[i] = duplicateInputToCh1 ? s : s;
    }

    // 3. Update VST3 HostPlayHead and process through hosted VST3 plugin when loaded and not bypassed
    const auto metroTel = metronomeEngine.getTelemetry();
    hostPlayHead.updateFromRt(metroTel.running,
                              metroTel.currentBpm,
                              metroTel.beatsPerBar,
                              metroTel.beatUnit,
                              transportSampleCounter,
                              currentSampleRate,
                              metroTel.ppqPosition);
    transportSampleCounter += safeSamples;

    const bool runPlugin = pluginHost.isLoaded() && !pluginBypassed.load(std::memory_order_relaxed);
    if (runPlugin)
    {
        pluginMidiBuffer.clear();
        midiController.drainMidiToRtBuffer(pluginMidiBuffer);
        drainAutomationMidiToRtBuffer(pluginMidiBuffer);
        const int activeCh = std::min(bufChannels,
                                      std::max({ 2,
                                                 pluginHost.getTotalNumInputChannels(),
                                                 pluginHost.getTotalNumOutputChannels() }));
        juce::AudioBuffer<float> blockView(pluginProcessBuffer.getArrayOfWritePointers(),
                                           activeCh,
                                           safeSamples);
        pluginHost.processBlock(blockView, pluginMidiBuffer);
        pluginBlocksProcessed.fetch_add(1, std::memory_order_relaxed);
    }

    // 4. Output gain, emergency mute ramp, finite guard, hard safety ceiling, and stereo metering
    const float* srcL = pluginProcessBuffer.getReadPointer(0);
    const float* srcR = (bufChannels > 1 && (!runPlugin || pluginHost.getTotalNumOutputChannels() > 1))
                            ? pluginProcessBuffer.getReadPointer(1)
                            : srcL;

    double outSumSq = 0.0;
    float outPeakVal = 0.0f;
    bool outClip = false;
    bool blockFinite = true;

    const double refFreq = referenceToneFrequencyHz.load(std::memory_order_relaxed);
    const double refPhaseInc = (currentSampleRate > 0.0)
        ? (2.0 * juce::MathConstants<double>::pi * refFreq / currentSampleRate)
        : 0.0;

    std::uint64_t wetPos = wetRingWriteCount.load(std::memory_order_relaxed);
    for (int i = 0; i < safeSamples; ++i)
    {
        const float scale = smoothedOutputGain.getNextValue() * smoothedMuteGain.getNextValue();
        const float refGain = smoothedRefToneGain.getNextValue();
        float refSample = 0.0f;
        if (refGain > 1.0e-6f)
        {
            refSample = static_cast<float>(std::sin(referenceTonePhase)) * refGain;
            referenceTonePhase += refPhaseInc;
            if (referenceTonePhase >= 2.0 * juce::MathConstants<double>::pi)
                referenceTonePhase -= 2.0 * juce::MathConstants<double>::pi;
        }

        float l = srcL[i] * scale + refSample;
        float r = srcR[i] * scale + refSample;

        if (!std::isfinite(l))
        {
            l = 0.0f;
            blockFinite = false;
        }
        if (!std::isfinite(r))
        {
            r = 0.0f;
            blockFinite = false;
        }

        l = std::clamp(l, -1.0f, 1.0f);
        r = std::clamp(r, -1.0f, 1.0f);

        const float absPeak = std::max(std::abs(l), std::abs(r));
        if (absPeak > outPeakVal)
            outPeakVal = absPeak;
        if (absPeak >= math::kClipThreshold)
            outClip = true;

        outSumSq += 0.5 * (static_cast<double>(l) * static_cast<double>(l)
                         + static_cast<double>(r) * static_cast<double>(r));

        if (outLeft != nullptr)
            outLeft[i] = l;
        if (outRight != nullptr)
            outRight[i] = r;

        // Capture clean mono Wet guitar (pre-metronome, pre-backing-track) for Tone Lab DI vs Wet FFT
        wetRingBuffer[static_cast<size_t>(wetPos & (kDiRingCapacity - 1))] = 0.5f * (l + r);
        ++wetPos;
    }
    wetRingWriteCount.store(wetPos, std::memory_order_release);

    // 4b. Lock-free capture of clean DI (mono) + clean Wet guitar (stereo) BEFORE looper/metronome/backing track
    sessionRecorder.pushAudioFromRtThread(diChannel, outLeft, outRight, safeSamples);

    // 4c. Bar-synced stereo Looper (records clean Wet guitar, mixes playback post-VST3 outside DI ring)
    if (!emergencyMuted.load(std::memory_order_relaxed))
        looperEngine.processBlock(outLeft, outRight, safeSamples, currentSampleRate, metroTel);

    // 5. Mix sample-clock metronome & backing track strictly AFTER AmpliTube VST3 & DI/Wet capture
    //    (gated only by emergencyMute so guitarist can hear click/track while practicing)
    if (!emergencyMuted.load(std::memory_order_relaxed))
    {
        const bool metroActive = metronomeEngine.isRunning();
        const bool trackActive = backingTrackPlayer.isPlaying();
        const bool stemsActive = stemPlayer.isPlaying();
        if (metroActive)
            metronomeEngine.renderBlockAdd(outLeft, outRight, safeSamples);
        if (trackActive)
            backingTrackPlayer.renderBlockAdd(outLeft, outRight, safeSamples, currentSampleRate);
        if (stemsActive)
            stemPlayer.renderBlockAdd(outLeft, outRight, safeSamples, currentSampleRate);

        if (metroActive || trackActive)
        {
            for (int i = 0; i < safeSamples; ++i)
            {
                if (outLeft != nullptr)
                    outLeft[i] = std::clamp(outLeft[i], -1.0f, 1.0f);
                if (outRight != nullptr)
                    outRight[i] = std::clamp(outRight[i], -1.0f, 1.0f);
            }
        }
    }

    outRms.store(safeSamples > 0 ? static_cast<float>(std::sqrt(outSumSq / static_cast<double>(safeSamples))) : 0.0f,
                 std::memory_order_relaxed);
    outPeak.store(outPeakVal, std::memory_order_relaxed);
    if (outClip)
        outClipped.store(true, std::memory_order_relaxed);
    if (!blockFinite)
        nonFiniteBlocks.fetch_add(1, std::memory_order_relaxed);

    blocksProcessed.fetch_add(1, std::memory_order_relaxed);

    // Record lock-free RT callback execution time (zero allocations, zero logging)
    const std::int64_t cbEndTicks = juce::Time::getHighResolutionTicks();
    const double elapsedSec = juce::Time::highResolutionTicksToSeconds(cbEndTicks - cbStartTicks);
    const std::uint32_t elapsedNs = static_cast<std::uint32_t>(
        std::clamp(elapsedSec * 1.0e9, 0.0, 4.0e9));
    lastCallbackDurationNs.store(elapsedNs, std::memory_order_relaxed);
    const std::uint64_t idx = callbackTimingCount.fetch_add(1, std::memory_order_relaxed);
    callbackDurationsNs[static_cast<size_t>(idx & (kCallbackTimingRingSize - 1))].store(elapsedNs, std::memory_order_relaxed);

    std::uint32_t prevMax = maxCallbackDurationNs.load(std::memory_order_relaxed);
    while (elapsedNs > prevMax && !maxCallbackDurationNs.compare_exchange_weak(prevMax, elapsedNs, std::memory_order_relaxed)) {}

    if (currentSampleRate > 0.0)
    {
        const double budgetNs = (static_cast<double>(numSamples) / currentSampleRate) * 1.0e9;
        if (static_cast<double>(elapsedNs) > budgetNs)
            callbackBudgetOverruns.fetch_add(1, std::memory_order_relaxed);
    }
}

AudioCallbackTimingStats AudioEngine::getCallbackTimingStats() const noexcept
{
    AudioCallbackTimingStats st;
    const std::uint64_t total = callbackTimingCount.load(std::memory_order_relaxed);
    st.sampleCount = total;
    st.lastCallbackUs = static_cast<double>(lastCallbackDurationNs.load(std::memory_order_relaxed)) / 1000.0;
    st.maxCallbackUs = static_cast<double>(maxCallbackDurationNs.load(std::memory_order_relaxed)) / 1000.0;
    st.overrunCount = callbackBudgetOverruns.load(std::memory_order_relaxed);

    const double sr = atomicSampleRate.load(std::memory_order_relaxed);
    const int bs = atomicBlockSize.load(std::memory_order_relaxed);
    st.budgetUs = (sr > 0.0) ? (static_cast<double>(bs) / sr * 1.0e6) : 0.0;

    const size_t n = static_cast<size_t>(std::min<std::uint64_t>(total, kCallbackTimingRingSize));
    if (n > 0)
    {
        std::array<double, kCallbackTimingRingSize> sorted {};
        for (size_t i = 0; i < n; ++i)
            sorted[i] = static_cast<double>(callbackDurationsNs[i].load(std::memory_order_relaxed)) / 1000.0;
        std::sort(sorted.begin(), sorted.begin() + static_cast<std::ptrdiff_t>(n));
        auto pct = [&](double p) -> double
        {
            const size_t idx = static_cast<size_t>(std::round(p * static_cast<double>(n - 1)));
            return sorted[std::min(idx, n - 1)];
        };
        st.p50CallbackUs = pct(0.50);
        st.p95CallbackUs = pct(0.95);
        st.p99CallbackUs = pct(0.99);
    }
    return st;
}

void AudioEngine::resetCallbackTimingStats() noexcept
{
    callbackTimingCount.store(0, std::memory_order_relaxed);
    lastCallbackDurationNs.store(0, std::memory_order_relaxed);
    maxCallbackDurationNs.store(0, std::memory_order_relaxed);
    callbackBudgetOverruns.store(0, std::memory_order_relaxed);
    for (auto& slot : callbackDurationsNs)
        slot.store(0, std::memory_order_relaxed);
}

void AudioEngine::audioDeviceIOCallbackWithContext(const float* const* inputChannelData,
                                                   int numInputChannels,
                                                   float* const* outputChannelData,
                                                   int numOutputChannels,
                                                   int numSamples,
                                                   const juce::AudioIODeviceCallbackContext&)
{
    juce::ScopedNoDenormals noDenormals;

    for (int ch = 0; ch < numOutputChannels; ++ch)
    {
        if (outputChannelData[ch] != nullptr)
            juce::FloatVectorOperations::clear(outputChannelData[ch], numSamples);
    }

    const int diSlot = activeDiCallbackChannelIndex.load(std::memory_order_relaxed);
    const float* diChannel = (inputChannelData != nullptr && diSlot >= 0 && diSlot < numInputChannels)
                                 ? inputChannelData[diSlot]
                                 : nullptr;
    float* outL = (numOutputChannels > 0 && outputChannelData != nullptr) ? outputChannelData[0] : nullptr;
    float* outR = (numOutputChannels > 1 && outputChannelData != nullptr) ? outputChannelData[1] : nullptr;

    processAudioBlockInternal(diChannel, outL, outR, numSamples);
}
} // namespace omnitube
