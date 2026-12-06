#pragma once

#include "core/AppPaths.h"

#include <juce_core/juce_core.h>
#include <vector>

namespace omnitube
{
struct SceneRecord
{
    int schemaVersion = 1;
    juce::String sceneId;
    juce::String name;
    juce::String category { "Personalizados" };

    juce::String pluginId;
    juce::String pluginManufacturer;
    juce::String pluginVersion;
    juce::String originalPresetHint;

    juce::String tuning { "E Standard" };
    juce::String guitarName { "Squier Affinity Stratocaster HSS" };
    float inputGainLinear = 1.0f;
    float outputGainLinear = 0.25f;
    double bpm = 120.0;

    bool favorite = false;
    juce::StringArray tags;
    juce::String notes;

    juce::String sha256Hex;
    juce::String createdUtc;
    juce::String updatedUtc;
    juce::String lastUsedUtc;
};

// Manages OmniTube 5 scenes in %LOCALAPPDATA%\OmniTube5\scenes\ (PROJECT_SPEC.md §9.5, §9.6).
// Stores opaque VST3 state bytes separately with SHA-256 verification and atomic writes.
// Never modifies original AmpliTube 5 preset files.
class SceneManager
{
public:
    explicit SceneManager(const AppPaths& paths);

    [[nodiscard]] static juce::StringArray getStandardCategories();
    [[nodiscard]] static juce::String generateSceneId();
    [[nodiscard]] static bool isPluginVersionMismatch(const SceneRecord& record,
                                                      const juce::String& activePluginVersion);

    [[nodiscard]] bool saveScene(SceneRecord& inOutRecord,
                                 const juce::MemoryBlock& opaqueState,
                                 juce::String& outError);

    [[nodiscard]] bool loadScene(const juce::String& sceneId,
                                 SceneRecord& outRecord,
                                 juce::MemoryBlock& outOpaqueState,
                                 juce::String& outError) const;

    [[nodiscard]] std::vector<SceneRecord> listScenes() const;

    [[nodiscard]] std::vector<SceneRecord> filterScenes(const std::vector<SceneRecord>& allScenes,
                                                        const juce::String& searchText,
                                                        const juce::String& categoryFilter,
                                                        bool favoritesOnly) const;

    [[nodiscard]] bool toggleFavorite(const juce::String& sceneId, juce::String& outError);
    [[nodiscard]] bool touchLastUsed(const juce::String& sceneId);

    [[nodiscard]] bool duplicateScene(const juce::String& sourceSceneId,
                                      const juce::String& newName,
                                      juce::String& outNewSceneId,
                                      juce::String& outError);

    [[nodiscard]] bool deleteScene(const juce::String& sceneId, juce::String& outError);

    [[nodiscard]] bool exportSceneBundle(const juce::String& sceneId,
                                         const juce::File& targetBundleFile,
                                         juce::String& outError) const;

    [[nodiscard]] bool importSceneBundle(const juce::File& sourceBundleFile,
                                         juce::String& outImportedSceneId,
                                         juce::String& outError);

private:
    [[nodiscard]] juce::File getMetaFile(const juce::String& sceneId) const;
    [[nodiscard]] juce::File getStateFile(const juce::String& sceneId) const;
    [[nodiscard]] static juce::var recordToVar(const SceneRecord& record);
    [[nodiscard]] static bool varToRecord(const juce::var& v, SceneRecord& outRecord);

    AppPaths appPaths;
};
} // namespace omnitube
