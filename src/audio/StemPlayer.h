#pragma once

#include "ai/StemSetManager.h"

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_audio_formats/juce_audio_formats.h>

#include <array>
#include <atomic>
#include <vector>

namespace omnitube::audio
{

struct StemPlayerTelemetry
{
    bool loaded = false;
    bool playing = false;
    int stemCount = 0;
    double positionSeconds = 0.0;
    double durationSeconds = 0.0;
    double playbackSpeed = 1.0;
    bool loopEnabled = false;
    double loopStartSeconds = 0.0;
    double loopEndSeconds = 0.0;
    float masterVolumeLinear = 0.75f;
};

// Synchronized multi-stem playback engine for OmniTabs (03_STEM_SEPARATION_LOCAL_SPEC.md):
// - Decodes up to 6 stems off-RT under AudioEngine::withAudioCallbackPaused without normalizing individual stems
// - Strictly zero-allocation, lock-free RT mix rendered post-VST3 and outside the DI ring buffer
// - Mute-over-Solo precedence, quick presets ("Quitar guitarra", "Solo guitarra", "Quitar voz", "Solo bateria", "Restaurar")
class StemPlayer
{
public:
    static constexpr int kMaxStems = 6;
    static constexpr float kMaxMasterVolume = 0.85f;
    static constexpr float kMaxStemGain = 1.50f;

    StemPlayer();

    // Must be called ONLY when the RT audio callback is paused or not running!
    [[nodiscard]] bool loadStemSet(const ai::StemSetRecord& stemSet, juce::String& outError);
    void unload();

    void setPlaying(bool shouldPlay) noexcept;
    [[nodiscard]] bool isPlaying() const noexcept;
    void stopAndRewind() noexcept;

    void seekSeconds(double seconds) noexcept;
    void setLoopEnabled(bool enabled) noexcept;
    void setLoopRegionSeconds(double startSeconds, double endSeconds) noexcept;
    void setPlaybackSpeed(double speed) noexcept; // 0.50 .. 1.50
    void setMasterVolumeLinear(float gain) noexcept;

    void setStemMute(int index, bool muted) noexcept;
    void setStemSolo(int index, bool solo) noexcept;
    void setStemGain(int index, float gain) noexcept;

    [[nodiscard]] bool isStemMuted(int index) const noexcept;
    [[nodiscard]] bool isStemSolo(int index) const noexcept;
    [[nodiscard]] float getStemGain(int index) const noexcept;
    [[nodiscard]] bool isAnySolo() const noexcept;
    [[nodiscard]] bool isStemEffectivelyAudible(int index) const noexcept;
    [[nodiscard]] int findStemIndexByName(const juce::String& stemName) const noexcept;
    [[nodiscard]] int getStemCount() const noexcept { return activeStemCount.load(std::memory_order_acquire); }
    [[nodiscard]] juce::String getStemName(int index) const;

    // Honest quick presets (only apply when stems exist)
    bool muteGuitar() noexcept;
    bool soloGuitar() noexcept;
    bool muteVocals() noexcept;
    bool soloDrums() noexcept;
    void restoreAllStems() noexcept;

    [[nodiscard]] bool isLoaded() const noexcept { return stemsLoaded.load(std::memory_order_acquire); }
    [[nodiscard]] double getDurationSeconds() const noexcept;
    [[nodiscard]] StemPlayerTelemetry getTelemetry() const noexcept;

    // RT audio thread ONLY: additive stereo mix, zero heap allocations, zero locks, zero disk I/O
    void renderBlockAdd(float* outLeft, float* outRight, int numSamples, double outputSampleRate) noexcept;

private:
    juce::AudioFormatManager formatManager;
    std::array<juce::AudioBuffer<float>, kMaxStems> stemBuffers;
    std::array<juce::String, kMaxStems> stemNames;

    double sourceSampleRate = 44100.0;
    int totalSourceSamples = 0;

    // RT state
    double readPositionSamples = 0.0;

    // Shared atomic controls / telemetry
    std::atomic<bool> stemsLoaded { false };
    std::atomic<int> activeStemCount { 0 };
    std::atomic<bool> playing { false };
    std::atomic<double> pendingSeekSamples { -1.0 };
    std::atomic<double> telemetryPositionSeconds { 0.0 };
    std::atomic<double> playbackSpeed { 1.0 };
    std::atomic<bool> loopEnabled { false };
    std::atomic<double> loopStartSeconds { 0.0 };
    std::atomic<double> loopEndSeconds { 0.0 };
    std::atomic<float> masterVolumeLinear { 0.75f };

    std::array<std::atomic<bool>, kMaxStems> stemMuted {};
    std::array<std::atomic<bool>, kMaxStems> stemSolo {};
    std::array<std::atomic<float>, kMaxStems> stemGain {};
};

} // namespace omnitube::audio
