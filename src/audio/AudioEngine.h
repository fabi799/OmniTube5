#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_audio_devices/juce_audio_devices.h>

#include <atomic>
#include <cstdint>

namespace omnitube
{
struct AudioTelemetrySnapshot
{
    bool deviceOpen = false;
    juce::String deviceName;
    juce::String audioApiName;
    double sampleRate = 0.0;
    int bufferSize = 0;
    int reportedInputLatencySamples = 0;
    int reportedOutputLatencySamples = 0;
    double cpuUsagePercent = 0.0;
    int xrunCount = 0;

    float diRms = 0.0f;
    float diPeak = 0.0f;
    bool diClipped = false;

    float outRms = 0.0f;
    float outPeak = 0.0f;
    bool outClipped = false;

    std::uint64_t blocksProcessed = 0;
    std::uint64_t nonFiniteBlocks = 0;

    bool emergencyMuted = true;
    float outputGainLinear = 0.25f;
};

// Decoupled real-time audio engine (PROJECT_SPEC.md §6, §7).
// Audio callback rules: NO disk I/O, NO network, NO heap allocations, NO blocking locks, NO UI calls.
class AudioEngine final : private juce::AudioIODeviceCallback
{
public:
    AudioEngine();
    ~AudioEngine() override;

    // Initializes WASAPI (and ASIO when compiled in). Prefers Behringer UMC204HD when present.
    // Always starts with emergencyMute = true for safe startup (§7, §32.1).
    [[nodiscard]] juce::String initialiseDefaultDevice();
    void shutdown();

    // Cleanly releases the audio device before launching AmpliTube Standalone (§8.1)
    void suspendForExternalApp();
    void resumeAfterExternalApp();

    void setEmergencyMute(bool shouldMute) noexcept;
    [[nodiscard]] bool isEmergencyMuted() const noexcept;

    void setInputGainLinear(float gain) noexcept;
    void setOutputGainLinear(float gain) noexcept;
    [[nodiscard]] float getOutputGainLinear() const noexcept;

    void setSoftwareMonitoringEnabled(bool enabled) noexcept;
    [[nodiscard]] bool isSoftwareMonitoringEnabled() const noexcept;

    void resetClipIndicators() noexcept;

    [[nodiscard]] AudioTelemetrySnapshot getTelemetrySnapshot() const;
    [[nodiscard]] juce::AudioDeviceManager& getDeviceManager() noexcept { return deviceManager; }

private:
    void audioDeviceIOCallbackWithContext(const float* const* inputChannelData,
                                          int numInputChannels,
                                          float* const* outputChannelData,
                                          int numOutputChannels,
                                          int numSamples,
                                          const juce::AudioIODeviceCallbackContext& context) override;
    void audioDeviceAboutToStart(juce::AudioIODevice* device) override;
    void audioDeviceStopped() override;

    juce::AudioDeviceManager deviceManager;
    bool callbackRegistered = false;
    bool suspendedForExternal = false;

    // Real-time parameters (written on Message Thread, read on Audio Thread)
    std::atomic<bool> emergencyMuted { true };
    std::atomic<bool> softwareMonitoringEnabled { false };
    std::atomic<float> targetInputGain { 1.0f };
    std::atomic<float> targetOutputGain { 0.25f }; // Prudent -12 dBFS initial level

    // Audio-thread-only smoothers (prepared in audioDeviceAboutToStart, no allocations in callback)
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothedInputGain;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothedOutputGain;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothedMuteGain;

    // Lock-free telemetry (written on Audio Thread, read on Message Thread)
    std::atomic<float> diRms { 0.0f };
    std::atomic<float> diPeak { 0.0f };
    std::atomic<bool> diClipped { false };

    std::atomic<float> outRms { 0.0f };
    std::atomic<float> outPeak { 0.0f };
    std::atomic<bool> outClipped { false };

    std::atomic<std::uint64_t> blocksProcessed { 0 };
    std::atomic<std::uint64_t> nonFiniteBlocks { 0 };
};
} // namespace omnitube
