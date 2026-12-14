#pragma once

#include "advanced/LooperEngine.h"
#include "advanced/MidiControllerManager.h"
#include "amplitube/Vst3PluginHost.h"
#include "audio/StemPlayer.h"
#include "core/AppPaths.h"
#include "practice/BackingTrackPlayer.h"
#include "practice/MetronomeEngine.h"
#include "practice/SessionRecorder.h"

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_audio_devices/juce_audio_devices.h>

#include <array>
#include <atomic>
#include <cstdint>
#include <memory>

namespace omnitube
{
struct AudioTelemetrySnapshot
{
    bool deviceOpen = false;
    bool suspendedForStandalone = false;
    juce::String deviceName;
    juce::String audioApiName;
    double sampleRate = 0.0;
    int bufferSize = 0;
    int reportedInputLatencySamples = 0;
    int reportedOutputLatencySamples = 0;
    double cpuUsagePercent = 0.0;
    int xrunCount = 0;

    bool pluginLoaded = false;
    bool pluginBypassed = false;
    juce::String pluginName;
    juce::String pluginVersion;
    int pluginLatencySamples = 0;
    std::uint64_t pluginBlocksProcessed = 0;

    float diRms = 0.0f;
    float diPeak = 0.0f;
    bool diClipped = false;

    float outRms = 0.0f;
    float outPeak = 0.0f;
    bool outClipped = false;

    std::uint64_t blocksProcessed = 0;
    std::uint64_t nonFiniteBlocks = 0;

    bool emergencyMuted = true;
    bool softwareMonitoringEnabled = true;
    float inputGainLinear = 1.0f;
    float outputGainLinear = 0.25f;

    int selectedGuitarInputChannel = 0;
    juce::String selectedGuitarInputName;
};

struct AudioCallbackTimingStats
{
    double lastCallbackUs = 0.0;
    double p50CallbackUs = 0.0;
    double p95CallbackUs = 0.0;
    double p99CallbackUs = 0.0;
    double maxCallbackUs = 0.0;
    double budgetUs = 0.0;
    std::uint64_t overrunCount = 0;
    std::uint64_t sampleCount = 0;
};

// Decoupled real-time audio engine hosting Vst3PluginHost (PROJECT_SPEC.md §6, §7, §8.3, §9.7).
// Audio callback rules: NO disk I/O, NO network, NO heap allocations, NO blocking locks, NO UI calls.
class AudioEngine final : private juce::AudioIODeviceCallback
{
public:
    explicit AudioEngine(const AppPaths& paths = AppPaths {});
    ~AudioEngine() override;

    // Initializes WASAPI (and ASIO when compiled in). Prefers Behringer UMC204HD when present.
    // Always starts with emergencyMuted = true for safe startup (§7, §32.1).
    [[nodiscard]] juce::String initialiseDefaultDevice(int preferredGuitarChannel = 0);
    void shutdown();

    // Explicit physical guitar input channel isolation (prevents mic bleed on multi-input interfaces like UMC204HD)
    [[nodiscard]] static int computeActiveCallbackSlot(const juce::BigInteger& activeInputChannels,
                                                       int selectedHardwareChannel) noexcept;
    void setGuitarInputChannel(int hwChannelIndex);
    [[nodiscard]] int getGuitarInputChannel() const noexcept;
    [[nodiscard]] juce::StringArray getAvailableInputChannelNames() const;

    // Cleanly releases the audio device before launching AmpliTube Standalone (§8.1)
    void suspendForExternalApp();
    void resumeAfterExternalApp();
    [[nodiscard]] bool isSuspendedForExternalApp() const noexcept { return suspendedForExternal; }

    // Plugin host lifecycle (Message Thread only; safely pauses RT callback with fade-out/fade-in)
    [[nodiscard]] bool loadVst3Plugin(const juce::PluginDescription& description, juce::String& outError);
    [[nodiscard]] bool loadPluginInstanceForTest(std::unique_ptr<juce::AudioPluginInstance> testInstance,
                                                 const juce::PluginDescription& description,
                                                 double sampleRate,
                                                 int maxBlockSize);
    void unloadVst3Plugin();

