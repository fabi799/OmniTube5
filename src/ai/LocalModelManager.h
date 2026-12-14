#pragma once

#include "core/AppPaths.h"

#include <juce_core/juce_core.h>
#include <cstdint>
#include <optional>
#include <vector>

namespace omnitube::ai
{

struct StorageHealthReport
{
    juce::File rootDir;
    bool driveAvailable = false;
    bool exists = false;
    bool writable = false;
    int64_t freeBytes = 0;
    int64_t totalBytes = 0;
    bool meetsRequiredSpace = true;
    juce::String errorMessage;
};

struct LocalModelDescriptor
{
    juce::String id;
    juce::String displayName;
    juce::String taskType; // e.g. "stem_separation"
    juce::String revision;
    juce::String license;
    juce::String originUrl;
    juce::String expectedSha256;
    int approxSizeMb = 0;
    juce::StringArray supportedStems;
    bool experimental = false;
    bool requiresGpu = false;

    // Local runtime state (populated from manifest & disk scan)
    bool installed = false;
    juce::String verifiedSha256;
    juce::File localFile;
    int64_t installedBytes = 0;
    juce::String statusMessage;
};

// Portable local-first AI model & storage manager (00_LOCAL_FIRST.md).
// Never downloads multi-GB weights automatically; strictly read-only on user source files.
class LocalModelManager
{
public:
    static constexpr int kManifestSchemaVersion = 1;
    static constexpr int64_t kMaxModelFileBytes = 4LL * 1024LL * 1024LL * 1024LL; // 4 GB ceiling per model file

    explicit LocalModelManager(const AppPaths& paths, const juce::File& customAiRootDir = {});

    void setCustomAiRootDir(const juce::File& customDir);
    [[nodiscard]] juce::File getAiRootDir() const;
    [[nodiscard]] juce::File getModelsDir() const;
    [[nodiscard]] juce::File getCacheDir() const;
    [[nodiscard]] juce::File getJobsDir() const;
    [[nodiscard]] juce::File getVenvDir() const;
    [[nodiscard]] juce::File getManifestFile() const;

    [[nodiscard]] static StorageHealthReport checkStorageHealth(const juce::File& rootDir,
                                                                int64_t requiredFreeBytes = 0);
    [[nodiscard]] StorageHealthReport checkCurrentStorageHealth(int64_t requiredFreeBytes = 0) const;

    void refreshCatalog();
    [[nodiscard]] const std::vector<LocalModelDescriptor>& getCatalog() const noexcept { return catalog; }
    [[nodiscard]] std::optional<LocalModelDescriptor> findModelById(const juce::String& modelId) const;

    // Strictly read-only on sourceFile. Copies atomically via .part, verifies SHA-256, rejects corrupt files.
    [[nodiscard]] bool importLocalModelFile(const juce::String& modelId,
                                            const juce::File& sourceFile,
                                            const juce::String& expectedSha256Hex,
                                            juce::String& outError);

    [[nodiscard]] bool verifyInstalledModel(const juce::String& modelId, juce::String& outError);
    [[nodiscard]] bool removeInstalledModel(const juce::String& modelId, juce::String& outError);

    // Removes stale .part / .tmp_* staging artifacts left by interrupted downloads or jobs.
    int cleanupIncompleteDownloads();
    bool clearCache(int64_t& outFreedBytes);

    // Deterministic content-addressed cache key: mediaHash + model + revision + options + algoVersion.
    [[nodiscard]] static juce::String computeCacheKey(const juce::String& mediaSha256Hex,
                                                      const juce::String& modelId,
                                                      const juce::String& modelRevision,
                                                      const juce::String& optionsCanonicalJson,
                                                      const juce::String& algoVersion);

    [[nodiscard]] static juce::String computeFileSha256Hex(const juce::File& file, juce::String& outError);

private:
    void seedDefaultCatalog();
    void loadManifestOverlay();
    bool saveManifest() const;

    AppPaths appPaths;
    juce::File customRootDir;
    std::vector<LocalModelDescriptor> catalog;
};

} // namespace omnitube::ai
