#include "omnitabs/TabSearchProviders.h"

#if JUCE_WINDOWS
 #include <windows.h>
 #include <wincred.h>
#endif

namespace omnitube::omnitabs
{
namespace
{
bool isYouTubeIdChar(juce::juce_wchar c) noexcept
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
           (c >= '0' && c <= '9') || c == '-' || c == '_';
}

juce::String extractQueryParam(const juce::String& query, const juce::String& key)
{
    auto pairs = juce::StringArray::fromTokens(query, "&", "");
    const auto prefix = key + "=";
    for (const auto& pair : pairs)
    {
        if (pair.startsWithIgnoreCase(prefix))
            return juce::URL::removeEscapeChars(pair.substring(prefix.length()));
    }
    return {};
}
} // namespace

bool TabSearchProviders::isValidYouTubeVideoId(const juce::String& id)
{
    if (id.length() != 11)
        return false;
    for (int i = 0; i < 11; ++i)
    {
        if (!isYouTubeIdChar(id[i]))
            return false;
    }
    return true;
}

juce::String TabSearchProviders::extractYouTubeVideoId(const juce::String& urlOrId)
{
    const auto trimmed = urlOrId.trim();
    if (trimmed.isEmpty())
        return {};

    if (isValidYouTubeVideoId(trimmed))
        return trimmed;

    juce::URL parsed(trimmed);
    const auto host = parsed.getDomain().toLowerCase();
    const bool isYtHost = host == "youtube.com" || host == "www.youtube.com"
                       || host == "m.youtube.com" || host == "music.youtube.com"
                       || host == "youtube-nocookie.com" || host == "www.youtube-nocookie.com";
    const bool isShortHost = host == "youtu.be" || host == "www.youtu.be";

    if (!isYtHost && !isShortHost)
        return {};

    if (isShortHost)
    {
        auto path = parsed.getSubPath();
        const int qPos = path.indexOfChar('?');
        if (qPos >= 0) path = path.substring(0, qPos);
        const int sPos = path.indexOfChar('/');
        const auto candidate = sPos >= 0 ? path.substring(0, sPos) : path;
        return isValidYouTubeVideoId(candidate) ? candidate : juce::String();
    }

    // Standard youtube.com URLs
    const auto full = trimmed;
    const int qIdx = full.indexOfChar('?');
    if (qIdx >= 0)
    {
        auto qPart = full.substring(qIdx + 1);
        const int hashIdx = qPart.indexOfChar('#');
        if (hashIdx >= 0) qPart = qPart.substring(0, hashIdx);
        const auto v = extractQueryParam(qPart, "v");
        if (isValidYouTubeVideoId(v))
            return v;
    }

    auto subPath = parsed.getSubPath();
    const int subQ = subPath.indexOfChar('?');
    if (subQ >= 0) subPath = subPath.substring(0, subQ);
    auto segments = juce::StringArray::fromTokens(subPath, "/", "");
    if (segments.size() >= 2 && (segments[0] == "embed" || segments[0] == "shorts" || segments[0] == "live"))
    {
        if (isValidYouTubeVideoId(segments[1]))
            return segments[1];
    }

    return {};
}

std::vector<AuthorizedExternalLink> TabSearchProviders::buildAuthorizedExternalLinks(const juce::String& query)
{
    const auto encoded = juce::URL::addEscapeChars(query.trim(), true);
    std::vector<AuthorizedExternalLink> links;

    links.push_back({
        "Songsterr",
        juce::String::fromUTF8("Buscar en Songsterr (navegador)"),
        "https://www.songsterr.com/?pattern=" + encoded,
        juce::String::fromUTF8("Enlace externo autorizado (sin scraping). Descarga tu archivo autorizado e impórtalo en OmniTabs.")
    });

    links.push_back({
        "Ultimate Guitar",
        juce::String::fromUTF8("Buscar en Ultimate Guitar (navegador)"),
        "https://www.ultimate-guitar.com/search.php?search_type=title&value=" + encoded,
        juce::String::fromUTF8("Enlace externo autorizado (sin scraping). Importa archivos .gp/.gpx/.gp5/.musicxml locales.")
    });

    links.push_back({
        "YouTube",
        juce::String::fromUTF8("Buscar canción oficial en YouTube"),
        "https://www.youtube.com/results?search_query=" + encoded,
        juce::String::fromUTF8("Copia la URL del vídeo y pégala en OmniTabs para sincronizarla mediante YouTube IFrame oficial.")
    });

    return links;
}

