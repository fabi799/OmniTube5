#include "omnitabs/SongsterrClient.h"
#include "omnitabs/TabSearchProviders.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <iomanip>
#include <mutex>
#include <regex>
#include <sstream>
#include <thread>

namespace omnitube::omnitabs
{

namespace
{
constexpr const char* kBrowserUA =
    "Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/131.0.0.0 Safari/537.36";

bool isCancelled(const std::atomic<bool>* cancelFlag) noexcept
{
    return cancelFlag != nullptr && cancelFlag->load(std::memory_order_relaxed);
}

juce::String fromUtf8(const std::string& s)
{
    if (s.empty())
        return {};
    return juce::String::fromUTF8(s.data(), static_cast<int>(s.size()));
}

juce::var parseJsonUtf8(const std::string& utf8)
{
    if (utf8.empty())
        return {};
    return juce::JSON::parse(fromUtf8(utf8));
}

std::vector<int> parseTuningArray(const juce::var& v)
{
    std::vector<int> out;
    if (auto* arr = v.getArray())
    {
        for (const auto& item : *arr)
            out.push_back(static_cast<int>(item));
    }
    return out;
}

bool detectPercussion(const juce::var& trackObj)
{
    if (static_cast<bool>(trackObj.getProperty("isPercussion", false)))
        return true;
    const int instId = static_cast<int>(trackObj.getProperty("instrumentId", 0));
    if (instId == 1024)
        return true;
    const auto inst = trackObj.getProperty("instrument", "").toString().toLowerCase();
    const auto name = trackObj.getProperty("name", "").toString().toLowerCase();
    return inst.contains("drum") || inst.contains("percussion") || name.contains("drum");
}

SongsterrTrackSummary parseTrackSummary(const juce::var& trackObj, int idx)
{
    SongsterrTrackSummary t;
    t.trackIndex = idx;
    t.name = trackObj.getProperty("name", "").toString();
    t.instrument = trackObj.getProperty("instrument", "").toString();
    if (t.name.isEmpty())
        t.name = t.instrument.isNotEmpty() ? t.instrument : ("Track " + juce::String(idx + 1));
    t.instrumentId = static_cast<int>(trackObj.getProperty("instrumentId", 0));
    t.tuning = parseTuningArray(trackObj.getProperty("tuning", juce::var()));
    t.difficulty = static_cast<int>(trackObj.getProperty("difficulty", 0));
    t.views = static_cast<int>(trackObj.getProperty("views", 0));
    t.isPercussion = detectPercussion(trackObj);
    return t;
}
} // namespace

SongsterrClient::SongsterrClient(ISongsterrHttpClient& httpClient, SongsterrClientConfig cfg)
    : http(httpClient), config(cfg)
{
}

juce::String SongsterrClient::buildFallbackUrl(int64_t songId)
{
    return "https://www.songsterr.com/a/wsa/tab-s" + juce::String(songId);
}

juce::String SongsterrClient::formatUserErrorMessage(const juce::String& errorCode)
{
    if (errorCode == "HTTP_429" || errorCode == "TRACK_HTTP_429")
    {
        return juce::String::fromUTF8(
            "Songsterr limitó temporalmente las peticiones (HTTP 429). Espera 30-60 s e inténtalo de nuevo, o usa 'Abrir en navegador'.");
    }

    if (errorCode == "ERR_ACCESS_POLICY" || errorCode == "HTTP_403")
    {
        return juce::String::fromUTF8(
            "Songsterr bloqueó la solicitud (ERR_ACCESS_POLICY / 403). Usa 'Abrir en navegador'.");
    }

    return juce::String::fromUTF8("Error consultando Songsterr (")
           + errorCode
           + juce::String::fromUTF8("). Usa 'Abrir en navegador'.");
}

juce::String SongsterrClient::formatTuningLabel(const std::vector<int>& tuning)
{
    if (tuning.empty())
        return {};

    // Songsterr stores tuning high-to-low (e.g. [64, 59, 55, 50, 45, 40] = E4 B3 G3 D3 A2 E2).
    // Normalize low-to-high for comparison.
    std::vector<int> lowToHigh = tuning;
    if (lowToHigh.size() >= 2 && lowToHigh.front() > lowToHigh.back())
        std::reverse(lowToHigh.begin(), lowToHigh.end());

    struct KnownTuning { const char* name; std::vector<int> midi; };
    static const KnownTuning kKnown[] = {
        { "E Standard",           { 40, 45, 50, 55, 59, 64 } },
        { "Eb Standard",          { 39, 44, 49, 54, 58, 63 } },
        { "D Standard",           { 38, 43, 48, 53, 57, 62 } },
        { "C# Standard",          { 37, 42, 47, 52, 56, 61 } },
        { "C Standard",           { 36, 41, 46, 51, 55, 60 } },
        { "B Standard",           { 35, 40, 45, 50, 54, 59 } },
        { "Drop D",               { 38, 45, 50, 55, 59, 64 } },
        { "Drop C#",              { 37, 44, 49, 54, 58, 63 } },
        { "Drop C",               { 36, 43, 48, 53, 57, 62 } },
        { "Drop B",               { 35, 42, 47, 52, 56, 61 } },
        { "Drop A#",              { 34, 41, 46, 51, 55, 60 } },
        { "Drop A",               { 33, 40, 45, 50, 54, 59 } },
        { "Open G",               { 38, 43, 50, 55, 59, 62 } },
        { "Open D",               { 38, 45, 50, 54, 57, 62 } },
        { "DADGAD",               { 38, 45, 50, 55, 57, 62 } },
        { "7-String B Standard",  { 35, 40, 45, 50, 55, 59, 64 } },
        { "7-String Drop A",      { 33, 40, 45, 50, 55, 59, 64 } },
        { "7-String Bb Standard", { 34, 39, 44, 49, 54, 58, 63 } },
        { "8-String F# Standard", { 30, 35, 40, 45, 50, 55, 59, 64 } },
        { "Bass E Standard",      { 28, 33, 38, 43 } },
        { "Bass Eb Standard",     { 27, 32, 37, 42 } },
        { "Bass D Standard",      { 26, 31, 36, 41 } },
        { "Bass Drop D",          { 26, 33, 38, 43 } },
        { "Bass Drop C",          { 24, 31, 36, 41 } },
        { "Bass 5-String B Std",  { 23, 28, 33, 38, 43 } }
    };

    for (const auto& k : kKnown)
    {
        if (k.midi == lowToHigh)
            return juce::String(k.name);
    }

    static constexpr const char* kNoteNames[12] = {
        "C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B"
    };
    juce::StringArray notes;
    for (int midi : lowToHigh)
    {
        const int pc = ((midi % 12) + 12) % 12;
        notes.add(kNoteNames[pc]);
    }
    return notes.joinIntoString("-");
}

juce::String SongsterrClient::formatTrackSummaryLine(const std::vector<SongsterrTrackSummary>& tracks)
{
    if (tracks.empty())
        return "0 pistas";

    int guitars = 0;
    int basses = 0;
    int drums = 0;
    int others = 0;
    juce::String primaryGuitarTuning;

    for (const auto& t : tracks)
    {
        const auto lowerInst = t.instrument.toLowerCase();
        const auto lowerName = t.name.toLowerCase();
        const bool isBass = (t.instrumentId >= 32 && t.instrumentId <= 39)
                         || lowerInst.contains("bass") || lowerName.contains("bass");
        const bool isGuitar = !t.isPercussion && !isBass
                           && ((t.instrumentId >= 24 && t.instrumentId <= 31)
                               || lowerInst.contains("guitar") || lowerName.contains("guitar")
                               || t.tuning.size() >= 6);

        if (t.isPercussion)
            ++drums;
        else if (isGuitar)
        {
            ++guitars;
            if (primaryGuitarTuning.isEmpty() && !t.tuning.empty())
                primaryGuitarTuning = formatTuningLabel(t.tuning);
        }
        else if (isBass)
            ++basses;
        else
            ++others;
    }

    juce::StringArray parts;
    if (guitars == 1) parts.add("1 Guitarra");
    else if (guitars > 1) parts.add(juce::String(guitars) + " Guitarras");
    if (basses == 1) parts.add("Bajo");
    else if (basses > 1) parts.add(juce::String(basses) + " Bajos");
    if (drums > 0) parts.add(juce::String::fromUTF8("Batería"));
    if (others > 0) parts.add(juce::String(others) + " Otros");

    juce::String line = parts.isEmpty()
        ? (juce::String(static_cast<int>(tracks.size())) + " pistas")
        : parts.joinIntoString(juce::String::fromUTF8(" · "));

    if (primaryGuitarTuning.isNotEmpty())
        line += "  |  " + primaryGuitarTuning;

    return line;
}

int SongsterrClient::pickBestGuitarTrackIndex(const std::vector<SongsterrTrackSummary>& tracks,
                                              int defaultTrack)
{
    if (tracks.empty())
        return 0;

    auto isGuitarTrack = [](const SongsterrTrackSummary& t) -> bool
    {
        if (t.isPercussion)
            return false;
        const auto lowerInst = t.instrument.toLowerCase();
        const auto lowerName = t.name.toLowerCase();
        const bool isBass = (t.instrumentId >= 32 && t.instrumentId <= 39)
                         || lowerInst.contains("bass") || lowerName.contains("bass");
        if (isBass)
            return false;
        return (t.instrumentId >= 24 && t.instrumentId <= 31)
            || lowerInst.contains("guitar") || lowerName.contains("guitar")
            || t.tuning.size() >= 6;
    };

    if (defaultTrack >= 0 && defaultTrack < static_cast<int>(tracks.size()))
    {
        if (isGuitarTrack(tracks[static_cast<size_t>(defaultTrack)]))
            return defaultTrack;
    }

    int bestIdx = -1;
    int bestViews = -1;
    for (size_t i = 0; i < tracks.size(); ++i)
    {
        if (isGuitarTrack(tracks[i]))
        {
            if (bestIdx < 0 || tracks[i].views > bestViews)
            {
                bestIdx = static_cast<int>(i);
                bestViews = tracks[i].views;
            }
        }
    }

    if (bestIdx >= 0)
        return bestIdx;

    return std::clamp(defaultTrack, 0, static_cast<int>(tracks.size()) - 1);
}

std::optional<int64_t> SongsterrClient::extractSongIdFromInput(const std::string& input)
{
    std::string trimmed = input;
    trimmed.erase(trimmed.begin(),
                  std::find_if(trimmed.begin(), trimmed.end(), [](unsigned char c) { return !std::isspace(c); }));
    trimmed.erase(std::find_if(trimmed.rbegin(), trimmed.rend(), [](unsigned char c) { return !std::isspace(c); }).base(),
                  trimmed.end());

    if (trimmed.empty())
        return std::nullopt;

    if (std::all_of(trimmed.begin(), trimmed.end(), [](unsigned char c) { return std::isdigit(c); }))
    {
        try
        {
            const int64_t id = std::stoll(trimmed);
            return id > 0 ? std::optional<int64_t>(id) : std::nullopt;
        }
        catch (...)
        {
            return std::nullopt;
        }
    }

    static const std::regex kUrlRe(R"((?:-tab-s|-s|/meta/)(\d+))", std::regex::icase);
    std::smatch m;
    if (std::regex_search(trimmed, m, kUrlRe) && m.size() > 1)
    {
        try
        {
            const int64_t id = std::stoll(m[1].str());
            return id > 0 ? std::optional<int64_t>(id) : std::nullopt;
        }
        catch (...)
        {
            return std::nullopt;
        }
    }

    return std::nullopt;
}

std::string SongsterrClient::urlEncode(const std::string& value)
{
    std::ostringstream escaped;
    escaped.fill('0');
    escaped << std::hex;

    for (unsigned char c : value)
    {
        if (std::isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~')
            escaped << static_cast<char>(c);
        else
            escaped << std::uppercase << '%' << std::setw(2) << static_cast<int>(c) << std::nouppercase;
    }
    return escaped.str();
}

SongsterrHttpRequest SongsterrClient::makeBrowserRequest(const std::string& url) const
{
    SongsterrHttpRequest req;
    req.url = url;
    req.headers["User-Agent"] = kBrowserUA;
    req.headers["Accept"] = "application/json, text/plain, */*";
    req.headers["Accept-Language"] = "en-US,en;q=0.9";
    req.headers["Referer"] = "https://www.songsterr.com/";
    req.headers["Origin"] = "https://www.songsterr.com";
    return req;
}

bool SongsterrClient::isAccessPolicyError(const SongsterrHttpResponse& resp)
{
    return resp.body.find("ERR_ACCESS_POLICY") != std::string::npos;
}

void SongsterrClient::sleepCancelableMs(int totalMs, const std::atomic<bool>* cancelFlag)
{
    if (totalMs <= 0)
        return;

    int remaining = totalMs;
    while (remaining > 0 && !isCancelled(cancelFlag))
    {
        const int slice = std::min(remaining, 25);
        std::this_thread::sleep_for(std::chrono::milliseconds(slice));
        remaining -= slice;
    }
}

SongsterrHttpResponse SongsterrClient::getWithRetry(const std::string& url,
                                                    bool retryOnAccessPolicy,
                                                    const std::atomic<bool>* cancelFlag,
                                                    bool* outSawAccessPolicy)
{
    if (outSawAccessPolicy != nullptr)
        *outSawAccessPolicy = false;

    SongsterrHttpResponse lastResp;
    const int attempts = std::max(1, config.maxRetries + 1);
    for (int attempt = 0; attempt < attempts; ++attempt)
    {
        if (isCancelled(cancelFlag))
        {
            lastResp.error = "CANCELLED";
            return lastResp;
        }

        lastResp = http.get(makeBrowserRequest(url), cancelFlag);
        if (isCancelled(cancelFlag) || lastResp.error == "CANCELLED")
        {
            lastResp.error = "CANCELLED";
            return lastResp;
        }

        const bool accessPolicy = isAccessPolicyError(lastResp);
        if (outSawAccessPolicy != nullptr)
            *outSawAccessPolicy = accessPolicy;

        if (lastResp.ok() && !accessPolicy)
            return lastResp;

        if (lastResp.error == "DISALLOWED_URL" || lastResp.error == "RESPONSE_TOO_LARGE")
            break;

        const bool retryable =
            (!lastResp.error.empty()) ||
            (retryOnAccessPolicy && accessPolicy) ||
            lastResp.statusCode == 403 ||
            lastResp.statusCode == 429 ||
            lastResp.statusCode >= 500;

        if (!retryable || attempt + 1 >= attempts)
            break;

        if (config.baseBackoffMs > 0)
        {
            const int delayMs = (lastResp.statusCode == 429)
                                    ? (std::max(2500, config.baseBackoffMs * 6) * (attempt + 1))
                                    : (config.baseBackoffMs * (1 << std::min(attempt, 4)) + (attempt * 73));
            sleepCancelableMs(delayMs, cancelFlag);
        }
    }

    return lastResp;
}

std::vector<SongsterrSearchResult> SongsterrClient::searchSongs(
    const juce::String& query,
    int size,
    juce::String* outError,
    const std::atomic<bool>* cancelFlag)
{
    std::vector<SongsterrSearchResult> results;
    const auto trimmed = query.trim();
    if (trimmed.isEmpty())
        return results;

    if (isCancelled(cancelFlag))
    {
        if (outError != nullptr)
            *outError = "CANCELLED";
        return results;
    }

    const std::string queryUtf8 = trimmed.toStdString();

    // Direct songId or Songsterr URL -> query /api/meta/{songId}
    if (const auto directId = extractSongIdFromInput(queryUtf8))
    {
        const std::string metaUrl = "https://www.songsterr.com/api/meta/" + std::to_string(*directId);
        bool sawAccessPolicy = false;
        const auto resp = getWithRetry(metaUrl, true, cancelFlag, &sawAccessPolicy);
        if (resp.error == "CANCELLED" || isCancelled(cancelFlag))
        {
            if (outError != nullptr)
                *outError = "CANCELLED";
            return results;
        }
        if (resp.ok() && !sawAccessPolicy)
        {
            const auto parsed = parseJsonUtf8(resp.body);
            if (parsed.isObject())
            {
                SongsterrSearchResult r;
                r.songId = static_cast<int64_t>(parsed.getProperty("songId", static_cast<juce::int64>(*directId)));
                r.title = parsed.getProperty("title", "").toString();
                r.artist = parsed.getProperty("artist", "").toString();
                r.hasPlayer = static_cast<bool>(parsed.getProperty("hasPlayer", true));
                r.defaultTrack = static_cast<int>(parsed.getProperty("defaultTrack", 0));
                if (auto* arr = parsed.getProperty("tracks", juce::var()).getArray())
                {
                    for (int i = 0; i < arr->size(); ++i)
                        r.tracks.push_back(parseTrackSummary((*arr)[i], i));
                }
                results.push_back(std::move(r));
                return results;
            }
        }
        else if (outError != nullptr)
        {
            *outError = sawAccessPolicy
                            ? juce::String("ERR_ACCESS_POLICY")
                            : (resp.error.empty() ? ("HTTP_" + juce::String(resp.statusCode)) : fromUtf8(resp.error));
            return results;
        }
    }

    const int clampedSize = std::clamp(size, 1, 50);
    const std::string url = "https://www.songsterr.com/api/songs?pattern="
                            + urlEncode(queryUtf8)
                            + "&size=" + std::to_string(clampedSize);

    bool sawAccessPolicy = false;
    const auto resp = getWithRetry(url, true, cancelFlag, &sawAccessPolicy);
    if (resp.error == "CANCELLED" || isCancelled(cancelFlag))
    {
        if (outError != nullptr)
            *outError = "CANCELLED";
        return results;
    }
    if (!resp.ok() || sawAccessPolicy)
    {
        if (outError != nullptr)
        {
            *outError = sawAccessPolicy
                            ? juce::String("ERR_ACCESS_POLICY")
                            : (resp.error.empty() ? ("HTTP_" + juce::String(resp.statusCode)) : fromUtf8(resp.error));
        }
        return results;
    }

    const auto parsed = parseJsonUtf8(resp.body);
    if (auto* arr = parsed.getArray())
    {
        for (const auto& item : *arr)
        {
            if (!item.isObject())
                continue;
            SongsterrSearchResult r;
            r.songId = static_cast<int64_t>(item.getProperty("songId", 0));
            if (r.songId <= 0)
                continue;
            r.title = item.getProperty("title", "").toString();
            r.artist = item.getProperty("artist", "").toString();
            r.hasPlayer = static_cast<bool>(item.getProperty("hasPlayer", true));
            r.defaultTrack = static_cast<int>(item.getProperty("defaultTrack", 0));
            if (auto* tArr = item.getProperty("tracks", juce::var()).getArray())
            {
                for (int i = 0; i < tArr->size(); ++i)
                    r.tracks.push_back(parseTrackSummary((*tArr)[i], i));
            }
            results.push_back(std::move(r));
        }
    }

    return results;
}

SongsterrFetchResult SongsterrClient::fetchSongBundle(int64_t songId,
                                                      const std::atomic<bool>* cancelFlag,
                                                      const SongsterrProgressCallback& onProgress)
{
    SongsterrFetchResult out;
    out.songId = songId;
    out.fallbackUrl = buildFallbackUrl(songId);

    if (songId <= 0)
    {
        out.errorCode = "INVALID_SONG_ID";
        out.errorMessage = juce::String::fromUTF8("ID de canción Songsterr inválido.");
        return out;
    }

    if (isCancelled(cancelFlag))
    {
        out.cancelled = true;
        out.errorCode = "CANCELLED";
        out.errorMessage = juce::String::fromUTF8("Descarga cancelada.");
        return out;
    }

    const std::string externalId = std::to_string(songId);

    if (onProgress)
        onProgress(0, 2, juce::String::fromUTF8("Descargando metadatos de Songsterr..."));

    // 1. GET https://www.songsterr.com/api/meta/{songId}
    const std::string metaUrl = "https://www.songsterr.com/api/meta/" + externalId;
    bool sawAccessPolicy = false;
    const auto metaResp = getWithRetry(metaUrl, true, cancelFlag, &sawAccessPolicy);
    if (metaResp.error == "CANCELLED" || isCancelled(cancelFlag))
    {
        out.cancelled = true;
        out.errorCode = "CANCELLED";
        out.errorMessage = juce::String::fromUTF8("Descarga cancelada.");
        return out;
    }
    if (sawAccessPolicy || (!metaResp.ok() && metaResp.statusCode == 403))
    {
        out.errorCode = "ERR_ACCESS_POLICY";
        out.errorMessage = juce::String::fromUTF8(
            "Songsterr devolvió ERR_ACCESS_POLICY / 403 tras reintentos. Usa 'Abrir en navegador'.");
        return out;
    }
    if (!metaResp.ok())
    {
        out.errorCode = metaResp.error.empty()
                            ? ("HTTP_" + juce::String(metaResp.statusCode))
                            : fromUtf8(metaResp.error);
        out.errorMessage = (metaResp.statusCode == 429)
                               ? formatUserErrorMessage("HTTP_429")
                               : (juce::String::fromUTF8("Error descargando /api/meta/")
                                  + juce::String(songId) + " (" + out.errorCode + ")");
        return out;
    }

    const auto metaVar = parseJsonUtf8(metaResp.body);
    if (!metaVar.isObject())
    {
        out.errorCode = "INVALID_META_JSON";
        out.errorMessage = juce::String::fromUTF8("Respuesta JSON inválida en /api/meta/") + juce::String(songId);
        return out;
    }

    if (static_cast<bool>(metaVar.getProperty("isBlocked", false)))
    {
        out.errorCode = "SONG_BLOCKED";
        out.errorMessage = juce::String::fromUTF8("Esta tablatura está bloqueada en Songsterr (isBlocked=true).");
        return out;
    }

    if (metaVar.hasProperty("hasPlayer") && !static_cast<bool>(metaVar.getProperty("hasPlayer", true)))
    {
        out.errorCode = "NO_PLAYER";
        out.errorMessage = juce::String::fromUTF8("Esta canción no tiene reproductor interactivo (hasPlayer=false).");
        return out;
    }

    auto* tracksArr = metaVar.getProperty("tracks", juce::var()).getArray();
    if (tracksArr == nullptr || tracksArr->isEmpty())
    {
        out.errorCode = "NO_TRACKS";
        out.errorMessage = juce::String::fromUTF8("La canción no tiene pistas disponibles.");
        return out;
    }

    out.metaJson = metaResp.body;
    out.title = metaVar.getProperty("title", "").toString();
    out.artist = metaVar.getProperty("artist", "").toString();
    out.revisionId = metaVar.getProperty("revisionId", "").toString();
    out.imageHash = metaVar.getProperty("image", "").toString();
    out.defaultTrack = std::max(0, static_cast<int>(metaVar.getProperty("defaultTrack", 0)));

    if (out.revisionId.isEmpty() || out.imageHash.isEmpty())
    {
        out.errorCode = "MISSING_REVISION_OR_IMAGE";
        out.errorMessage = juce::String::fromUTF8("Faltan revisionId o image en /api/meta/") + juce::String(songId);
        return out;
    }

    for (int i = 0; i < tracksArr->size(); ++i)
        out.tracks.push_back(parseTrackSummary((*tracksArr)[i], i));

    const std::string revStr = out.revisionId.toStdString();
    const std::string imgStr = out.imageHash.toStdString();
    const size_t numTracks = out.tracks.size();
    const int totalSteps = static_cast<int>(numTracks) + 2; // meta + N tracks + video-points

    out.rawTrackJsons.resize(numTracks);

    std::atomic<int> completedSteps { 1 };
    std::atomic<bool> preferFallbackCdn { false };
    std::atomic<bool> abortFlag { false };
    std::atomic<bool> anyCancelled { false };
    std::mutex errAndProgressMutex;
    juce::String firstErrorCode;
    juce::String firstErrorMessage;

    auto reportProgress = [&](const juce::String& stage)
    {
        if (!onProgress)
            return;
        const int done = completedSteps.load(std::memory_order_relaxed);
        std::lock_guard<std::mutex> lock(errAndProgressMutex);
        onProgress(done, totalSteps, stage);
    };

    reportProgress(juce::String::fromUTF8("Descargando pistas (0/") + juce::String(static_cast<int>(numTracks)) + ")...");

    // 2. Bounded parallel download of all tracks + best-effort /api/video-points (with sticky CDN fallback)
    const size_t totalJobs = numTracks + 1; // [0..numTracks-1] = tracks, [numTracks] = video-points
    std::atomic<size_t> nextJob { 0 };

    auto runWorker = [&]()
    {
        while (true)
        {
            if (isCancelled(cancelFlag) || abortFlag.load(std::memory_order_relaxed))
            {
                if (isCancelled(cancelFlag))
                    anyCancelled.store(true, std::memory_order_relaxed);
                break;
            }

            const size_t jobIdx = nextJob.fetch_add(1, std::memory_order_relaxed);
            if (jobIdx >= totalJobs)
                break;

            if (jobIdx == numTracks)
            {
                // Best-effort GET /api/video-points/{songId}/{revisionId}/list
                const std::string vpUrl = "https://www.songsterr.com/api/video-points/" + externalId + "/" + revStr + "/list";
                const auto vpResp = getWithRetry(vpUrl, false, cancelFlag);
                if (vpResp.ok() && !vpResp.body.empty())
                {
                    std::lock_guard<std::mutex> lock(errAndProgressMutex);
                    out.videoPointsJson = vpResp.body;
                }
                completedSteps.fetch_add(1, std::memory_order_relaxed);
                reportProgress(juce::String::fromUTF8("Sincronización YouTube comprobada..."));
                continue;
            }

            const std::string primaryUrl = "https://dqsljvtekg760.cloudfront.net/" + externalId + "/"
                                           + revStr + "/" + imgStr + "/" + std::to_string(jobIdx) + ".json";
            const std::string fallbackCdnUrl = "https://d3d3l6a6rcgkaf.cloudfront.net/" + externalId + "/"
                                               + revStr + "/" + imgStr + "/" + std::to_string(jobIdx) + ".json";

            const bool startWithFallback = preferFallbackCdn.load(std::memory_order_relaxed);
            const std::string& firstUrl = startWithFallback ? fallbackCdnUrl : primaryUrl;
            const std::string& secondUrl = startWithFallback ? primaryUrl : fallbackCdnUrl;

            auto trResp = getWithRetry(firstUrl, false, cancelFlag);
            if (trResp.error == "CANCELLED" || isCancelled(cancelFlag))
            {
                anyCancelled.store(true, std::memory_order_relaxed);
                abortFlag.store(true, std::memory_order_relaxed);
                break;
            }

            if (!trResp.ok() && (trResp.statusCode == 403 || trResp.statusCode == 404))
            {
                auto secondResp = getWithRetry(secondUrl, false, cancelFlag);
                if (secondResp.error == "CANCELLED" || isCancelled(cancelFlag))
                {
                    anyCancelled.store(true, std::memory_order_relaxed);
                    abortFlag.store(true, std::memory_order_relaxed);
                    break;
                }
                if (secondResp.ok() && !startWithFallback)
                    preferFallbackCdn.store(true, std::memory_order_relaxed);
                trResp = std::move(secondResp);
            }

            if (!trResp.ok())
            {
                {
                    std::lock_guard<std::mutex> lock(errAndProgressMutex);
                    if (firstErrorCode.isEmpty())
                    {
                        firstErrorCode = trResp.error.empty()
                                             ? ("TRACK_HTTP_" + juce::String(trResp.statusCode))
                                             : fromUtf8(trResp.error);
                        firstErrorMessage = (trResp.statusCode == 429)
                                                ? formatUserErrorMessage("TRACK_HTTP_429")
                                                : (juce::String::fromUTF8("Error descargando pista ")
                                                   + juce::String(static_cast<int>(jobIdx) + 1)
                                                   + " desde CloudFront (" + firstErrorCode + ")");
                    }
                }
                abortFlag.store(true, std::memory_order_relaxed);
                break;
            }

            out.rawTrackJsons[jobIdx] = std::move(trResp.body);
            const int doneNow = completedSteps.fetch_add(1, std::memory_order_relaxed) + 1;
            const int tracksDone = std::min(static_cast<int>(numTracks), std::max(0, doneNow - 1));
            reportProgress(juce::String::fromUTF8("Descargando pistas (")
                           + juce::String(tracksDone) + "/" + juce::String(static_cast<int>(numTracks)) + ")...");
        }
    };

    const int maxWorkers = std::clamp(config.maxConcurrentDownloads, 1, 6);
    const size_t workerCount = std::min<size_t>(static_cast<size_t>(maxWorkers), totalJobs);
    if (workerCount <= 1)
    {
        runWorker();
    }
    else
    {
        std::vector<std::thread> workers;
        workers.reserve(workerCount);
        for (size_t w = 0; w < workerCount; ++w)
            workers.emplace_back(runWorker);
        for (auto& th : workers)
        {
            if (th.joinable())
                th.join();
        }
    }

    if (anyCancelled.load(std::memory_order_relaxed) || isCancelled(cancelFlag))
    {
        out.cancelled = true;
        out.errorCode = "CANCELLED";
        out.errorMessage = juce::String::fromUTF8("Descarga cancelada.");
        out.rawTrackJsons.clear();
        return out;
    }

    if (firstErrorCode.isNotEmpty())
    {
        out.errorCode = firstErrorCode;
        out.errorMessage = firstErrorMessage;
        out.rawTrackJsons.clear();
        return out;
    }

    out.ok = true;
    return out;
}

juce::String SongsterrClient::buildWebConversionPayloadJson(const SongsterrFetchResult& bundle)
{
    auto isRawJsonObject = [](const std::string& raw) -> bool
    {
        size_t s = 0;
        while (s < raw.size() && std::isspace(static_cast<unsigned char>(raw[s]))) ++s;
        size_t e = raw.size();
        while (e > s && std::isspace(static_cast<unsigned char>(raw[e - 1]))) --e;
        return (e - s >= 2) && raw[s] == '{' && raw[e - 1] == '}';
    };

    auto appendRawOrEscaped = [&](std::string& dst, const std::string& raw, bool fallbackEmptyObj)
    {
        if (isRawJsonObject(raw))
        {
            dst.append(raw);
        }
        else if (raw.empty() && fallbackEmptyObj)
        {
            dst.append("{}");
        }
        else
        {
            dst.append(juce::JSON::toString(juce::var(fromUtf8(raw)), true).toStdString());
        }
    };

    size_t estimatedBytes = 256 + bundle.metaJson.size();
    for (const auto& raw : bundle.rawTrackJsons)
        estimatedBytes += raw.size() + 4;

    std::string json;
    json.reserve(estimatedBytes);
    json.append("{\"songId\":");
    json.append(std::to_string(bundle.songId));
    json.append(",\"revisionId\":");
    json.append(juce::JSON::toString(juce::var(bundle.revisionId), true).toStdString());
    json.append(",\"title\":");
    json.append(juce::JSON::toString(juce::var(bundle.title), true).toStdString());
    json.append(",\"artist\":");
    json.append(juce::JSON::toString(juce::var(bundle.artist), true).toStdString());
    json.append(",\"defaultTrack\":");
    json.append(std::to_string(bundle.defaultTrack));
    json.append(",\"meta\":");
    appendRawOrEscaped(json, bundle.metaJson, true);
    json.append(",\"rawTrackJsons\":[");
    for (size_t i = 0; i < bundle.rawTrackJsons.size(); ++i)
    {
        if (i > 0)
            json.push_back(',');
        appendRawOrEscaped(json, bundle.rawTrackJsons[i], false);
    }
    json.append("]}");

    return fromUtf8(json);
}

bool SongsterrClient::parseVideoPointsToSyncMap(const juce::String& videoPointsJson,
                                                const juce::String& metaJson,
                                                const juce::String& songLibraryId,
                                                double defaultTempoBpm,
                                                juce::String& outYouTubeVideoId,
                                                SyncMap& outSyncMap)
{
    outYouTubeVideoId.clear();
    outSyncMap.clear();
    outSyncMap.songId = songLibraryId;
    outSyncMap.defaultTempoBpm = (defaultTempoBpm >= 20.0 && defaultTempoBpm <= 400.0) ? defaultTempoBpm : 120.0;

    struct Candidate
    {
        juce::String videoId;
        std::vector<SyncPoint> points;
        int priorityScore = 0;
    };

    std::optional<Candidate> best;

    if (videoPointsJson.trim().isNotEmpty())
    {
        const auto parsed = juce::JSON::parse(videoPointsJson);
        if (auto* arr = parsed.getArray())
        {
            for (const auto& item : *arr)
            {
                auto* obj = item.getDynamicObject();
                if (obj == nullptr)
                    continue;

                const auto vid = obj->getProperty("videoId").toString().trim();
                if (!TabSearchProviders::isValidYouTubeVideoId(vid))
                    continue;

                std::vector<SyncPoint> pts;
                if (auto* ptsArr = obj->getProperty("points").getArray())
                {
                    double lastMs = -1.0;
                    for (int barIdx = 0; barIdx < ptsArr->size(); ++barIdx)
                    {
                        const auto& v = (*ptsArr)[barIdx];
                        if (!v.isDouble() && !v.isInt() && !v.isInt64())
                            continue;
                        const double sec = static_cast<double>(v);
                        if (!std::isfinite(sec) || sec < 0.0)
                            continue;
                        const double ms = sec * 1000.0;
                        if (ms <= lastMs)
                            continue;

                        SyncPoint sp;
                        sp.barIndex = barIdx;
                        sp.barPosition = 0.0;
                        sp.barOccurrence = 0;
                        sp.mediaTimeMs = ms;
                        sp.source = SyncPointSource::imported;
                        sp.confidence = 0.90;
                        pts.push_back(sp);
                        lastMs = ms;
                    }
                }

                int score = static_cast<int>(pts.size());
                const auto status = obj->getProperty("status").toString().toLowerCase();
                const auto feature = obj->getProperty("feature").toString().toLowerCase();
                if (status == "done" || status.isEmpty())
                    score += 10000;
                if (feature == "backing" || feature == "original")
                    score += 5000;
                else if (feature.isEmpty())
                    score += 2000;

                if (!best.has_value() || score > best->priorityScore)
                {
                    Candidate c;
                    c.videoId = vid;
                    c.points = std::move(pts);
                    c.priorityScore = score;
                    best = std::move(c);
                }
            }
        }
    }

    if (best.has_value())
    {
        outYouTubeVideoId = best->videoId;
        outSyncMap.mediaSourceKey = "youtube:" + outYouTubeVideoId;
        if (best->points.size() >= 2)
        {
            juce::String err;
            (void) outSyncMap.setPoints(best->points, &err);
        }
    }

    // Fallback to meta.videos if video-points yielded no YouTube videoId
    if (outYouTubeVideoId.isEmpty() && metaJson.trim().isNotEmpty())
    {
        const auto metaVar = juce::JSON::parse(metaJson);
        if (auto* videos = metaVar.getProperty("videos", juce::var()).getArray())
        {
            juce::String fallbackVid;
            for (const auto& item : *videos)
            {
                auto* obj = item.getDynamicObject();
                if (obj == nullptr)
                    continue;
                const auto vid = obj->getProperty("videoId").toString().trim();
                if (!TabSearchProviders::isValidYouTubeVideoId(vid))
                    continue;

                const auto status = obj->getProperty("status").toString().toLowerCase();
                const auto feature = obj->getProperty("feature").toString().toLowerCase();
                if ((status == "done" || status.isEmpty()) && (feature == "backing" || feature == "original"))
                {
                    outYouTubeVideoId = vid;
                    break;
                }
                if (fallbackVid.isEmpty() && (status == "done" || status.isEmpty()))
                    fallbackVid = vid;
            }
            if (outYouTubeVideoId.isEmpty())
                outYouTubeVideoId = fallbackVid;
            if (outYouTubeVideoId.isNotEmpty())
                outSyncMap.mediaSourceKey = "youtube:" + outYouTubeVideoId;
        }
    }

    return outYouTubeVideoId.isNotEmpty() || !outSyncMap.isEmpty();
}

} // namespace omnitube::omnitabs
