#pragma once

#include "omnitabs/SyncMap.h"

#include <juce_audio_formats/juce_audio_formats.h>
#include <atomic>
#include <vector>

namespace omnitube::omnitabs
{

struct AlignmentRequest
{
    juce::File localAudioFile;
    int barCount = 8;
    double nominalTempoBpm = 120.0;
    int beatsPerBar = 4;
    int anchorEveryNBars = 1; // 1 = every bar, 2 = every 2 bars, etc.
};

struct AlignmentResult
{
    bool ok = false;
    bool cancelled = false;
    juce::String statusMessage;
    double estimatedLeadInMs = 0.0;
    double averageConfidence = 0.0; // Honest heuristic score [0..1] for manual review
    std::vector<SyncPoint> candidatePoints;
};

// Off-RT cancellable onset + DTW-style dynamic programming aligner for local WAV/FLAC/MP3/OGG audio.
// Produces candidate SyncPoints marked SyncPointSource::assistedAligner for human review.
class LocalAudioAligner
{
public:
    [[nodiscard]] static AlignmentResult alignAudioFile(const AlignmentRequest& request,
                                                        const std::atomic<bool>* cancelFlag = nullptr);

    // Deterministic entry point for unit tests operating directly on a mono float buffer.
    [[nodiscard]] static AlignmentResult alignMonoSamples(const float* samples,
                                                          int numSamples,
                                                          double sampleRate,
                                                          const AlignmentRequest& request,
                                                          const std::atomic<bool>* cancelFlag = nullptr);
};

} // namespace omnitube::omnitabs
