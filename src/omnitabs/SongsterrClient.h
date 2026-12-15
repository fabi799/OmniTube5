#pragma once

#include "omnitabs/SongsterrHttpClient.h"
#include "omnitabs/SyncMap.h"

#include <juce_core/juce_core.h>

#include <atomic>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace omnitube::omnitabs
{

struct SongsterrTrackSummary
{
    int trackIndex = 0;
    juce::String name;
    juce::String instrument;
    int instrumentId = 0;
    std::vector<int> tuning;
    int difficulty = 0;
    int views = 0;
    bool isPercussion = false;
};

struct SongsterrSearchResult
{
    int64_t songId = 0;
    juce::String title;
    juce::String artist;
    bool hasPlayer = true;
    int defaultTrack = 0;
    std::vector<SongsterrTrackSummary> tracks;
};

struct SongsterrFetchResult
{
    bool ok = false;
    bool cancelled = false;
    juce::String errorCode;
    juce::String errorMessage;
    juce::String fallbackUrl;

    int64_t songId = 0;
    juce::String revisionId;
    juce::String imageHash;
    juce::String title;
    juce::String artist;
    int defaultTrack = 0;

    std::string metaJson;
    std::vector<std::string> rawTrackJsons;
    std::string videoPointsJson;
    std::vector<SongsterrTrackSummary> tracks;
};

struct SongsterrClientConfig
{
    int maxRetries = 2;
    int baseBackoffMs = 350;
    int maxConcurrentDownloads = 4;
};

using SongsterrProgressCallback = std::function<void(int completed, int total, const juce::String& stage)>;

class SongsterrClient
{
public:
    explicit SongsterrClient(ISongsterrHttpClient& httpClient,
                             SongsterrClientConfig cfg = {});

    [[nodiscard]] static std::optional<int64_t> extractSongIdFromInput(const std::string& input);
    [[nodiscard]] static std::string urlEncode(const std::string& value);
    [[nodiscard]] static juce::String buildFallbackUrl(int64_t songId);
    [[nodiscard]] static juce::String formatUserErrorMessage(const juce::String& errorCode);
    [[nodiscard]] static juce::String formatTuningLabel(const std::vector<int>& tuning);
    [[nodiscard]] static juce::String formatTrackSummaryLine(const std::vector<SongsterrTrackSummary>& tracks);
    [[nodiscard]] static int pickBestGuitarTrackIndex(const std::vector<SongsterrTrackSummary>& tracks,
                                                      int defaultTrack);

    [[nodiscard]] std::vector<SongsterrSearchResult> searchSongs(
        const juce::String& query,
        int size = 25,
        juce::String* outError = nullptr,
        const std::atomic<bool>* cancelFlag = nullptr);

    [[nodiscard]] SongsterrFetchResult fetchSongBundle(
        int64_t songId,
        const std::atomic<bool>* cancelFlag = nullptr,
        const SongsterrProgressCallback& onProgress = {});

    // Serializes fetched Songsterr metadata + raw track JSONs for WebView2 conversion via songsterr.js.
    [[nodiscard]] static juce::String buildWebConversionPayloadJson(const SongsterrFetchResult& bundle);

    // Parses Songsterr /api/video-points (and optional meta.videos fallback) into an OmniTabs SyncMap + YouTube ID.
    // Returns true if a valid SyncMap (>= 2 monotonic points) OR a valid YouTube videoId was extracted.
    [[nodiscard]] static bool parseVideoPointsToSyncMap(const juce::String& videoPointsJson,
                                                        const juce::String& metaJson,
                                                        const juce::String& songLibraryId,
                                                        double defaultTempoBpm,
                                                        juce::String& outYouTubeVideoId,
                                                        SyncMap& outSyncMap);

private:
    [[nodiscard]] SongsterrHttpRequest makeBrowserRequest(const std::string& url) const;
    [[nodiscard]] SongsterrHttpResponse getWithRetry(const std::string& url,
                                                     bool retryOnAccessPolicy,
                                                     const std::atomic<bool>* cancelFlag,
                                                     bool* outSawAccessPolicy = nullptr);
    [[nodiscard]] static bool isAccessPolicyError(const SongsterrHttpResponse& resp);
    static void sleepCancelableMs(int totalMs, const std::atomic<bool>* cancelFlag);

    ISongsterrHttpClient& http;
    SongsterrClientConfig config;
};

} // namespace omnitube::omnitabs
