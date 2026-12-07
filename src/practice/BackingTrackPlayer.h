#pragma once

#include "core/AppPaths.h"

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_core/juce_core.h>

#include <atomic>
#include <vector>

namespace omnitube::practice
{
struct TrackMarker
{
    double timeSeconds = 0.0;
    juce::String label;
};

struct BackingTrackMetadata
{
    juce::String trackId;
    juce::String title;
    juce::String filePath;
    juce::String associatedSceneId;
    juce::String tuning { "E Standard" };
    double bpm = 120.0;
    juce::String musicalKey;
    double playbackSpeed = 1.0;
    bool loopEnabled = false;
    double loopStartSeconds = 0.0;
    double loopEndSeconds = 0.0;
    std::vector<TrackMarker> markers;
    juce::String notes;
};

struct BackingTrackTelemetry
{
    bool loaded = false;
    bool playing = false;
    double positionSeconds = 0.0;
    double durationSeconds = 0.0;
    double playbackSpeed = 1.0;
    bool loopEnabled = false;
    double loopStartSeconds = 0.0;
    double loopEndSeconds = 0.0;
    float volumeLinear = 0.70f;
};

// Local backing-track player (PROJECT_SPEC.md §13):
// - Decodes WAV, FLAC, OGG, MP3, AIFF via JUCE AudioFormatManager off-RT
// - Strictly zero-allocation, lock-free RT playback mixed post-VST3 and outside the DI ring buffer
// - Sample-accurate A-B looping and varispeed (0.50x - 1.50x)
class BackingTrackPlayer
{
public:
    BackingTrackPlayer();

    // Must be called ONLY when the RT audio callback is paused or not running!
    [[nodiscard]] bool loadAudioFile(const juce::File& file, juce::String& outError);
    void unload();

    void setPlaying(bool shouldPlay) noexcept;
    [[nodiscard]] bool isPlaying() const noexcept;
    void stopAndRewind() noexcept;

    void seekSeconds(double seconds) noexcept;
    void setLoopEnabled(bool enabled) noexcept;
    void setLoopRegionSeconds(double startSeconds, double endSeconds) noexcept;
    void setPlaybackSpeed(double speed) noexcept; // 0.50 .. 1.50
    void setVolumeLinear(float gain) noexcept;    // 0.0 .. 1.0 (safe ceiling 0.85f)

    [[nodiscard]] bool isLoaded() const noexcept { return trackLoaded.load(std::memory_order_acquire); }
    [[nodiscard]] juce::File getLoadedFile() const { return loadedFile; }
    [[nodiscard]] double getDurationSeconds() const noexcept;
    [[nodiscard]] const std::vector<float>& getWaveformPeaks() const noexcept { return waveformPeaks; }
    [[nodiscard]] BackingTrackTelemetry getTelemetry() const noexcept;

    // RT audio thread ONLY: additive stereo mix, zero heap allocations, zero locks, zero disk I/O
    void renderBlockAdd(float* outLeft, float* outRight, int numSamples, double outputSampleRate) noexcept;

private:
    juce::AudioFormatManager formatManager;
    juce::File loadedFile;
    juce::AudioBuffer<float> audioBuffer;
    std::vector<float> waveformPeaks;
    double sourceSampleRate = 48000.0;
    int totalSourceSamples = 0;

    // RT state (only read/mutated on RT thread after loadAudioFile finishes while paused)
    double readPositionSamples = 0.0;

    // Shared atomic controls / telemetry
    std::atomic<bool> trackLoaded { false };
    std::atomic<bool> playing { false };
    std::atomic<double> pendingSeekSamples { -1.0 };
    std::atomic<double> telemetryPositionSeconds { 0.0 };
    std::atomic<double> playbackSpeed { 1.0 };
    std::atomic<bool> loopEnabled { false };
    std::atomic<double> loopStartSeconds { 0.0 };
    std::atomic<double> loopEndSeconds { 0.0 };
    std::atomic<float> volumeLinear { 0.70f };
};

// Atomic JSON persistence for backing track metadata & associations (§13).
// Never modifies or moves original user audio files.
class BackingTrackLibrary
{
public:
    explicit BackingTrackLibrary(const AppPaths& paths);

    [[nodiscard]] std::vector<BackingTrackMetadata> listTracks() const;
    [[nodiscard]] bool upsertTrack(const BackingTrackMetadata& track) const;
    [[nodiscard]] bool removeTrack(const juce::String& trackId) const;
    [[nodiscard]] juce::File getLibraryFile() const;

private:
    [[nodiscard]] bool saveAll(const std::vector<BackingTrackMetadata>& tracks) const;

    AppPaths appPaths;
};
} // namespace omnitube::practice
