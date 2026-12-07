#pragma once

#include <juce_core/juce_core.h>
#include <cstdint>
#include <vector>

namespace omnitube::omnitabs
{

struct ScoreMetadata
{
    juce::String title;
    juce::String artist;
    juce::String album;
    juce::String format; // gp, gpx, gp5, gp4, gp3, musicxml, xml, mxl
    double initialTempoBpm = 120.0;
    int barCount = 0;
    std::vector<juce::String> trackNames;
    juce::String sha256Hex;
    int64_t fileSizeBytes = 0;
};

struct ScoreImportResult
{
    bool ok = false;
    juce::String errorMessage;
    juce::File managedScoreFile;
    juce::String originalSourcePath;
    ScoreMetadata metadata;
};

class ScoreImporter
{
public:
    static constexpr int64_t kMaxScoreFileBytes = 32 * 1024 * 1024;          // 32 MB
    static constexpr int64_t kMaxZipUncompressedBytes = 64 * 1024 * 1024;    // 64 MB
    static constexpr int kMaxZipEntries = 512;

    [[nodiscard]] static bool isSupportedExtension(const juce::String& extensionWithOrWithoutDot);
    [[nodiscard]] static juce::StringArray getSupportedExtensions();
    [[nodiscard]] static juce::String computeFileSha256Hex(const juce::File& file);

    // Validates a score file without mutating it (strictly read-only on source).
    [[nodiscard]] static bool validateScoreFile(const juce::File& sourceFile,
                                                ScoreMetadata& outMetadata,
                                                juce::String& outError);

    // Validates and copies the score into managedScoresDir using a sanitized deterministic filename.
    // The original source file is NEVER modified, moved, or deleted.
    [[nodiscard]] static ScoreImportResult importScoreFile(const juce::File& sourceFile,
                                                           const juce::File& managedScoresDir);
};

} // namespace omnitube::omnitabs
