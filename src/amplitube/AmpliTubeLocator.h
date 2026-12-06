#pragma once

#include <juce_core/juce_core.h>
#include <vector>

namespace omnitube
{
struct AmpliTubeInstallationInfo
{
    bool standaloneFound = false;
    juce::File standaloneExecutable;

    bool vst3Found = false;
    juce::File vst3BundlePath;

    bool presetsDirectoryFound = false;
    juce::File presetsDirectory;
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

// Strictly READ-ONLY discovery for AmpliTube 5 standalone, VST3 bundle, and personal presets.
// Never modifies, renames, deletes, or hydrates files in IK Multimedia directories (PROJECT_SPEC.md §9.2).
class AmpliTubeLocator
{
public:
    [[nodiscard]] static AmpliTubeInstallationInfo detectDefaultInstallation(
        const juce::File& customInstallDir = {},
        const juce::File& customVst3Dir = {},
        const juce::File& customPresetsDir = {});

    [[nodiscard]] static std::vector<PresetFileEntry> scanPresetsReadOnly(
        const juce::File& presetsRootDir);
};
} // namespace omnitube
