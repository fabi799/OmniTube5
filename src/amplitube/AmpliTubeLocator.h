#pragma once

#include <juce_core/juce_core.h>
#include <vector>

namespace omnitube
{
enum class RigEngineKind
{
    ampliTube5 = 0,
    tonex = 1
};

struct AmpliTubeInstallationInfo
{
    bool standaloneFound = false;
    juce::File standaloneExecutable;

    bool vst3Found = false;
    juce::File vst3BundlePath;

    bool presetsDirectoryFound = false;
    juce::File presetsDirectory;

    // Optional TONEX (v1 / v2) read-only discovery
    bool tonexStandaloneFound = false;
    juce::File tonexStandaloneExecutable;

    bool tonexVst3Found = false;
    juce::File tonexVst3BundlePath;

    [[nodiscard]] bool isVst3Found(RigEngineKind kind) const noexcept
    {
        return kind == RigEngineKind::tonex ? tonexVst3Found : vst3Found;
    }

    [[nodiscard]] juce::File getVst3Bundle(RigEngineKind kind) const
    {
        return kind == RigEngineKind::tonex ? tonexVst3BundlePath : vst3BundlePath;
    }

    [[nodiscard]] bool isStandaloneFound(RigEngineKind kind) const noexcept
    {
        return kind == RigEngineKind::tonex ? tonexStandaloneFound : standaloneFound;
    }

    [[nodiscard]] juce::File getStandaloneExe(RigEngineKind kind) const
    {
        return kind == RigEngineKind::tonex ? tonexStandaloneExecutable : standaloneExecutable;
    }

    [[nodiscard]] bool anyVst3Found() const noexcept
    {
        return vst3Found || tonexVst3Found;
    }
};

struct PresetFileEntry
{
    juce::String displayName;
    juce::String relativeFolder;
    juce::File fullPath;
    juce::String extension;
    juce::int64 sizeBytes = 0;
    juce::Time lastModified;
    bool isCloudPlaceholder = false; // OneDrive Files On-Demand (not locally hydrated)
};

// Strictly READ-ONLY discovery for AmpliTube 5 / TONEX standalone, VST3 bundles, and personal presets.
// Never modifies, renames, deletes, or hydrates files in IK Multimedia directories (PROJECT_SPEC.md §9.2).
class AmpliTubeLocator
{
public:
    [[nodiscard]] static RigEngineKind inferEngineFromPluginId(const juce::String& pluginId) noexcept;
    [[nodiscard]] static juce::String engineDisplayName(RigEngineKind kind);
    [[nodiscard]] static juce::String engineKey(RigEngineKind kind);
    [[nodiscard]] static RigEngineKind engineFromKey(const juce::String& key) noexcept;

    [[nodiscard]] static AmpliTubeInstallationInfo detectDefaultInstallation(
        const juce::File& customInstallDir = {},
        const juce::File& customVst3Dir = {},
        const juce::File& customPresetsDir = {});

    [[nodiscard]] static std::vector<PresetFileEntry> scanPresetsReadOnly(
        const juce::File& presetsRootDir);
};
} // namespace omnitube
