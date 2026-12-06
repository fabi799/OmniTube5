#include "amplitube/AmpliTubeLocator.h"
#include "core/AppPaths.h"

#if JUCE_WINDOWS
 #include <windows.h>
#endif

namespace omnitube
{
namespace
{
bool isWindowsCloudPlaceholder(const juce::File& file)
{
#if JUCE_WINDOWS
    const DWORD attrs = GetFileAttributesW(file.getFullPathName().toWideCharPointer());
    if (attrs == INVALID_FILE_ATTRIBUTES)
        return false;

    constexpr DWORD kRecallOnDataAccess = 0x00400000; // FILE_ATTRIBUTE_RECALL_ON_DATA_ACCESS
    constexpr DWORD kRecallOnOpen = 0x00040000;       // FILE_ATTRIBUTE_RECALL_ON_OPEN
    return (attrs & (FILE_ATTRIBUTE_OFFLINE | kRecallOnDataAccess | kRecallOnOpen)) != 0;
#else
    juce::ignoreUnused(file);
    return false;
#endif
}

juce::File findStandaloneExeInDir(const juce::File& dir)
{
    if (!dir.isDirectory())
        return {};

    // Prefer exact known name, but fall back to any *AmpliTube*.exe without assuming exact filename (§8.1)
    const auto exact = dir.getChildFile("AmpliTube 5.exe");
    if (exact.existsAsFile())
        return exact;

    for (const auto& entry : juce::RangedDirectoryIterator(dir, false, "*.exe", juce::File::findFiles))
    {
        const auto candidate = entry.getFile();
        if (candidate.getFileName().containsIgnoreCase("AmpliTube")
            && !candidate.getFileName().containsIgnoreCase("unins"))
        {
            return candidate;
        }
    }

    return {};
}

juce::File findAmpliTubeVst3InDir(const juce::File& dir)
{
    if (!dir.isDirectory())
        return {};

    const auto exact = dir.getChildFile("AmpliTube 5.vst3");
    if (exact.exists())
        return exact;

    for (const auto& entry : juce::RangedDirectoryIterator(
             dir, true, "*.vst3", juce::File::findFilesAndDirectories))
    {
        const auto candidate = entry.getFile();
        if (candidate.getFileName().containsIgnoreCase("AmpliTube"))
            return candidate;
    }

    return {};
}
} // namespace

AmpliTubeInstallationInfo AmpliTubeLocator::detectDefaultInstallation(
    const juce::File& customInstallDir,
    const juce::File& customVst3Dir,
    const juce::File& customPresetsDir)
{
    AmpliTubeInstallationInfo info;

    // 1. Standalone executable
    const juce::File defaultInstallDir("C:\\Program Files\\IK Multimedia\\AmpliTube 5");
    if (customInstallDir != juce::File())
        info.standaloneExecutable = findStandaloneExeInDir(customInstallDir);
    if (!info.standaloneExecutable.existsAsFile())
        info.standaloneExecutable = findStandaloneExeInDir(defaultInstallDir);
    info.standaloneFound = info.standaloneExecutable.existsAsFile();

    // 2. VST3 bundle
    const juce::File defaultVst3Dir("C:\\Program Files\\Common Files\\VST3");
    if (customVst3Dir != juce::File())
        info.vst3BundlePath = findAmpliTubeVst3InDir(customVst3Dir);
    if (!info.vst3BundlePath.exists())
        info.vst3BundlePath = findAmpliTubeVst3InDir(defaultVst3Dir);
    info.vst3Found = info.vst3BundlePath.exists();

    // 3. Personal presets directory (read-only)
    const auto presetsDir = (customPresetsDir != juce::File())
                                ? customPresetsDir
                                : AppPaths::getDefaultAmpliTubePresetsDirectory();
    if (presetsDir.isDirectory())
    {
        info.presetsDirectory = presetsDir;
        info.presetsDirectoryFound = true;
    }

    return info;
}

std::vector<PresetFileEntry> AmpliTubeLocator::scanPresetsReadOnly(const juce::File& presetsRootDir)
{
    std::vector<PresetFileEntry> results;
    if (!presetsRootDir.isDirectory())
        return results;

    for (const auto& item : juce::RangedDirectoryIterator(presetsRootDir, true, "*", juce::File::findFiles))
    {
        const auto file = item.getFile();
        PresetFileEntry entry;
        entry.fullPath = file;
        entry.displayName = file.getFileNameWithoutExtension();
        entry.extension = file.getFileExtension();
        entry.sizeBytes = file.getSize();
        entry.lastModified = file.getLastModificationTime();
        entry.isCloudPlaceholder = isWindowsCloudPlaceholder(file);

        const auto parent = file.getParentDirectory();
        if (parent == presetsRootDir)
            entry.relativeFolder = "";
        else
            entry.relativeFolder = parent.getRelativePathFrom(presetsRootDir);

        results.push_back(std::move(entry));
    }

    return results;
}
} // namespace omnitube
