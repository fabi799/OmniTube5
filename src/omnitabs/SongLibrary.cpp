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

juce::String queueStatusToString(SongQueueStatus s)
{
    switch (s)
    {
        case SongQueueStatus::pendingTab: return "pending_tab";
        case SongQueueStatus::matchedLocal: return "matched_local";
        case SongQueueStatus::suggestedExternalLink: return "suggested_external_link";
    }
    return "pending_tab";
}

SongQueueStatus stringToQueueStatus(const juce::String& s)
{
    if (s == "matched_local") return SongQueueStatus::matchedLocal;
    if (s == "suggested_external_link") return SongQueueStatus::suggestedExternalLink;
    return SongQueueStatus::pendingTab;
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
juce::File SongLibrary::getQueueFile() const { return getOmniTabsRootDir().getChildFile("queue.json"); }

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

juce::String SongLibrary::computeVariantGroupKey(const juce::String& artist, const juce::String& title)
{
    auto clean = [](const juce::String& in)
    {
        const auto norm = normalizeSearchText(in);
        juce::String out;
        for (int i = 0; i < norm.length(); ++i)
        {
            const auto c = norm[i];
            if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9'))
                out += c;
        }
        return out;
    };
    return clean(artist) + "::" + clean(title);
}

bool SongLibrary::load()
{
    entries.clear();
    watchedFolders.clear();
    loadQueue();

    const auto file = getLibraryFile();
    if (!file.existsAsFile())
        return true;

    const auto rawJson = file.loadFileAsString();
    juce::var parsed;
    if (juce::JSON::parse(rawJson, parsed).failed())
        return false;

    auto* root = parsed.getDynamicObject();
    if (root == nullptr)
        return false;

    const int schema = static_cast<int>(root->getProperty("schemaVersion"));
    if (schema != 1 && schema != kSchemaVersion)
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

            if (schema >= 2)
            {
                e.indexedInPlace = static_cast<bool>(o->getProperty("indexedInPlace"));
                e.sourceModifiedMs = static_cast<int64_t>(o->getProperty("sourceModifiedMs"));
                e.sourceSizeBytes = static_cast<int64_t>(o->getProperty("sourceSizeBytes"));
                e.variantGroupKey = o->getProperty("variantGroupKey").toString();
                e.origin = o->getProperty("origin").toString();
                e.licenseInfo = o->getProperty("licenseInfo").toString();
                e.missingFile = static_cast<bool>(o->getProperty("missingFile"));
            }
            if (e.variantGroupKey.isEmpty())
                e.variantGroupKey = computeVariantGroupKey(e.artist, e.title);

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

    if (schema >= 2)
    {
        if (auto* wf = root->getProperty("watchedFolders").getArray())
        {
            for (const auto& folder : *wf)
            {
                const auto p = folder.toString().trim();
                if (p.isNotEmpty())
                    watchedFolders.addIfNotAlreadyThere(p);
            }
        }
    }
    else
    {
        // Clean v1 -> v2 migration with automatic recovery backup
        const auto backupFile = getOmniTabsRootDir().getChildFile("library.schema1.bak.json");
        if (!backupFile.existsAsFile())
            (void) writeTextAtomically(backupFile, rawJson);
        (void) save();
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

        o->setProperty("indexedInPlace", e.indexedInPlace);
        o->setProperty("sourceModifiedMs", e.sourceModifiedMs);
        o->setProperty("sourceSizeBytes", e.sourceSizeBytes);
        o->setProperty("variantGroupKey", e.variantGroupKey);
        o->setProperty("origin", e.origin);
        o->setProperty("licenseInfo", e.licenseInfo);
        o->setProperty("missingFile", e.missingFile);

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

    juce::Array<juce::var> wfArr;
    for (const auto& wf : watchedFolders)
        wfArr.add(wf);
    root->setProperty("watchedFolders", wfArr);

    return writeTextAtomically(getLibraryFile(), juce::JSON::toString(juce::var(root.release()), false));
}

ScoreImportResult SongLibrary::importAndAddScore(const juce::File& sourceFile,
                                                 SongLibraryEntry& outEntry,
                                                 bool saveImmediately)
{
    auto res = ScoreImporter::importScoreFile(sourceFile, getScoresDir());
    if (!res.ok)
        return res;

    for (auto& existing : entries)
    {
        if (existing.scoreSha256Hex.isNotEmpty() && existing.scoreSha256Hex == res.metadata.sha256Hex)
        {
            existing.managedScorePath = res.managedScoreFile.getFullPathName();
            existing.missingFile = false;
            existing.lastOpenedUtc = juce::Time::getCurrentTime().toISO8601(true);
            outEntry = existing;
            if (saveImmediately) save();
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
    e.indexedInPlace = false;
    e.sourceModifiedMs = sourceFile.getLastModificationTime().toMilliseconds();
    e.sourceSizeBytes = res.metadata.fileSizeBytes;
    e.variantGroupKey = computeVariantGroupKey(e.artist, e.title);
    e.origin = "local_import";
    e.addedUtc = juce::Time::getCurrentTime().toISO8601(true);
    e.lastOpenedUtc = e.addedUtc;

    entries.push_back(e);
    outEntry = e;
    if (saveImmediately) save();
    return res;
}

ScoreImportResult SongLibrary::indexInPlaceScore(const juce::File& sourceFile,
                                                 SongLibraryEntry& outEntry,
                                                 bool saveImmediately)
{
    ScoreImportResult res;
    res.originalSourcePath = sourceFile.getFullPathName();
    if (!ScoreImporter::validateScoreFile(sourceFile, res.metadata, res.errorMessage))
        return res;

    res.managedScoreFile = sourceFile;
    res.ok = true;

    for (auto& existing : entries)
    {
        if (existing.scoreSha256Hex.isNotEmpty() && existing.scoreSha256Hex == res.metadata.sha256Hex)
        {
            existing.missingFile = false;
            outEntry = existing;
            return res;
        }
    }

    SongLibraryEntry e;
    e.id = "song_" + res.metadata.sha256Hex.substring(0, 16);
    e.title = res.metadata.title;
    e.artist = res.metadata.artist;
    e.album = res.metadata.album;
    e.format = res.metadata.format;
    e.managedScorePath = sourceFile.getFullPathName();
    e.originalSourcePath = sourceFile.getFullPathName();
    e.scoreSha256Hex = res.metadata.sha256Hex;
    e.initialTempoBpm = res.metadata.initialTempoBpm;
    e.barCount = res.metadata.barCount;
    e.trackNames = res.metadata.trackNames;
    e.indexedInPlace = true;
    e.sourceModifiedMs = sourceFile.getLastModificationTime().toMilliseconds();
    e.sourceSizeBytes = res.metadata.fileSizeBytes;
    e.variantGroupKey = computeVariantGroupKey(e.artist, e.title);
    e.origin = "local_indexed";
    e.addedUtc = juce::Time::getCurrentTime().toISO8601(true);
    e.lastOpenedUtc = e.addedUtc;

    entries.push_back(e);
    outEntry = e;
    if (saveImmediately) save();
    return res;
}

bool SongLibrary::upsertEntry(const SongLibraryEntry& entry, bool saveImmediately)
{
    if (entry.id.isEmpty())
        return false;

    for (auto& existing : entries)
    {
        if (existing.id == entry.id)
        {
            existing = entry;
            return saveImmediately ? save() : true;
        }
    }
    entries.push_back(entry);
    return saveImmediately ? save() : true;
}

bool SongLibrary::removeEntry(const juce::String& songId, bool deleteManagedCopy)
{
    auto it = std::find_if(entries.begin(), entries.end(),
                           [&](const SongLibraryEntry& e) { return e.id == songId; });
    if (it == entries.end())
        return false;

    if (deleteManagedCopy && !it->indexedInPlace && it->managedScorePath.isNotEmpty())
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

std::optional<SongLibraryEntry> SongLibrary::findBySha256(const juce::String& sha256Hex) const
{
    if (sha256Hex.isEmpty())
        return std::nullopt;
    for (const auto& e : entries)
        if (e.scoreSha256Hex == sha256Hex)
            return e;
    return std::nullopt;
}

std::optional<SongLibraryEntry> SongLibrary::findBySongsterrId(int64_t songsterrSongId) const
{
    if (songsterrSongId <= 0)
        return std::nullopt;

    const auto prefix = "songsterr://" + juce::String(songsterrSongId) + "/";
    for (const auto& e : entries)
    {
        if (e.origin == "songsterr"
            && e.originalSourcePath.startsWithIgnoreCase(prefix)
            && !e.missingFile
            && e.managedScorePath.isNotEmpty()
            && juce::File(e.managedScorePath).existsAsFile())
        {
            return e;
        }
    }
    return std::nullopt;
}

bool SongLibrary::matchesUnchangedIndexedFile(const juce::File& sourceFile) const
{
    const auto fullPath = sourceFile.getFullPathName();
    const auto sz = sourceFile.getSize();
    const auto mtime = sourceFile.getLastModificationTime().toMilliseconds();
    for (const auto& e : entries)
    {
        if (e.originalSourcePath.equalsIgnoreCase(fullPath)
            && e.sourceSizeBytes == sz
            && e.sourceModifiedMs == mtime
            && !e.missingFile)
        {
            return true;
        }
    }
    return false;
}

std::vector<SongLibraryEntry> SongLibrary::search(const juce::String& query,
                                                  bool favoritesOnly,
                                                  bool missingOnly) const
{
    const auto q = normalizeSearchText(query);
    const auto tokens = juce::StringArray::fromTokens(q, " \t", "");

    std::vector<SongLibraryEntry> result;
    for (const auto& e : entries)
    {
        if (favoritesOnly && !e.isFavorite)
            continue;
        if (missingOnly && !e.missingFile)
            continue;

        if (tokens.isEmpty())
        {
            result.push_back(e);
            continue;
        }

        const auto haystack = normalizeSearchText(e.title + " " + e.artist + " " + e.album + " " + e.notes + " " + e.origin);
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

int SongLibrary::checkMissingFiles()
{
    int missingCount = 0;
    bool changed = false;
    for (auto& e : entries)
    {
        const bool exists = juce::File(e.managedScorePath).existsAsFile();
        const bool isMissing = !exists;
        if (e.missingFile != isMissing)
        {
            e.missingFile = isMissing;
            changed = true;
        }
        if (isMissing)
            ++missingCount;
    }
    if (changed)
        (void) save();
    return missingCount;
}

bool SongLibrary::relocateScoreFile(const juce::String& songId, const juce::File& newFile, juce::String& outError)
{
    ScoreMetadata meta;
    if (!ScoreImporter::validateScoreFile(newFile, meta, outError))
        return false;

    for (auto& e : entries)
    {
        if (e.id == songId)
        {
            e.managedScorePath = newFile.getFullPathName();
            e.originalSourcePath = newFile.getFullPathName();
            e.scoreSha256Hex = meta.sha256Hex;
            e.sourceSizeBytes = meta.fileSizeBytes;
            e.sourceModifiedMs = newFile.getLastModificationTime().toMilliseconds();
            e.missingFile = false;
            return save();
        }
    }
    outError = juce::String::fromUTF8("Canción no encontrada en la biblioteca.");
    return false;
}

bool SongLibrary::addWatchedFolder(const juce::File& folder)
{
    if (!folder.isDirectory())
        return false;
    watchedFolders.addIfNotAlreadyThere(folder.getFullPathName());
    return save();
}

bool SongLibrary::removeWatchedFolder(const juce::String& folderPath)
{
    const int idx = watchedFolders.indexOf(folderPath);
    if (idx < 0)
        return false;
    watchedFolders.remove(idx);
    return save();
}

bool SongLibrary::loadQueue()
{
    queueEntries.clear();
    const auto f = getQueueFile();
    if (!f.existsAsFile())
        return true;

    juce::var parsed;
    if (juce::JSON::parse(f.loadFileAsString(), parsed).failed())
        return false;

    auto* root = parsed.getDynamicObject();
    if (root == nullptr)
        return false;

    if (auto* arr = root->getProperty("queue").getArray())
    {
        for (const auto& item : *arr)
        {
            auto* o = item.getDynamicObject();
            if (o == nullptr) continue;
            SongQueueEntry q;
            q.id = o->getProperty("id").toString();
            q.artist = o->getProperty("artist").toString();
            q.title = o->getProperty("title").toString();
            q.sourceListName = o->getProperty("sourceListName").toString();
            q.linkedLocalSongId = o->getProperty("linkedLocalSongId").toString();
            q.externalUrl = o->getProperty("externalUrl").toString();
            q.status = stringToQueueStatus(o->getProperty("status").toString());
            if (q.title.isNotEmpty())
                queueEntries.push_back(std::move(q));
        }
    }
    return true;
}

bool SongLibrary::saveQueue() const
{
    if (!appPaths.ensureUserDirectoriesExist())
        return false;

    auto root = std::make_unique<juce::DynamicObject>();
    root->setProperty("schemaVersion", 1);
    juce::Array<juce::var> arr;
    for (const auto& q : queueEntries)
    {
        auto o = std::make_unique<juce::DynamicObject>();
        o->setProperty("id", q.id);
        o->setProperty("artist", q.artist);
        o->setProperty("title", q.title);
        o->setProperty("sourceListName", q.sourceListName);
        o->setProperty("linkedLocalSongId", q.linkedLocalSongId);
        o->setProperty("externalUrl", q.externalUrl);
        o->setProperty("status", queueStatusToString(q.status));
        arr.add(juce::var(o.release()));
    }
    root->setProperty("queue", arr);
    return writeTextAtomically(getQueueFile(), juce::JSON::toString(juce::var(root.release()), false));
}

void SongLibrary::addQueueEntries(const std::vector<SongQueueEntry>& items)
{
    for (auto item : items)
    {
        if (item.id.isEmpty())
            item.id = "q_" + juce::Uuid().toDashedString().substring(0, 12);
        queueEntries.push_back(std::move(item));
    }
    refreshQueueLocalMatches();
    (void) saveQueue();
}

bool SongLibrary::removeQueueEntry(const juce::String& queueId)
{
    auto it = std::find_if(queueEntries.begin(), queueEntries.end(),
                           [&](const SongQueueEntry& q) { return q.id == queueId; });
    if (it == queueEntries.end())
        return false;
    queueEntries.erase(it);
    return saveQueue();
}

int SongLibrary::refreshQueueLocalMatches()
{
    int matched = 0;
    for (auto& q : queueEntries)
    {
        const auto qKey = computeVariantGroupKey(q.artist, q.title);
        const auto normTitle = normalizeSearchText(q.title);
        bool found = false;
        for (const auto& e : entries)
        {
            if ((!qKey.isEmpty() && e.variantGroupKey == qKey)
                || (normTitle.isNotEmpty() && normalizeSearchText(e.title) == normTitle
                    && (q.artist.isEmpty() || normalizeSearchText(e.artist).contains(normalizeSearchText(q.artist)))))
            {
                q.linkedLocalSongId = e.id;
                q.status = SongQueueStatus::matchedLocal;
                found = true;
                ++matched;
                break;
            }
        }
        if (!found && q.status == SongQueueStatus::matchedLocal)
        {
            q.linkedLocalSongId.clear();
            q.status = SongQueueStatus::pendingTab;
        }
    }
    return matched;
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
