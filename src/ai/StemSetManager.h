#pragma once

#include "ai/LocalModelManager.h"
#include "core/AppPaths.h"

#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_core/juce_core.h>

#include <cstdint>
#include <vector>

namespace omnitube::ai
{

struct StemTrackInfo
{
    juce::String name;        // "vocals", "drums", "bass", "guitar", "piano", "other"
    juce::String displayName; // Localized UI label
    juce::String filePath;
    double sampleRate = 44100.0;
    int64_t numFrames = 0;
    int numChannels = 2;
    double rmsDb = -100.0;
    double peakDb = -100.0;
    bool allFinite = true;
};

struct StemSetRecord
{
    static constexpr int kCurrentSchemaVersion = 1;

    int schemaVersion = kCurrentSchemaVersion;
    juce::String stemSetId;
    juce::String songId;
    juce::String sourceAudioPath;
    juce::String sourceAudioSha256;
    juce::String cacheKey;
    juce::String modelId { "htdemucs_6s" };
    juce::String modelRevision;
    juce::String deviceUsed;
    double elapsedMs = 0.0;
    double rtf = 0.0;
    double peakVramMb = 0.0;
    double sampleRate = 44100.0;
    int64_t numFrames = 0;
    int numChannels = 2;
    juce::String experimentalNotice {
        "Stems estimados por IA: pueden presentar sangrado o artefactos; no separa guitarra solista y ritmica individualmente."
    };
    std::vector<StemTrackInfo> stems;
};

// Manages validated StemSet metadata, content-addressed cache lookup, and per-song persistence (03_STEM_SEPARATION_LOCAL_SPEC.md).
class StemSetManager
{
public:
    StemSetManager(const AppPaths& paths, const juce::File& customAiRootDir = {});

    void setCustomAiRootDir(const juce::File& customDir);
    [[nodiscard]] juce::File getStemCacheDir(const juce::String& cacheKey) const;
    [[nodiscard]] juce::File getSongStemSetFile(const juce::String& songId) const;

    // Validates existence, uniform SR, exact frame count alignment, and finite samples across all stems.
    [[nodiscard]] static bool validateStemSetFiles(StemSetRecord& inOutRecord, juce::String& outError);

    // Measures recomposition RMS error (dB) of sum(stems) vs original mixture (objective verification).
    [[nodiscard]] static bool computeRecompositionErrorDb(const juce::File& originalAudio,
                                                          const StemSetRecord& record,
                                                          double& outErrorDb,
                                                          juce::String& outError);

    [[nodiscard]] static juce::var toVar(const StemSetRecord& record);
    [[nodiscard]] static bool fromVar(const juce::var& v, StemSetRecord& outRecord, juce::String* outError = nullptr);

    bool saveToCacheAndSong(const StemSetRecord& record) const;
    bool loadFromCache(const juce::String& cacheKey, StemSetRecord& outRecord) const;
    bool loadForSong(const juce::String& songId, StemSetRecord& outRecord) const;
    bool removeForSong(const juce::String& songId) const;

    [[nodiscard]] static juce::String stemDisplayLabel(const juce::String& stemName);

private:
    AppPaths appPaths;
    juce::File customAiRoot;
};

} // namespace omnitube::ai