bool TabSearchProviders::saveYouTubeApiKeyToCredentialManager(const juce::String& apiKey)
{
#if JUCE_WINDOWS
    const auto trimmed = apiKey.trim();
    if (trimmed.isEmpty())
        return deleteYouTubeApiKeyFromCredentialManager();

    const std::wstring target = juce::String(kYouTubeCredTarget).toWideCharPointer();
    const std::string utf8 = trimmed.toStdString();

    CREDENTIALW cred {};
    cred.Type = CRED_TYPE_GENERIC;
    cred.TargetName = const_cast<LPWSTR>(target.c_str());
    cred.CredentialBlobSize = static_cast<DWORD>(utf8.size());
    cred.CredentialBlob = reinterpret_cast<LPBYTE>(const_cast<char*>(utf8.data()));
    cred.Persist = CRED_PERSIST_LOCAL_MACHINE;
    cred.UserName = const_cast<LPWSTR>(L"OmniTube5");

    return CredWriteW(&cred, 0) == TRUE;
#else
    juce::ignoreUnused(apiKey);
    return false;
#endif
}

juce::String TabSearchProviders::loadYouTubeApiKeyFromCredentialManager()
{
#if JUCE_WINDOWS
    const std::wstring target = juce::String(kYouTubeCredTarget).toWideCharPointer();
    PCREDENTIALW pCred = nullptr;
    if (!CredReadW(target.c_str(), CRED_TYPE_GENERIC, 0, &pCred) || pCred == nullptr)
        return {};

    juce::String key;
    if (pCred->CredentialBlob != nullptr && pCred->CredentialBlobSize > 0)
        key = juce::String::fromUTF8(reinterpret_cast<const char*>(pCred->CredentialBlob),
                                     static_cast<int>(pCred->CredentialBlobSize));
    CredFree(pCred);
    return key.trim();
#else
    return {};
#endif
}

bool TabSearchProviders::deleteYouTubeApiKeyFromCredentialManager()
{
#if JUCE_WINDOWS
    const std::wstring target = juce::String(kYouTubeCredTarget).toWideCharPointer();
    const BOOL ok = CredDeleteW(target.c_str(), CRED_TYPE_GENERIC, 0);
    return ok == TRUE || GetLastError() == ERROR_NOT_FOUND;
#else
    return false;
#endif
}

std::vector<YouTubeSearchResult> TabSearchProviders::searchYouTubeOfficialApi(
    const juce::String& query,
    const juce::String& apiKey,
    juce::String& outStatusMessage,
    int maxResults)
{
    std::vector<YouTubeSearchResult> results;
    const auto q = query.trim();
    const auto key = apiKey.trim();

    if (q.isEmpty())
    {
        outStatusMessage = juce::String::fromUTF8("Introduce una canción o artista para buscar.");
        return results;
    }
    if (key.isEmpty())
    {
        outStatusMessage = juce::String::fromUTF8("Sin API Key de YouTube Data API v3 configurada. Pega una URL de YouTube directamente o guarda tu clave en Credential Manager.");
        return results;
    }

    const int clampedMax = std::clamp(maxResults, 1, 10);
    const juce::String urlStr =
        "https://www.googleapis.com/youtube/v3/search?part=snippet&type=video&videoEmbeddable=true&maxResults="
        + juce::String(clampedMax)
        + "&q=" + juce::URL::addEscapeChars(q, true)
        + "&key=" + juce::URL::addEscapeChars(key, true);

    juce::URL url(urlStr);
    auto options = juce::URL::InputStreamOptions(juce::URL::ParameterHandling::inAddress)
                       .withConnectionTimeoutMs(6000)
                       .withNumRedirectsToFollow(2);

    auto stream = url.createInputStream(options);
    if (stream == nullptr)
    {
        outStatusMessage = juce::String::fromUTF8("No se pudo conectar con YouTube Data API v3 (sin red o timeout).");
        return results;
    }

    const auto body = stream->readEntireStreamAsString();
    juce::var parsed;
    if (juce::JSON::parse(body, parsed).failed())
    {
        outStatusMessage = juce::String::fromUTF8("Respuesta JSON inválida desde YouTube Data API v3.");
        return results;
    }

    if (auto* root = parsed.getDynamicObject())
    {
        if (root->hasProperty("error"))
        {
            outStatusMessage = juce::String::fromUTF8("YouTube API devolvió un error (verifica tu clave o cuota).");
            return results;
        }
        if (auto* items = root->getProperty("items").getArray())
        {
            for (const auto& item : *items)
            {
                auto* io = item.getDynamicObject();
                if (io == nullptr) continue;
                auto* idObj = io->getProperty("id").getDynamicObject();
                auto* snip = io->getProperty("snippet").getDynamicObject();
                if (idObj == nullptr || snip == nullptr) continue;

                const auto vid = idObj->getProperty("videoId").toString();
                if (!isValidYouTubeVideoId(vid)) continue;

                YouTubeSearchResult r;
                r.videoId = vid;
                r.title = snip->getProperty("title").toString();
                r.channelTitle = snip->getProperty("channelTitle").toString();
                if (auto* thumbs = snip->getProperty("thumbnails").getDynamicObject())
                {
                    if (auto* def = thumbs->getProperty("default").getDynamicObject())
                        r.thumbnailUrl = def->getProperty("url").toString();
                }
                results.push_back(std::move(r));
            }
        }
    }

    outStatusMessage = juce::String(results.size()) + juce::String::fromUTF8(" resultado(s) de YouTube Data API v3.");
    return results;
}