    [[nodiscard]] bool capturePluginState(juce::MemoryBlock& outState);
    [[nodiscard]] bool restorePluginState(const juce::MemoryBlock& state, juce::String& outError);

    // Lock-free SPSC MIDI PC/CC injection for lightweight scene automation (Message Thread -> RT Thread, zero callback pause)
    bool enqueueAutomationMidiMessage(const juce::MidiMessage& msg) noexcept;

    // Safe automated snapshot restore: restores state off-RT and clamps output gain without ever touching emergencyMute
    [[nodiscard]] bool restoreAutomatedSceneState(const juce::MemoryBlock& state,
                                                  float inputGainLinear,
                                                  float safeOutputGainLinear,
                                                  juce::String& outError);

    [[nodiscard]] bool isPluginLoaded() const noexcept { return pluginHost.isLoaded(); }
    [[nodiscard]] juce::AudioPluginInstance* getActivePluginInstance() noexcept { return pluginHost.getRawInstance(); }

    void setPluginBypassed(bool bypassed) noexcept;
    [[nodiscard]] bool isPluginBypassed() const noexcept;

    void setEmergencyMute(bool shouldMute) noexcept;
    [[nodiscard]] bool isEmergencyMuted() const noexcept;

    void setTunerMute(bool shouldMute) noexcept;
    [[nodiscard]] bool isTunerMuteActive() const noexcept;

    // Safe reference tone generator (capped at -18.4 dBFS linear 0.12f, gated by emergencyMute)
    void setReferenceTone(bool enabled, double frequencyHz, float gainLinear = 0.08f) noexcept;
    [[nodiscard]] bool isReferenceToneEnabled() const noexcept;

    // Wait-free read of the most recent raw clean DI or clean Wet samples (never blocks RT audio)
    [[nodiscard]] bool copyRecentDiSamples(float* destBuffer, int numSamples, double& outSampleRate) const noexcept;
    [[nodiscard]] bool copyRecentWetSamples(float* destBuffer, int numSamples, double& outSampleRate) const noexcept;

    void setInputGainLinear(float gain) noexcept;
    [[nodiscard]] float getInputGainLinear() const noexcept;

    void setOutputGainLinear(float gain) noexcept;
    [[nodiscard]] float getOutputGainLinear() const noexcept;

    void setSoftwareMonitoringEnabled(bool enabled) noexcept;
    [[nodiscard]] bool isSoftwareMonitoringEnabled() const noexcept;

    void resetClipIndicators() noexcept;

    // Deterministic offline test hooks exercising the exact RT audio routing path without hardware
    void processSyntheticBlockForTest(const float* monoDiIn,
                                      float* outLeft,
                                      float* outRight,
                                      int numSamples);
    void processMultiChannelSyntheticBlockForTest(const float* const* inputChannels,
                                                  int numInputChannels,
                                                  float* outLeft,
                                                  float* outRight,
                                                  int numSamples);

    [[nodiscard]] practice::MetronomeEngine& getMetronome() noexcept { return metronomeEngine; }
    [[nodiscard]] practice::MetronomeTelemetry getMetronomeTelemetry() const noexcept { return metronomeEngine.getTelemetry(); }

    // Backing track player (decoded off-RT under callback pause, played post-VST3 outside DI ring)
    [[nodiscard]] bool loadBackingTrackFile(const juce::File& file, juce::String& outError);
    void unloadBackingTrack();
    [[nodiscard]] practice::BackingTrackPlayer& getBackingTrackPlayer() noexcept { return backingTrackPlayer; }
    [[nodiscard]] practice::BackingTrackTelemetry getBackingTrackTelemetry() const noexcept { return backingTrackPlayer.getTelemetry(); }

