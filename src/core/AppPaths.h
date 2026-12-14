#pragma once

#include <juce_core/juce_core.h>

namespace omnitube
{
class AppPaths
{
public:
    // Optional overrideBaseDir allows isolated unit tests without touching %LOCALAPPDATA%
    explicit AppPaths(const juce::File& overrideBaseDir = {});

    [[nodiscard]] juce::File getUserDataRoot() const;
    [[nodiscard]] juce::File getConfigDir() const;
    [[nodiscard]] juce::File getScenesDir() const;
    [[nodiscard]] juce::File getJournalDir() const;
    [[nodiscard]] juce::File getLogsDir() const;
    [[nodiscard]] juce::File getBackupsDir() const;
    [[nodiscard]] juce::File getPracticeDir() const;
    [[nodiscard]] juce::File getRecordingsDir() const;
    [[nodiscard]] juce::File getUpdatesDir() const;
    [[nodiscard]] juce::File getOmniTabsDir() const;
    [[nodiscard]] juce::File getDefaultAiRootDir() const;

    // Ensures OmniTube5's own user data directories exist (never touches AmpliTube folders)
    [[nodiscard]] bool ensureUserDirectoriesExist() const;

    // Official Windows Known Folder lookup (FOLDERID_Documents), handles OneDrive redirection & Unicode
    [[nodiscard]] static juce::File getDocumentsDirectory();
    [[nodiscard]] static juce::File getLocalAppDataDirectory();
    [[nodiscard]] static juce::File getDefaultAmpliTubePresetsDirectory();

private:
    juce::File userDataRoot;
};
} // namespace omnitube
