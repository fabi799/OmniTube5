#pragma once

#include "core/AppPaths.h"
#include "practice/BackingTrackPlayer.h"

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_core/juce_core.h>

#include <atomic>
#include <cstdint>
#include <memory>
#include <vector>

namespace omnitube::practice
{
enum class RecordingMode
{
    diAndWet = 0,
    diOnly = 1,
    wetOnly = 2
};

enum class RecordingBitDepth
{
    pcm24 = 24,
    float32 = 32
};

struct RecordingTakeRecord
{
    juce::String takeId;
    juce::String createdUtc;
    juce::String diFilePath;
    juce::String wetFilePath;
    double sampleRate = 48000.0;
    int bitDepth = 24;
    double durationSeconds = 0.0;
    juce::String sceneName;
    juce::String guitarName;
    double bpm = 120.0;
    std::vector<TrackMarker> markers;
    juce::String notes;
};

struct RecorderTelemetry
{
    bool recording = false;
    double recordedSeconds = 0.0;
    std::uint64_t droppedFrames = 0;
    juce::String activeTakeId;
};

// Lock-free simultaneous DI (mono) + Wet (stereo) WAV recorder (PROJECT_SPEC.md §14).
// Audio callback rules: pushAudioFromRtThread() performs ZERO allocations, ZERO locks, ZERO disk I/O.
// All WAV disk writes run on a dedicated background writer thread and finalize cleanly on stop or destructor.
class SessionRecorder final : private juce::Thread
{
public:
    explicit SessionRecorder(const AppPaths& paths = AppPaths {});
    ~SessionRecorder() override;

    void setAppPaths(const AppPaths& paths);

    [[nodiscard]] bool startRecording(double sampleRate,
                                      RecordingMode mode,
                                      RecordingBitDepth bitDepth,
                                      const juce::String& sceneName,
                                      const juce::String& guitarName,
                                      double bpm,
                                      juce::String& outError);

    // Wait-free RT audio thread push (called BEFORE metronome & backing track mix so takes stay clean!)
    void pushAudioFromRtThread(const float* diMono,
                               const float* wetLeft,
                               const float* wetRight,
                               int numSamples) noexcept;

    void addMarker(const juce::String& label);
    [[nodiscard]] bool stopRecording(RecordingTakeRecord& outRecord);
    void stopRecordingIfActive();

    [[nodiscard]] bool isRecording() const noexcept { return recordingActive.load(std::memory_order_acquire); }
    [[nodiscard]] RecorderTelemetry getTelemetry() const;

    [[nodiscard]] std::vector<RecordingTakeRecord> listRecordedTakes() const;
    [[nodiscard]] static bool exportTakeFile(const juce::File& sourceWav,
                                             const juce::File& destWav,
                                             juce::String& outError);

private:
    void run() override;
    void drainFifosToWriters();
    void writeTakeMetadataFile(const juce::File& takeDir, const RecordingTakeRecord& record) const;

    static constexpr int kFifoCapacity = 131072; // ~2.73 s @ 48 kHz

    AppPaths appPaths;

    // Preallocated lock-free SPSC FIFOs (RT thread -> background writer thread)
    juce::AbstractFifo diFifo { kFifoCapacity };
    std::vector<float> diRing;

    juce::AbstractFifo wetFifo { kFifoCapacity };
    std::vector<float> wetRingL;
    std::vector<float> wetRingR;

    // Writer-thread-only scratch buffers & WAV writers
    std::vector<float> drainDi;
    std::vector<float> drainWetL;
    std::vector<float> drainWetR;
    std::unique_ptr<juce::AudioFormatWriter> diWriter;
    std::unique_ptr<juce::AudioFormatWriter> wetWriter;

    std::atomic<bool> recordingActive { false };
    std::atomic<int> activeMode { static_cast<int>(RecordingMode::diAndWet) };
    std::atomic<double> activeSampleRate { 48000.0 };
    std::atomic<std::uint64_t> framesPushed { 0 };
    std::atomic<std::uint64_t> droppedFrames { 0 };

    juce::WaitableEvent dataReadyEvent;

    // Message-thread session metadata
    juce::File activeTakeDir;
    RecordingTakeRecord activeRecord;
};
} // namespace omnitube::practice