    // Local-AI synchronized multi-stem player (decoded off-RT under callback pause, played post-VST3 outside DI ring)
    [[nodiscard]] bool loadStemSet(const ai::StemSetRecord& stemSet, juce::String& outError);
    void unloadStemSet();
    [[nodiscard]] audio::StemPlayer& getStemPlayer() noexcept { return stemPlayer; }
    [[nodiscard]] audio::StemPlayerTelemetry getStemPlayerTelemetry() const noexcept { return stemPlayer.getTelemetry(); }

    // Simultaneous DI + Wet lock-free session recorder (all disk I/O off-RT)
    [[nodiscard]] practice::SessionRecorder& getSessionRecorder() noexcept { return sessionRecorder; }
    [[nodiscard]] practice::RecorderTelemetry getRecorderTelemetry() const { return sessionRecorder.getTelemetry(); }

    // Bar-synced stereo Looper, non-destructive offline Reamping, and MIDI controller (§8, §14, §20)
    [[nodiscard]] advanced::LooperEngine& getLooper() noexcept { return looperEngine; }
    [[nodiscard]] advanced::LooperTelemetry getLooperTelemetry() const noexcept { return looperEngine.getTelemetry(); }
    [[nodiscard]] advanced::MidiControllerManager& getMidiController() noexcept { return midiController; }
    [[nodiscard]] bool reampDiFileOffline(const juce::File& sourceDiWav,
                                          const juce::File& destWetWav,
                                          juce::String& outError);

    [[nodiscard]] AudioTelemetrySnapshot getTelemetrySnapshot() const;
    [[nodiscard]] AudioCallbackTimingStats getCallbackTimingStats() const noexcept;
    void resetCallbackTimingStats() noexcept;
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

    void processAudioBlockInternal(const float* diChannel,
                                   float* outLeft,
                                   float* outRight,
                                   int numSamples) noexcept;
    void drainAutomationMidiToRtBuffer(juce::MidiBuffer& destBuffer) noexcept;
    void prepareInternalBuffers(double sampleRate, int blockSize);

    template <typename Fn>
    void withAudioCallbackPaused(Fn&& fn);

    // Lock-free AudioPlayHead exposing OmniTube metronome tempo/beat/PPQ to hosted VST3 plugins (§12)
    class HostPlayHead final : public juce::AudioPlayHead
    {
    public:
        void updateFromRt(bool playing, double bpmVal, int num, int den,
                          std::int64_t samplePos, double sr, double ppq) noexcept
        {
            isPlaying.store(playing, std::memory_order_relaxed);
            bpm.store(bpmVal, std::memory_order_relaxed);
            tsNum.store(num, std::memory_order_relaxed);
            tsDen.store(den, std::memory_order_relaxed);
            timeInSamples.store(samplePos, std::memory_order_relaxed);
            sampleRate.store(sr, std::memory_order_relaxed);
            ppqPosition.store(ppq, std::memory_order_relaxed);
        }

        [[nodiscard]] juce::Optional<PositionInfo> getPosition() const override
        {
            PositionInfo info;
            const double sr = sampleRate.load(std::memory_order_relaxed);
            const auto samples = timeInSamples.load(std::memory_order_relaxed);
            info.setIsPlaying(isPlaying.load(std::memory_order_relaxed));
            info.setBpm(bpm.load(std::memory_order_relaxed));
            info.setTimeSignature(TimeSignature { tsNum.load(std::memory_order_relaxed),
                                                  tsDen.load(std::memory_order_relaxed) });
            info.setTimeInSamples(samples);
            info.setTimeInSeconds(sr > 0.0 ? (static_cast<double>(samples) / sr) : 0.0);
            info.setPpqPosition(ppqPosition.load(std::memory_order_relaxed));
            return info;
        }

    private:
        std::atomic<bool> isPlaying { false };
        std::atomic<double> bpm { 120.0 };
        std::atomic<int> tsNum { 4 };
        std::atomic<int> tsDen { 4 };
        std::atomic<std::int64_t> timeInSamples { 0 };
        std::atomic<double> sampleRate { 48000.0 };
        std::atomic<double> ppqPosition { 0.0 };
    };

