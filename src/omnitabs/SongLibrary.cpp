#include "omnitabs/SongLibrary.h"

#include <algorithm>

namespace omnitube::omnitabs
{
namespace
{
juce::String sanitizeId(const juce::String& raw)
{
    juce::String out;
    for (int i = 0; i < raw.length(); ++i)
    {
        const auto c = raw[i];
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
            (c >= '0' && c <= '9') || c == '-' || c == '_')
            out += c;
    }
    return out.isEmpty() ? juce::Uuid().toDashedString() : out;
}
} // namespace

SongLibrary::SongLibrary(const AppPaths& paths)
    : appPaths(paths)
{
}

juce::File SongLibrary::getOmniTabsRootDir() const { return appPaths.getOmniTabsDir(); }
juce::File SongLibrary::getScoresDir() const { return getOmniTabsRootDir().getChildFile("scores"); }
juce::File SongLibrary::getSyncMapsDir() const { return getOmniTabsRootDir().getChildFile("syncmaps"); }
juce::File SongLibrary::getLibraryFile() const { return getOmniTabsRootDir().getChildFile("library.json"); }

juce::File SongLibrary::getSyncMapFile(const juce::String& songId) const
{
    return getSyncMapsDir().getChildFile(sanitizeId(songId) + ".sync.json");
}

bool SongLibrary::writeTextAtomically(const juce::File& target, const juce::String& content)
{
    const auto parent = target.getParentDirectory();
    if (!parent.isDirectory() && !parent.createDirectory())
        return false;

    const auto tmp = parent.getChildFile(target.getFileName() + ".tmp");
    if (!tmp.replaceWithText(content))
        return false;

    if (!tmp.moveFileTo(target))
    {
        tmp.deleteFile();
        return false;
    }
    return true;
}

bool SongLibrary::load()
{
    entries.clear();
    const auto file = getLibraryFile();
    if (!file.existsAsFile())
        return true;

    juce::var parsed;
    if (juce::JSON::parse(file.loadFileAsString(), parsed).failed())
        return false;

    auto* root = parsed.getDynamicObject();
    if (root == nullptr)
        return false;

    const int schema = static_cast<int>(root->getProperty("schemaVersion"));
    if (schema != kSchemaVersion)
        return false;

    if (auto* arr = root->getProperty("entries").getArray())
    {
        for (const auto& item : *arr)
        {
            auto* o = item.getDynamicObject();
            if (o == nullptr) continue;

            SongLibraryEntry e;
            e.id = o->getProperty("id").toString();
            if (e.id.isEmpty()) continue;
            e.title = o->getProperty("title").toString();
            e.artist = o->getProperty("artist").toString();
            e.album = o->getProperty("album").toString();
            e.format = o->getProperty("format").toString();
            e.managedScorePath = o->getProperty("managedScorePath").toString();
            e.originalSourcePath = o->getProperty("originalSourcePath").toString();
            e.scoreSha256Hex = o->getProperty("scoreSha256Hex").toString();
            e.initialTempoBpm = o->hasProperty("initialTempoBpm")
                                    ? static_cast<double>(o->getProperty("initialTempoBpm")) : 120.0;
            e.barCount = static_cast<int>(o->getProperty("barCount"));
            if (auto* tracks = o->getProperty("trackNames").getArray())
            {
                for (const auto& tn : *tracks)
                    e.trackNames.push_back(tn.toString());
            }
            e.isFavorite = static_cast<bool>(o->getProperty("isFavorite"));
            e.preferredTrackIndex = std::max(0, static_cast<int>(o->getProperty("preferredTrackIndex")));
            e.preferredSpeed = o->hasProperty("preferredSpeed")
                                   ? std::clamp(static_cast<double>(o->getProperty("preferredSpeed")), 0.25, 2.0) : 1.0;
            e.loopStartBar = o->hasProperty("loopStartBar") ? static_cast<int>(o->getProperty("loopStartBar")) : -1;
            e.loopEndBar = o->hasProperty("loopEndBar") ? static_cast<int>(o->getProperty("loopEndBar")) : -1;
            e.linkedLocalAudioPath = o->getProperty("linkedLocalAudioPath").toString();
            e.linkedYouTubeVideoId = o->getProperty("linkedYouTubeVideoId").toString();
            e.linkedYouTubeTitle = o->getProperty("linkedYouTubeTitle").toString();
            e.linkedSceneId = o->getProperty("linkedSceneId").toString();
            e.linkedGuitarProfileId = o->getProperty("linkedGuitarProfileId").toString();
            e.notes = o->getProperty("notes").toString();
            e.addedUtc = o->getProperty("addedUtc").toString();
            e.lastOpenedUtc = o->getProperty("lastOpenedUtc").toString();
            entries.push_back(std::move(e));
        }
    }
    return true;
}

