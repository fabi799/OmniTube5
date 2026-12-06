#pragma once

#include <juce_core/juce_core.h>

namespace omnitube
{
struct PresetBackupReport
{
    juce::File backupDirectory;
    juce::File manifestFile;
    int copiedFileCount = 0;
    int skippedCloudCount = 0;
    int failedFileCount = 0;
};

// Strictly READ-ONLY backup utility for the user's AmpliTube 5 presets library (PROJECT_SPEC.md §9.2).
// Never modifies, renames, moves, deletes, or hydrates files inside the source presets folder.
class PresetBackup
{
public:
    [[nodiscard]] static bool createBackup(const juce::File& sourcePresetsDir,
                                           const juce::File& backupsBaseDir,
                                           PresetBackupReport& outReport,
                                           juce::String& outError);
};
} // namespace omnitube