    juce::AudioDeviceManager deviceManager;
    Vst3PluginHost pluginHost;
    HostPlayHead hostPlayHead;
    practice::MetronomeEngine metronomeEngine;
    practice::BackingTrackPlayer backingTrackPlayer;
    audio::StemPlayer stemPlayer;
    practice::SessionRecorder sessionRecorder;
    advanced::LooperEngine looperEngine;
    advanced::MidiControllerManager midiController;
    std::int64_t transportSampleCounter = 0;

    // Guitar input channel selection (hardware channel index -> active callback slot)
    std::atomic<int> selectedGuitarInputChannel { 0 };
    std::atomic<int> activeDiCallbackChannelIndex { 0 };

    // Lock-free SPSC MIDI FIFO for scene automation PC/CC (Message Thread -> RT Audio Thread)
    static constexpr int kAutomationMidiFifoCapacity = 64;
    juce::AbstractFifo automationMidiFifo { kAutomationMidiFifoCapacity };
    std::array<advanced::ShortMidiEvent, kAutomationMidiFifoCapacity> automationMidiRing {};

    // Pre-allocated RT buffers (resized ONLY outside the audio callback)
    juce::AudioBuffer<float> pluginProcessBuffer;
    juce::MidiBuffer pluginMidiBuffer;

    double currentSampleRate = 48000.0;
    int currentBlockSize = 256;
    bool callbackRegistered = false;
    bool suspendedForExternal = false;

    // Real-time parameters (written on Message Thread, read on Audio Thread)
    std::atomic<bool> emergencyMuted { true };
    std::atomic<bool> tunerMuted { false };
    std::atomic<bool> transitionMuted { false };
    std::atomic<bool> softwareMonitoringEnabled { true };
    std::atomic<bool> pluginBypassed { false };
    std::atomic<float> targetInputGain { 1.0f };
    std::atomic<float> targetOutputGain { 0.25f }; // Prudent -12 dBFS initial level

    // Safe reference tone oscillator state
    std::atomic<bool> referenceToneEnabled { false };
    std::atomic<double> referenceToneFrequencyHz { 440.0 };
    std::atomic<float> referenceToneGainLinear { 0.08f };
    double referenceTonePhase = 0.0;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothedRefToneGain;

    // Wait-free DI & Wet ring buffers (power-of-two capacity, single producer RT thread -> UI/Tuner/ToneLab)
    static constexpr size_t kDiRingCapacity = 65536;
    std::array<float, kDiRingCapacity> diRingBuffer {};
    std::atomic<std::uint64_t> diRingWriteCount { 0 };
    std::array<float, kDiRingCapacity> wetRingBuffer {};
    std::atomic<std::uint64_t> wetRingWriteCount { 0 };
    std::atomic<double> atomicSampleRate { 48000.0 };

    // Audio-thread-only smoothers (prepared outside callback, zero allocations in RT path)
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
    std::atomic<std::uint64_t> pluginBlocksProcessed { 0 };
    std::atomic<std::uint64_t> nonFiniteBlocks { 0 };

    // Lock-free RT callback duration ring buffer (05_PERFORMANCE_OPTIMIZATION_SPEC.md §2, zero logging in RT)
    static constexpr size_t kCallbackTimingRingSize = 256;
    std::array<std::atomic<std::uint32_t>, kCallbackTimingRingSize> callbackDurationsNs {};
    std::atomic<std::uint64_t> callbackTimingCount { 0 };
    std::atomic<std::uint32_t> lastCallbackDurationNs { 0 };
    std::atomic<std::uint32_t> maxCallbackDurationNs { 0 };
    std::atomic<std::uint64_t> callbackBudgetOverruns { 0 };
    std::atomic<int> atomicBlockSize { 256 };
};
} // namespace omnitube