std::vector<MusicBrainzRecording> TabSearchProviders::searchMusicBrainz(
    const juce::String& query,
    juce::String& outStatusMessage,
    int maxResults)
{
    std::vector<MusicBrainzRecording> results;
    const auto q = query.trim();
    if (q.isEmpty())
    {
        outStatusMessage = juce::String::fromUTF8("Consulta vacía.");
        return results;
    }

    const int clampedMax = std::clamp(maxResults, 1, 10);
    const juce::String urlStr =
        "https://musicbrainz.org/ws/2/recording/?fmt=json&limit="
        + juce::String(clampedMax)
        + "&query=" + juce::URL::addEscapeChars(q, true);

    juce::URL url(urlStr);
    auto options = juce::URL::InputStreamOptions(juce::URL::ParameterHandling::inAddress)
                       .withExtraHeaders("User-Agent: OmniTube5/0.1.0 (https://github.com/fabi799/OmniTube5)\r\n")
                       .withConnectionTimeoutMs(6000)
                       .withNumRedirectsToFollow(2);

    auto stream = url.createInputStream(options);
    if (stream == nullptr)
    {
        outStatusMessage = juce::String::fromUTF8("No se pudo consultar MusicBrainz (sin conexión o timeout).");
        return results;
    }

    juce::var parsed;
    if (juce::JSON::parse(stream->readEntireStreamAsString(), parsed).failed())
    {
        outStatusMessage = juce::String::fromUTF8("Respuesta JSON inválida de MusicBrainz.");
        return results;
    }

    if (auto* root = parsed.getDynamicObject())
    {
        if (auto* recs = root->getProperty("recordings").getArray())
        {
            for (const auto& rec : *recs)
            {
                auto* ro = rec.getDynamicObject();
                if (ro == nullptr) continue;

                MusicBrainzRecording r;
                r.mbid = ro->getProperty("id").toString();
                r.title = ro->getProperty("title").toString();
                if (auto* credits = ro->getProperty("artist-credit").getArray(); credits != nullptr && !credits->isEmpty())
                {
                    if (auto* c0 = credits->getReference(0).getDynamicObject())
                        r.artist = c0->getProperty("name").toString();
                }
                if (auto* rels = ro->getProperty("releases").getArray(); rels != nullptr && !rels->isEmpty())
                {
                    if (auto* r0 = rels->getReference(0).getDynamicObject())
                        r.releaseTitle = r0->getProperty("title").toString();
                }
                results.push_back(std::move(r));
            }
        }
    }

    outStatusMessage = juce::String(results.size()) + juce::String::fromUTF8(" grabación(es) en MusicBrainz.");
    return results;
}

} // namespace omnitube::omnitabs
