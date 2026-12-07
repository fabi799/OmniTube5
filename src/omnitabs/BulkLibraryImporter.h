#pragma once

#include "omnitabs/SongLibrary.h"

#include <atomic>
#include <cstdint>
#include <functional>
#include <vector>

namespace omnitube::omnitabs
{

enum class BulkImportMode
{
    copyToManagedLibrary = 0,
    indexInPlace
};

struct BulkImportSummary
{
    int scannedFiles = 0;
    int importedCount = 0;
    int duplicatesSkipped = 0;
    int unchangedSkipped = 0;
    int unsupportedSkipped = 0;
    int errorCount = 0;
    bool cancelled = false;
    double elapsedMs = 0.0;
    juce::StringArray sampleErrors;
};

struct BulkImportProgress
{
    int scanned = 0;
    int imported = 0;
    int duplicates = 0;
    int errors = 0;
    juce::String currentFileName;
};

class BulkLibraryImporter
{
public:
    static constexpr int kMaxZipEntries = 2000;
    static constexpr int64_t kMaxZipTotalUncompressedBytes = 256LL * 1024LL * 1024LL; // 256 MB
    static constexpr double kMaxZipCompressionRatio = 100.0;
    static constexpr int kMaxDirectoryDepth = 16;

    // Import explicit list of files (multi-selection or drag & drop)
    static BulkImportSummary importFiles(SongLibrary& library,
                                         const juce::Array<juce::File>& files,
                                         BulkImportMode mode,
                                         const std::atomic<bool>* cancelFlag = nullptr,
                                         std::function<void(const BulkImportProgress&)> onProgress = nullptr);

    // Recursive folder import with symlink/junction loop protection, incremental skip, and cancel support
    static BulkImportSummary importDirectory(SongLibrary& library,
                                             const juce::File& rootDir,
                                             BulkImportMode mode,
                                             const std::atomic<bool>* cancelFlag = nullptr,
                                             std::function<void(const BulkImportProgress&)> onProgress = nullptr);

    // Safe bulk ZIP collection import (Zip Slip, ratio, size, executable guards; streaming per entry)
    static BulkImportSummary importZipCollection(SongLibrary& library,
                                                 const juce::File& zipFile,
                                                 const std::atomic<bool>* cancelFlag = nullptr,
                                                 std::function<void(const BulkImportProgress&)> onProgress = nullptr);

    // Manifest JSON & CSV export/import (schema v1, safe relative path resolution, zero credentials)
    static bool exportManifestJson(const SongLibrary& library, const juce::File& destFile);
    static bool exportManifestCsv(const SongLibrary& library, const juce::File& destFile);
    static BulkImportSummary importManifestJson(SongLibrary& library, const juce::File& manifestFile);

    // Playlist / Song list queue import (TXT "Artist - Title", CSV, or JSON)
    static int importSongListToQueue(SongLibrary& library,
                                     const juce::File& listFile,
                                     juce::String& outSummary);

private:
    static bool isReparsePointOrSymlink(const juce::File& dir);
    static bool isSafeZipEntryName(const juce::String& entryName);
    static bool isDisallowedExecutableExtension(const juce::String& ext);
};

} // namespace omnitube::omnitabs
