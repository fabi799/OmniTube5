#pragma once

#include "core/AppPaths.h"
#include "omnitabs/ScoreImporter.h"
#include "omnitabs/SyncMap.h"

#include <juce_core/juce_core.h>
#include <optional>
#include <vector>

namespace omnitube::omnitabs
{

struct SongLibraryEntry
{
    juce::String id;
    juce::String title;
    juce::String artist;
    juce::String album;
    juce::String format;
    juce::String managedScorePath;
    juce::String originalSourcePath;
    juce::String scoreSha256Hex;
    double initialTempoBpm = 120.0;
    int barCount = 0;
    std::vector<juce::String> trackNames;

    // Associations & practice state
    bool isFavorite = false;
    int preferredTrackIndex = 0;
    double preferredSpeed = 1.0;
    int loopStartBar = -1;
    int loopEndBar = -1;
    juce::String linkedLocalAudioPath;
    juce::String linkedYouTubeVideoId;
    juce::String linkedYouTubeTitle;
    juce::String linkedSceneId;
    juce::String linkedGuitarProfileId;
    juce::String notes;
    juce::String addedUtc;
    juce::String lastOpenedUtc;
};

class SongLibrary
{
public:
    static constexpr int kSchemaVersion = 1;

    explicit SongLibrary(const AppPaths& paths);

    [[nodiscard]] juce::File getOmniTabsRootDir() const;
    [[nodiscard]] juce::File getScoresDir() const;
    [[nodiscard]] juce::File getSyncMapsDir() const;
    [[nodiscard]] juce::File getLibraryFile() const;

    bool load();
    bool save() const;

    // Import score file (read-only on original), deduplicating by SHA-256 if already present.
    [[nodiscard]] ScoreImportResult importAndAddScore(const juce::File& sourceFile,
                                                      SongLibraryEntry& outEntry);

    bool upsertEntry(const SongLibraryEntry& entry);
    bool removeEntry(const juce::String& songId, bool deleteManagedCopy = true);
    bool toggleFavorite(const juce::String& songId);
    void touchLastOpened(const juce::String& songId);

    [[nodiscard]] std::optional<SongLibraryEntry> findById(const juce::String& songId) const;
    [[nodiscard]] const std::vector<SongLibraryEntry>& getEntries() const noexcept { return entries; }
    [[nodiscard]] std::vector<SongLibraryEntry> search(const juce::String& query,
                                                       bool favoritesOnly = false) const;

    // Detects if the managed score file's SHA-256 changed unexpectedly on disk.
    [[nodiscard]] bool hasManagedScoreHashChanged(const SongLibraryEntry& entry) const;

    // SyncMap persistence per songId
    [[nodiscard]] juce::File getSyncMapFile(const juce::String& songId) const;
    bool saveSyncMap(const SyncMap& map) const;
    bool loadSyncMap(const juce::String& songId, SyncMap& outMap) const;

private:
    static juce::String normalizeSearchText(const juce::String& text);
    static bool writeTextAtomically(const juce::File& target, const juce::String& content);

    AppPaths appPaths;
    std::vector<SongLibraryEntry> entries;
};

} // namespace omnitube::omnitabs
