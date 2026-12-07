#pragma once

#include <juce_core/juce_core.h>
#include <vector>

namespace omnitube::omnitabs
{

struct AuthorizedExternalLink
{
    juce::String providerName;
    juce::String label;
    juce::String url;
    juce::String legalNote; // Honest disclosure: opens in user browser, zero scraping
};

struct YouTubeSearchResult
{
    juce::String videoId;
    juce::String title;
    juce::String channelTitle;
    juce::String thumbnailUrl;
};

struct MusicBrainzRecording
{
    juce::String mbid;
    juce::String title;
    juce::String artist;
    juce::String releaseTitle;
};

class TabSearchProviders
{
public:
    static constexpr const char* kYouTubeCredTarget = "OmniTube5/YouTubeDataApiKey";

    // Strict YouTube URL or 11-char videoId parser (supports youtube.com/watch?v=, youtu.be/, embed/, shorts/, music.youtube.com).
    [[nodiscard]] static juce::String extractYouTubeVideoId(const juce::String& urlOrId);
    [[nodiscard]] static bool isValidYouTubeVideoId(const juce::String& id);

    // Honest external search links (Songsterr, Ultimate Guitar, YouTube) — NEVER scrapes or uses private APIs.
    [[nodiscard]] static std::vector<AuthorizedExternalLink> buildAuthorizedExternalLinks(const juce::String& query);

    // Windows Credential Manager storage for optional user-supplied YouTube Data API v3 key.
    static bool saveYouTubeApiKeyToCredentialManager(const juce::String& apiKey);
    [[nodiscard]] static juce::String loadYouTubeApiKeyFromCredentialManager();
    static bool deleteYouTubeApiKeyFromCredentialManager();

    // Official YouTube Data API v3 search (requires user-configured API key; runs off-RT).
    [[nodiscard]] static std::vector<YouTubeSearchResult> searchYouTubeOfficialApi(
        const juce::String& query,
        const juce::String& apiKey,
        juce::String& outStatusMessage,
        int maxResults = 6);

    // Official MusicBrainz v2 recording search (optional metadata enrichment; runs off-RT).
    [[nodiscard]] static std::vector<MusicBrainzRecording> searchMusicBrainz(
        const juce::String& query,
        juce::String& outStatusMessage,
        int maxResults = 5);
};

} // namespace omnitube::omnitabs