bool SongLibrary::save() const
{
    if (!appPaths.ensureUserDirectoriesExist())
        return false;

    auto root = std::make_unique<juce::DynamicObject>();
    root->setProperty("schemaVersion", kSchemaVersion);

    juce::Array<juce::var> arr;
    for (const auto& e : entries)
    {
        auto o = std::make_unique<juce::DynamicObject>();
        o->setProperty("id", e.id);
        o->setProperty("title", e.title);
        o->setProperty("artist", e.artist);
        o->setProperty("album", e.album);
        o->setProperty("format", e.format);
        o->setProperty("managedScorePath", e.managedScorePath);
        o->setProperty("originalSourcePath", e.originalSourcePath);
        o->setProperty("scoreSha256Hex", e.scoreSha256Hex);
        o->setProperty("initialTempoBpm", e.initialTempoBpm);
        o->setProperty("barCount", e.barCount);

        juce::Array<juce::var> tracks;
        for (const auto& tn : e.trackNames)
            tracks.add(tn);
        o->setProperty("trackNames", tracks);

        o->setProperty("isFavorite", e.isFavorite);
        o->setProperty("preferredTrackIndex", e.preferredTrackIndex);
        o->setProperty("preferredSpeed", e.preferredSpeed);
        o->setProperty("loopStartBar", e.loopStartBar);
        o->setProperty("loopEndBar", e.loopEndBar);
        o->setProperty("linkedLocalAudioPath", e.linkedLocalAudioPath);
        o->setProperty("linkedYouTubeVideoId", e.linkedYouTubeVideoId);
        o->setProperty("linkedYouTubeTitle", e.linkedYouTubeTitle);
        o->setProperty("linkedSceneId", e.linkedSceneId);
        o->setProperty("linkedGuitarProfileId", e.linkedGuitarProfileId);
        o->setProperty("notes", e.notes);
        o->setProperty("addedUtc", e.addedUtc);
        o->setProperty("lastOpenedUtc", e.lastOpenedUtc);
        arr.add(juce::var(o.release()));
    }
    root->setProperty("entries", arr);

    return writeTextAtomically(getLibraryFile(), juce::JSON::toString(juce::var(root.release()), false));
}

ScoreImportResult SongLibrary::importAndAddScore(const juce::File& sourceFile,
                                                 SongLibraryEntry& outEntry)
{
    auto res = ScoreImporter::importScoreFile(sourceFile, getScoresDir());
    if (!res.ok)
        return res;

    // Deduplicate by SHA-256 if already in library
    for (auto& existing : entries)
    {
        if (existing.scoreSha256Hex.isNotEmpty() && existing.scoreSha256Hex == res.metadata.sha256Hex)
        {
            existing.managedScorePath = res.managedScoreFile.getFullPathName();
            existing.lastOpenedUtc = juce::Time::getCurrentTime().toISO8601(true);
            outEntry = existing;
            save();
            return res;
        }
    }

    SongLibraryEntry e;
    e.id = "song_" + res.metadata.sha256Hex.substring(0, 16);
    e.title = res.metadata.title;
    e.artist = res.metadata.artist;
    e.album = res.metadata.album;
    e.format = res.metadata.format;
    e.managedScorePath = res.managedScoreFile.getFullPathName();
    e.originalSourcePath = res.originalSourcePath;
    e.scoreSha256Hex = res.metadata.sha256Hex;
    e.initialTempoBpm = res.metadata.initialTempoBpm;
    e.barCount = res.metadata.barCount;
    e.trackNames = res.metadata.trackNames;
    e.addedUtc = juce::Time::getCurrentTime().toISO8601(true);
    e.lastOpenedUtc = e.addedUtc;

    entries.push_back(e);
    outEntry = e;
    save();
    return res;
}

bool SongLibrary::upsertEntry(const SongLibraryEntry& entry)
{
    if (entry.id.isEmpty())
        return false;

    for (auto& existing : entries)
    {
        if (existing.id == entry.id)
        {
            existing = entry;
            return save();
        }
    }
    entries.push_back(entry);
    return save();
}

