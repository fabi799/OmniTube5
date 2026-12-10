#pragma once

#include "core/AppPaths.h"
#include "omnitabs/ScoreImporter.h"
#include "omnitabs/SyncMap.h"

#include <juce_core/juce_core.h>
#include <cstdint>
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

    // Schema v2 bulk-library & indexing fields
    bool indexedInPlace = false;
    int64_t sourceModifiedMs = 0;
    int64_t sourceSizeBytes = 0;
    juce::String variantGroupKey;
    juce::String origin;
    juce::String licenseInfo;
    bool missingFile = false;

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

enum class SongQueueStatus
{
    pendingTab = 0,
    matchedLocal,
    suggestedExternalLink
};

struct SongQueueEntry
{
    juce::String id;
    juce::String artist;
    juce::String title;
    juce::String sourceListName;
    juce::String linkedLocalSongId;
    juce::String externalUrl;
    SongQueueStatus status = SongQueueStatus::pendingTab;
};

class SongLibrary
{
public:
    static constexpr int kSchemaVersion = 2;

    explicit SongLibrary(const AppPaths& paths);

    [[nodiscard]] juce::File getOmniTabsRootDir() const;
    [[nodiscard]] juce::File getScoresDir() const;
    [[nodiscard]] juce::File getSyncMapsDir() const;
    [[nodiscard]] juce::File getLibraryFile() const;
    [[nodiscard]] juce::File getQueueFile() const;

    bool load();
    bool save() const;

    // Import score file (read-only on original), deduplicating by SHA-256 if already present.
    [[nodiscard]] ScoreImportResult importAndAddScore(const juce::File& sourceFile,
                                                      SongLibraryEntry& outEntry,
                                                      bool saveImmediately = true);

    // Index score file in-place without copying it into managed scores dir (original strictly read-only).
    [[nodiscard]] ScoreImportResult indexInPlaceScore(const juce::File& sourceFile,
                                                      SongLibraryEntry& outEntry,
                                                      bool saveImmediately = true);

    bool upsertEntry(const SongLibraryEntry& entry, bool saveImmediately = true);
    bool removeEntry(const juce::String& songId, bool deleteManagedCopy = true);
    bool toggleFavorite(const juce::String& songId);
    void touchLastOpened(const juce::String& songId);

    [[nodiscard]] std::optional<SongLibraryEntry> findById(const juce::String& songId) const;
    [[nodiscard]] std::optional<SongLibraryEntry> findBySha256(const juce::String& sha256Hex) const;
    [[nodiscard]] std::optional<SongLibraryEntry> findBySongsterrId(int64_t songsterrSongId) const;
    [[nodiscard]] bool matchesUnchangedIndexedFile(const juce::File& sourceFile) const;
    [[nodiscard]] const std::vector<SongLibraryEntry>& getEntries() const noexcept { return entries; }
    [[nodiscard]] std::vector<SongLibraryEntry> search(const juce::String& query,
                                                       bool favoritesOnly = false,
                                                       bool missingOnly = false) const;

    // Missing file detection & relocation preserving SyncMaps, mixer state, favorites & scene links
    int checkMissingFiles();
    bool relocateScoreFile(const juce::String& songId, const juce::File& newFile, juce::String& outError);

    // Watched folders (optional user-configured directories for incremental re-index)
    [[nodiscard]] const juce::StringArray& getWatchedFolders() const noexcept { return watchedFolders; }
    bool addWatchedFolder(const juce::File& folder);
    bool removeWatchedFolder(const juce::String& folderPath);

    // Playlist / Song List queue persistence
    bool loadQueue();
    bool saveQueue() const;
    [[nodiscard]] const std::vector<SongQueueEntry>& getQueue() const noexcept { return queueEntries; }
    void addQueueEntries(const std::vector<SongQueueEntry>& items);
    bool removeQueueEntry(const juce::String& queueId);
    int refreshQueueLocalMatches();

    // Detects if the active score file's SHA-256 changed unexpectedly on disk.
    [[nodiscard]] bool hasManagedScoreHashChanged(const SongLibraryEntry& entry) const;

    // SyncMap persistence per songId
    [[nodiscard]] juce::File getSyncMapFile(const juce::String& songId) const;
    bool saveSyncMap(const SyncMap& map) const;
    bool loadSyncMap(const juce::String& songId, SyncMap& outMap) const;

    [[nodiscard]] static juce::String normalizeSearchText(const juce::String& text);
    [[nodiscard]] static juce::String computeVariantGroupKey(const juce::String& artist, const juce::String& title);

private:
    static bool writeTextAtomically(const juce::File& target, const juce::String& content);

    AppPaths appPaths;
    std::vector<SongLibraryEntry> entries;
    juce::StringArray watchedFolders;
    std::vector<SongQueueEntry> queueEntries;
};

} // namespace omnitube::omnitabs
