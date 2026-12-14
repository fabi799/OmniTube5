#include "omnitabs/BulkLibraryImporter.h"
#include "omnitabs/TabSearchProviders.h"

#include <chrono>

#if JUCE_WINDOWS
 #include <windows.h>
#endif

namespace omnitube::omnitabs
{
namespace
{
juce::String csvEscape(const juce::String& s)
{
    if (!s.containsAnyOf(",\"\r\n"))
        return s;
    return "\"" + s.replace("\"", "\"\"") + "\"";
}

bool isPathStrictlyInsideRoot(const juce::File& candidate, const juce::File& root)
{
    const auto cPath = candidate.getFullPathName();
    const auto rPath = root.getFullPathName();
    return cPath.equalsIgnoreCase(rPath)
        || cPath.startsWithIgnoreCase(rPath + juce::File::getSeparatorString());
}
} // namespace

bool BulkLibraryImporter::isReparsePointOrSymlink(const juce::File& dir)
{
#if JUCE_WINDOWS
    const DWORD attrs = GetFileAttributesW(dir.getFullPathName().toWideCharPointer());
    if (attrs != INVALID_FILE_ATTRIBUTES && (attrs & FILE_ATTRIBUTE_REPARSE_POINT) != 0)
        return true;
#endif
    return dir.isSymbolicLink();
}

bool BulkLibraryImporter::isSafeZipEntryName(const juce::String& entryName)
{
    if (entryName.isEmpty())
        return false;
    if (entryName.startsWithChar('/') || entryName.startsWithChar('\\') || entryName.contains(":"))
        return false;
    auto norm = entryName.replaceCharacter('\\', '/');
    auto segs = juce::StringArray::fromTokens(norm, "/", "");
    if (segs.size() > 12)
        return false;
    for (const auto& s : segs)
        if (s == "..")
            return false;
    return true;
}

bool BulkLibraryImporter::isDisallowedExecutableExtension(const juce::String& ext)
{
    const auto e = ext.toLowerCase();
    return e == "exe" || e == "dll" || e == "bat" || e == "cmd" || e == "ps1"
        || e == "vbs" || e == "js" || e == "msi" || e == "com" || e == "scr";
}

BulkImportSummary BulkLibraryImporter::importFiles(SongLibrary& library,
                                                   const juce::Array<juce::File>& files,
                                                   BulkImportMode mode,
                                                   const std::atomic<bool>* cancelFlag,
                                                   std::function<void(const BulkImportProgress&)> onProgress)
{
    const auto t0 = std::chrono::steady_clock::now();
    BulkImportSummary summary;

    for (const auto& f : files)
    {
        if (cancelFlag != nullptr && cancelFlag->load(std::memory_order_relaxed))
        {
            summary.cancelled = true;
            break;
        }
        ++summary.scannedFiles;

        if (!f.existsAsFile() || !ScoreImporter::isSupportedExtension(f.getFileExtension()))
        {
            ++summary.unsupportedSkipped;
            continue;
        }

        if (library.matchesUnchangedIndexedFile(f))
        {
            ++summary.unchangedSkipped;
            continue;
        }

        const auto preCount = library.getEntries().size();
        SongLibraryEntry outEntry;
        const auto res = (mode == BulkImportMode::indexInPlace)
            ? library.indexInPlaceScore(f, outEntry, false)
            : library.importAndAddScore(f, outEntry, false);

        if (!res.ok)
        {
            ++summary.errorCount;
            if (summary.sampleErrors.size() < 10)
                summary.sampleErrors.add(f.getFileName() + ": " + res.errorMessage);
        }
        else if (library.getEntries().size() == preCount)
        {
            ++summary.duplicatesSkipped;
        }
        else
        {
            ++summary.importedCount;
        }

        if (onProgress && (summary.scannedFiles % 5 == 0 || summary.scannedFiles == files.size()))
        {
            onProgress({ summary.scannedFiles, summary.importedCount, summary.duplicatesSkipped,
                         summary.errorCount, f.getFileName() });
        }
    }

    if (summary.importedCount > 0)
    {
        library.refreshQueueLocalMatches();
        (void) library.save();
        (void) library.saveQueue();
    }

    summary.elapsedMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    return summary;
}

BulkImportSummary BulkLibraryImporter::importDirectory(SongLibrary& library,
                                                       const juce::File& rootDir,
                                                       BulkImportMode mode,
                                                       const std::atomic<bool>* cancelFlag,
                                                       std::function<void(const BulkImportProgress&)> onProgress)
{
    const auto t0 = std::chrono::steady_clock::now();
    BulkImportSummary summary;
    if (!rootDir.isDirectory())
        return summary;

    juce::Array<juce::File> discovered;
    std::vector<std::pair<juce::File, int>> stack;
    stack.emplace_back(rootDir, 0);

    while (!stack.empty())
    {
        if (cancelFlag != nullptr && cancelFlag->load(std::memory_order_relaxed))
        {
            summary.cancelled = true;
            break;
        }

        auto [dir, depth] = stack.back();
        stack.pop_back();

        if (depth > kMaxDirectoryDepth)
            continue;
        if (depth > 0 && isReparsePointOrSymlink(dir))
            continue;
        if (!isPathStrictlyInsideRoot(dir, rootDir))
            continue;

        for (const auto& entry : juce::RangedDirectoryIterator(dir, false, "*", juce::File::findFilesAndDirectories))
        {
            const auto child = entry.getFile();
            if (child.isDirectory())
            {
                if (!isReparsePointOrSymlink(child))
                    stack.emplace_back(child, depth + 1);
            }
            else if (child.existsAsFile() && ScoreImporter::isSupportedExtension(child.getFileExtension()))
            {
                discovered.add(child);
            }
        }
    }

    if (summary.cancelled)
    {
        summary.elapsedMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        return summary;
    }

    summary = importFiles(library, discovered, mode, cancelFlag, std::move(onProgress));
    summary.elapsedMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    return summary;
}

BulkImportSummary BulkLibraryImporter::importZipCollection(SongLibrary& library,
                                                           const juce::File& zipFile,
                                                           const std::atomic<bool>* cancelFlag,
                                                           std::function<void(const BulkImportProgress&)> onProgress)
{
    const auto t0 = std::chrono::steady_clock::now();
    BulkImportSummary summary;
    if (!zipFile.existsAsFile())
        return summary;

    juce::ZipFile zip(zipFile);
    const int numEntries = zip.getNumEntries();
    if (numEntries <= 0 || numEntries > kMaxZipEntries)
    {
        summary.errorCount = 1;
        summary.sampleErrors.add(juce::String::fromUTF8("ZIP vacío o supera el límite de 2000 entradas."));
        summary.elapsedMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        return summary;
    }

    const auto tempStage = juce::File::getSpecialLocation(juce::File::tempDirectory)
                               .getChildFile("omnitube5_zip_import_" + juce::Uuid().toDashedString().substring(0, 12));
    (void) tempStage.createDirectory();

    int64_t totalUncompressed = 0;

    for (int i = 0; i < numEntries; ++i)
    {
        if (cancelFlag != nullptr && cancelFlag->load(std::memory_order_relaxed))
        {
            summary.cancelled = true;
            break;
        }

        const auto* entry = zip.getEntry(i);
        if (entry == nullptr || entry->filename.endsWithChar('/'))
            continue;

        ++summary.scannedFiles;

        if (!isSafeZipEntryName(entry->filename))
        {
            ++summary.errorCount;
            if (summary.sampleErrors.size() < 10)
                summary.sampleErrors.add("Zip Slip rechazado: " + entry->filename);
            continue;
        }

        if (entry->uncompressedSize < 0 || entry->uncompressedSize > ScoreImporter::kMaxScoreFileBytes)
        {
            ++summary.errorCount;
            continue;
        }

        totalUncompressed += entry->uncompressedSize;
        if (totalUncompressed > kMaxZipTotalUncompressedBytes
            || (zipFile.getSize() > 0 && static_cast<double>(totalUncompressed) / static_cast<double>(zipFile.getSize()) > kMaxZipCompressionRatio))
        {
            ++summary.errorCount;
            summary.sampleErrors.add(juce::String::fromUTF8("ZIP abortado por superar límite descomprimido (256 MB) o ratio sospechoso (100x)."));
            break;
        }

        const auto normalizedName = entry->filename.replaceCharacter('\\', '/');
        const auto leafName = normalizedName.containsChar('/')
                                  ? normalizedName.fromLastOccurrenceOf("/", false, false)
                                  : normalizedName;
        const auto ext = leafName.fromLastOccurrenceOf(".", false, false).toLowerCase();
        if (isDisallowedExecutableExtension(ext))
        {
            ++summary.errorCount;
            if (summary.sampleErrors.size() < 10)
                summary.sampleErrors.add("Ejecutable rechazado en ZIP: " + leafName);
            continue;
        }

        if (!ScoreImporter::isSupportedExtension(ext))
        {
            ++summary.unsupportedSkipped;
            continue;
        }

        const auto stagedFile = tempStage.getChildFile(juce::String(i) + "_" + leafName);
        std::unique_ptr<juce::InputStream> in(zip.createStreamForEntry(i));
        if (in == nullptr)
        {
            ++summary.errorCount;
            continue;
        }
        {
            std::unique_ptr<juce::FileOutputStream> out(stagedFile.createOutputStream());
            if (out == nullptr || out->writeFromInputStream(*in, entry->uncompressedSize) <= 0)
            {
                ++summary.errorCount;
                stagedFile.deleteFile();
                continue;
            }
        }

        const auto preCount = library.getEntries().size();
        SongLibraryEntry importedEntry;
        const auto res = library.importAndAddScore(stagedFile, importedEntry, false);
        stagedFile.deleteFile();

        if (!res.ok)
        {
            ++summary.errorCount;
            if (summary.sampleErrors.size() < 10)
                summary.sampleErrors.add(leafName + ": " + res.errorMessage);
        }
        else if (library.getEntries().size() == preCount)
        {
            ++summary.duplicatesSkipped;
        }
        else
        {
            ++summary.importedCount;
        }

        if (onProgress && (summary.scannedFiles % 5 == 0 || i + 1 == numEntries))
        {
            onProgress({ summary.scannedFiles, summary.importedCount, summary.duplicatesSkipped,
                         summary.errorCount, leafName });
        }
    }

    (void) tempStage.deleteRecursively();

    if (summary.importedCount > 0)
    {
        library.refreshQueueLocalMatches();
        (void) library.save();
        (void) library.saveQueue();
    }

    summary.elapsedMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    return summary;
}

bool BulkLibraryImporter::exportManifestJson(const SongLibrary& library, const juce::File& destFile)
{
    auto root = std::make_unique<juce::DynamicObject>();
    root->setProperty("schemaVersion", 1);
    root->setProperty("exportedUtc", juce::Time::getCurrentTime().toISO8601(true));

    juce::Array<juce::var> arr;
    for (const auto& e : library.getEntries())
    {
        auto o = std::make_unique<juce::DynamicObject>();
        o->setProperty("artist", e.artist);
        o->setProperty("title", e.title);
        o->setProperty("album", e.album);
        o->setProperty("format", e.format);
        o->setProperty("scorePath", e.originalSourcePath);
        o->setProperty("youtubeVideoId", e.linkedYouTubeVideoId);
        o->setProperty("localAudioPath", e.linkedLocalAudioPath);
        o->setProperty("origin", e.origin);
        o->setProperty("license", e.licenseInfo);
        o->setProperty("notes", e.notes);
        arr.add(juce::var(o.release()));
    }
    root->setProperty("songs", arr);
    return destFile.replaceWithText(juce::JSON::toString(juce::var(root.release()), false));
}

bool BulkLibraryImporter::exportManifestCsv(const SongLibrary& library, const juce::File& destFile)
{
    juce::String csv = "artist,title,album,format,scorePath,youtubeVideoId,origin,license\n";
    for (const auto& e : library.getEntries())
    {
        csv += csvEscape(e.artist) + ","
             + csvEscape(e.title) + ","
             + csvEscape(e.album) + ","
             + csvEscape(e.format) + ","
             + csvEscape(e.originalSourcePath) + ","
             + csvEscape(e.linkedYouTubeVideoId) + ","
             + csvEscape(e.origin) + ","
             + csvEscape(e.licenseInfo) + "\n";
    }
    return destFile.replaceWithText(csv);
}

BulkImportSummary BulkLibraryImporter::importManifestJson(SongLibrary& library, const juce::File& manifestFile)
{
    BulkImportSummary summary;
    if (!manifestFile.existsAsFile())
        return summary;

    juce::var parsed;
    if (juce::JSON::parse(manifestFile.loadFileAsString(), parsed).failed())
    {
        summary.errorCount = 1;
        summary.sampleErrors.add("Manifiesto JSON corrupto.");
        return summary;
    }

    auto* root = parsed.getDynamicObject();
    if (root == nullptr)
        return summary;

    const auto baseDir = manifestFile.getParentDirectory();
    std::vector<SongQueueEntry> pendingQueue;

    if (auto* arr = root->getProperty("songs").getArray())
    {
        for (const auto& item : *arr)
        {
            auto* o = item.getDynamicObject();
            if (o == nullptr) continue;
            ++summary.scannedFiles;

            const auto rawPath = o->getProperty("scorePath").toString().trim();
            const auto artist = o->getProperty("artist").toString().trim();
            const auto title = o->getProperty("title").toString().trim();

            juce::File resolved;
            if (rawPath.isNotEmpty() && !rawPath.contains(".."))
            {
                resolved = juce::File::isAbsolutePath(rawPath) ? juce::File(rawPath) : baseDir.getChildFile(rawPath);
            }

            if (resolved.existsAsFile() && ScoreImporter::isSupportedExtension(resolved.getFileExtension()))
            {
                SongLibraryEntry entry;
                const auto preCount = library.getEntries().size();
                const auto res = library.importAndAddScore(resolved, entry, false);
                if (res.ok)
                {
                    if (artist.isNotEmpty()) entry.artist = artist;
                    if (title.isNotEmpty()) entry.title = title;
                    const auto yt = TabSearchProviders::extractYouTubeVideoId(o->getProperty("youtubeVideoId").toString());
                    if (yt.isNotEmpty()) entry.linkedYouTubeVideoId = yt;
                    entry.licenseInfo = o->getProperty("license").toString();
                    entry.origin = o->getProperty("origin").toString();
                    library.upsertEntry(entry, false);
                    if (library.getEntries().size() > preCount) ++summary.importedCount;
                    else ++summary.duplicatesSkipped;
                }
                else
                {
                    ++summary.errorCount;
                }
            }
            else if (title.isNotEmpty())
            {
                SongQueueEntry q;
                q.artist = artist;
                q.title = title;
                q.sourceListName = manifestFile.getFileName();
                q.status = SongQueueStatus::pendingTab;
                const auto links = TabSearchProviders::buildAuthorizedExternalLinks(artist + " " + title);
                if (!links.empty())
                    q.externalUrl = links[0].url;
                pendingQueue.push_back(std::move(q));
            }
        }
    }

    if (summary.importedCount > 0)
        (void) library.save();
    if (!pendingQueue.empty())
        library.addQueueEntries(pendingQueue);

    return summary;
}

int BulkLibraryImporter::importSongListToQueue(SongLibrary& library,
                                               const juce::File& listFile,
                                               juce::String& outSummary)
{
    if (!listFile.existsAsFile())
    {
        outSummary = juce::String::fromUTF8("Archivo de lista no encontrado.");
        return 0;
    }

    const auto text = listFile.loadFileAsString();
    const auto ext = listFile.getFileExtension().toLowerCase();
    std::vector<SongQueueEntry> parsedItems;

    if (ext == ".json")
    {
        juce::var parsed;
        if (juce::JSON::parse(text, parsed).wasOk())
        {
            const juce::Array<juce::var>* arr = parsed.getArray();
            if (arr == nullptr)
                if (auto* obj = parsed.getDynamicObject())
                    arr = obj->getProperty("songs").getArray();

            if (arr != nullptr)
            {
                for (const auto& item : *arr)
                {
                    if (auto* o = item.getDynamicObject())
                    {
                        SongQueueEntry q;
                        q.artist = o->getProperty("artist").toString().trim();
                        q.title = o->getProperty("title").toString().trim();
                        q.sourceListName = listFile.getFileName();
                        if (q.title.isNotEmpty())
                            parsedItems.push_back(std::move(q));
                    }
                }
            }
        }
    }
    else if (ext == ".m3u" || ext == ".m3u8")
    {
        auto lines = juce::StringArray::fromLines(text);
        for (int i = 0; i < lines.size(); ++i)
        {
            const auto line = lines[i].trim();
            if (!line.startsWithIgnoreCase("#EXTINF:"))
                continue;
            const int comma = line.indexOfChar(',');
            if (comma < 0)
                continue;
            const auto display = line.substring(comma + 1).trim();
            if (display.isEmpty())
                continue;

            SongQueueEntry q;
            q.sourceListName = listFile.getFileName();
            int sep = display.indexOf(" - ");
            int sepLen = 3;
            if (sep < 0)
            {
                sep = display.indexOf(juce::String::fromUTF8(" – "));
                sepLen = juce::String::fromUTF8(" – ").length();
            }
            if (sep < 0)
            {
                sep = display.indexOf(juce::String::fromUTF8(" — "));
                sepLen = juce::String::fromUTF8(" — ").length();
            }

            if (sep > 0)
            {
                q.artist = display.substring(0, sep).trim();
                q.title = display.substring(sep + sepLen).trim();
            }
            else
            {
                q.title = display;
            }

            if (q.title.isNotEmpty())
            {
                const auto links = TabSearchProviders::buildAuthorizedExternalLinks(q.artist + " " + q.title);
                if (!links.empty())
                    q.externalUrl = links[0].url;
                parsedItems.push_back(std::move(q));
            }
        }
    }
    else
    {
        auto lines = juce::StringArray::fromLines(text);
        for (int i = 0; i < lines.size(); ++i)
        {
            const auto line = lines[i].trim();
            if (line.isEmpty() || line.startsWithChar('#'))
                continue;
            if (i == 0 && ext == ".csv" && line.toLowerCase().startsWith("artist,"))
                continue;

            SongQueueEntry q;
            q.sourceListName = listFile.getFileName();

            if (ext == ".csv" && line.containsChar(','))
            {
                const int comma = line.indexOfChar(',');
                q.artist = line.substring(0, comma).unquoted().trim();
                auto rest = line.substring(comma + 1);
                const int comma2 = rest.indexOfChar(',');
                q.title = (comma2 >= 0 ? rest.substring(0, comma2) : rest).unquoted().trim();
            }
            else if (line.contains(" - "))
            {
                const int sep = line.indexOf(" - ");
                q.artist = line.substring(0, sep).trim();
                q.title = line.substring(sep + 3).trim();
            }
            else
            {
                q.title = line;
            }

            if (q.title.isNotEmpty())
            {
                const auto links = TabSearchProviders::buildAuthorizedExternalLinks(q.artist + " " + q.title);
                if (!links.empty())
                    q.externalUrl = links[0].url;
                parsedItems.push_back(std::move(q));
            }
        }
    }

    if (parsedItems.empty())
    {
        outSummary = juce::String::fromUTF8("No se encontraron canciones válidas en la lista.");
        return 0;
    }

    library.addQueueEntries(parsedItems);
    const int matched = library.refreshQueueLocalMatches();
    outSummary = juce::String(parsedItems.size()) + juce::String::fromUTF8(" canción(es) añadidas a la cola (")
               + juce::String(matched) + juce::String::fromUTF8(" ya disponibles localmente).");
    return static_cast<int>(parsedItems.size());
}

} // namespace omnitube::omnitabs
