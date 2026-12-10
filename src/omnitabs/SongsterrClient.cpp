#include "omnitabs/SongsterrClient.h"
#include "omnitabs/TabSearchProviders.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <iomanip>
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
            const int delayMs = config.baseBackoffMs * (1 << std::min(attempt, 4)) + (attempt * 73);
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
                                                      const std::atomic<bool>* cancelFlag)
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
        out.errorMessage = juce::String::fromUTF8("Error descargando /api/meta/")
                           + juce::String(songId) + " (" + out.errorCode + ")";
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

    // 2. GET CloudFront track JSONs (primary CDN with fallback CDN on 403/404)
    out.rawTrackJsons.reserve(out.tracks.size());
    for (size_t i = 0; i < out.tracks.size(); ++i)
    {
        if (isCancelled(cancelFlag))
        {
            out.cancelled = true;
            out.errorCode = "CANCELLED";
            out.errorMessage = juce::String::fromUTF8("Descarga cancelada.");
            return out;
        }

        const std::string primaryUrl = "https://dqsljvtekg760.cloudfront.net/" + externalId + "/"
                                       + revStr + "/" + imgStr + "/" + std::to_string(i) + ".json";
        auto trResp = getWithRetry(primaryUrl, false, cancelFlag);

        if (trResp.error == "CANCELLED" || isCancelled(cancelFlag))
        {
            out.cancelled = true;
            out.errorCode = "CANCELLED";
            out.errorMessage = juce::String::fromUTF8("Descarga cancelada.");
            return out;
        }

        if (!trResp.ok() && (trResp.statusCode == 403 || trResp.statusCode == 404))
        {
            const std::string fallbackCdnUrl = "https://d3d3l6a6rcgkaf.cloudfront.net/" + externalId + "/"
                                               + revStr + "/" + imgStr + "/" + std::to_string(i) + ".json";
            trResp = getWithRetry(fallbackCdnUrl, false, cancelFlag);
        }

        if (trResp.error == "CANCELLED" || isCancelled(cancelFlag))
        {
            out.cancelled = true;
            out.errorCode = "CANCELLED";
            out.errorMessage = juce::String::fromUTF8("Descarga cancelada.");
            return out;
        }

        if (!trResp.ok())
        {
            out.errorCode = trResp.error.empty()
                                ? ("TRACK_HTTP_" + juce::String(trResp.statusCode))
                                : fromUtf8(trResp.error);
            out.errorMessage = juce::String::fromUTF8("Error descargando pista ")
                               + juce::String(static_cast<int>(i) + 1) + " desde CloudFront (" + out.errorCode + ")";
            return out;
        }

        out.rawTrackJsons.push_back(std::move(trResp.body));
    }

    // 3. Best-effort GET /api/video-points/{songId}/{revisionId}/list
    if (!isCancelled(cancelFlag))
    {
        const std::string vpUrl = "https://www.songsterr.com/api/video-points/" + externalId + "/" + revStr + "/list";
        const auto vpResp = getWithRetry(vpUrl, false, cancelFlag);
        if (vpResp.ok() && !vpResp.body.empty())
            out.videoPointsJson = vpResp.body;
    }

    out.ok = true;
    return out;
}

juce::String SongsterrClient::buildWebConversionPayloadJson(const SongsterrFetchResult& bundle)
{
    auto root = std::make_unique<juce::DynamicObject>();
    root->setProperty("songId", static_cast<juce::int64>(bundle.songId));
    root->setProperty("revisionId", bundle.revisionId);
    root->setProperty("title", bundle.title);
    root->setProperty("artist", bundle.artist);
    root->setProperty("defaultTrack", bundle.defaultTrack);
    root->setProperty("meta", parseJsonUtf8(bundle.metaJson));

    juce::Array<juce::var> rawTracks;
    for (const auto& raw : bundle.rawTrackJsons)
        rawTracks.add(fromUtf8(raw));
    root->setProperty("rawTrackJsons", rawTracks);

    return juce::JSON::toString(juce::var(root.release()), true);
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