bool SongLibrary::removeEntry(const juce::String& songId, bool deleteManagedCopy)
{
    auto it = std::find_if(entries.begin(), entries.end(),
                           [&](const SongLibraryEntry& e) { return e.id == songId; });
    if (it == entries.end())
        return false;

    if (deleteManagedCopy && it->managedScorePath.isNotEmpty())
    {
        const juce::File managed(it->managedScorePath);
        const auto scoresRoot = getScoresDir().getFullPathName();
        // Safety guard: ONLY delete if the file is strictly inside our managed scores directory
        if (managed.existsAsFile() && managed.getFullPathName().startsWithIgnoreCase(scoresRoot))
            managed.deleteFile();
    }

    const auto syncFile = getSyncMapFile(songId);
    if (syncFile.existsAsFile())
        syncFile.deleteFile();

    entries.erase(it);
    return save();
}

bool SongLibrary::toggleFavorite(const juce::String& songId)
{
    for (auto& e : entries)
    {
        if (e.id == songId)
        {
            e.isFavorite = !e.isFavorite;
            return save();
        }
    }
    return false;
}

void SongLibrary::touchLastOpened(const juce::String& songId)
{
    for (auto& e : entries)
    {
        if (e.id == songId)
        {
            e.lastOpenedUtc = juce::Time::getCurrentTime().toISO8601(true);
            save();
            return;
        }
    }
}

std::optional<SongLibraryEntry> SongLibrary::findById(const juce::String& songId) const
{
    for (const auto& e : entries)
        if (e.id == songId)
            return e;
    return std::nullopt;
}

juce::String SongLibrary::normalizeSearchText(const juce::String& text)
{
    auto s = text.trim().toLowerCase();
    s = s.replace(juce::String::fromUTF8("á"), "a").replace(juce::String::fromUTF8("Á"), "a")
         .replace(juce::String::fromUTF8("é"), "e").replace(juce::String::fromUTF8("É"), "e")
         .replace(juce::String::fromUTF8("í"), "i").replace(juce::String::fromUTF8("Í"), "i")
         .replace(juce::String::fromUTF8("ó"), "o").replace(juce::String::fromUTF8("Ó"), "o")
         .replace(juce::String::fromUTF8("ú"), "u").replace(juce::String::fromUTF8("Ú"), "u")
         .replace(juce::String::fromUTF8("ñ"), "n").replace(juce::String::fromUTF8("Ñ"), "n")
         .replace(juce::String::fromUTF8("ü"), "u").replace(juce::String::fromUTF8("Ü"), "u");
    return s;
}

std::vector<SongLibraryEntry> SongLibrary::search(const juce::String& query, bool favoritesOnly) const
{
    const auto q = normalizeSearchText(query);
    const auto tokens = juce::StringArray::fromTokens(q, " \t", "");

    std::vector<SongLibraryEntry> result;
    for (const auto& e : entries)
    {
        if (favoritesOnly && !e.isFavorite)
            continue;

        if (tokens.isEmpty())
        {
            result.push_back(e);
            continue;
        }

        const auto haystack = normalizeSearchText(e.title + " " + e.artist + " " + e.album + " " + e.notes);
        bool allMatch = true;
        for (const auto& tok : tokens)
        {
            if (tok.isNotEmpty() && !haystack.contains(tok))
            {
                allMatch = false;
                break;
            }
        }
        if (allMatch)
            result.push_back(e);
    }

    std::sort(result.begin(), result.end(), [](const SongLibraryEntry& a, const SongLibraryEntry& b)
    {
        if (a.isFavorite != b.isFavorite)
            return a.isFavorite > b.isFavorite;
        return a.title.compareIgnoreCase(b.title) < 0;
    });
    return result;
}

bool SongLibrary::hasManagedScoreHashChanged(const SongLibraryEntry& entry) const
{
    if (entry.scoreSha256Hex.isEmpty() || entry.managedScorePath.isEmpty())
        return false;
    const juce::File f(entry.managedScorePath);
    if (!f.existsAsFile())
        return true;
    return ScoreImporter::computeFileSha256Hex(f) != entry.scoreSha256Hex;
}

bool SongLibrary::saveSyncMap(const SyncMap& map) const
{
    if (map.songId.isEmpty())
        return false;
    const auto validation = map.validate();
    if (!validation.ok)
        return false;
    return writeTextAtomically(getSyncMapFile(map.songId), map.toJsonString());
}

bool SongLibrary::loadSyncMap(const juce::String& songId, SyncMap& outMap) const
{
    const auto f = getSyncMapFile(songId);
    if (!f.existsAsFile())
        return false;
    return SyncMap::fromJsonString(f.loadFileAsString(), outMap);
}

} // namespace omnitube::omnitabs
