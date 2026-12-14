#include "core/AppPaths.h"

#if JUCE_WINDOWS
 #include <windows.h>
 #include <shlobj.h>
#endif

namespace omnitube
{
namespace
{
#if JUCE_WINDOWS
juce::File resolveKnownFolder(REFKNOWNFOLDERID folderId)
{
    PWSTR rawPath = nullptr;
    const HRESULT hr = SHGetKnownFolderPath(folderId, KF_FLAG_DEFAULT, nullptr, &rawPath);
    if (SUCCEEDED(hr) && rawPath != nullptr)
    {
        juce::File resolved { juce::String(rawPath) };
        CoTaskMemFree(rawPath);
        return resolved;
    }

    if (rawPath != nullptr)
        CoTaskMemFree(rawPath);

    return {};
}
#endif
} // namespace

AppPaths::AppPaths(const juce::File& overrideBaseDir)
{
    if (overrideBaseDir != juce::File())
    {
        userDataRoot = overrideBaseDir;
    }
    else
    {
        const auto localAppData = getLocalAppDataDirectory();
        if (localAppData != juce::File())
            userDataRoot = localAppData.getChildFile("OmniTube5");
        else
            userDataRoot = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
                               .getChildFile("OmniTube5");
    }
}

juce::File AppPaths::getUserDataRoot() const { return userDataRoot; }
juce::File AppPaths::getConfigDir() const { return userDataRoot.getChildFile("config"); }
juce::File AppPaths::getScenesDir() const { return userDataRoot.getChildFile("scenes"); }
juce::File AppPaths::getJournalDir() const { return userDataRoot.getChildFile("journal"); }
juce::File AppPaths::getLogsDir() const { return userDataRoot.getChildFile("logs"); }
juce::File AppPaths::getBackupsDir() const { return userDataRoot.getChildFile("backups"); }
juce::File AppPaths::getPracticeDir() const { return userDataRoot.getChildFile("practice"); }
juce::File AppPaths::getRecordingsDir() const { return userDataRoot.getChildFile("recordings"); }
juce::File AppPaths::getUpdatesDir() const { return userDataRoot.getChildFile("updates"); }
juce::File AppPaths::getOmniTabsDir() const { return userDataRoot.getChildFile("omnitabs"); }
juce::File AppPaths::getDefaultAiRootDir() const { return userDataRoot.getChildFile("ai"); }

bool AppPaths::ensureUserDirectoriesExist() const
{
    const juce::File dirs[] {
        getUserDataRoot(),
        getConfigDir(),
        getScenesDir(),
        getJournalDir(),
        getLogsDir(),
        getBackupsDir(),
        getPracticeDir(),
        getRecordingsDir(),
        getUpdatesDir(),
        getOmniTabsDir()
    };

    for (const auto& dir : dirs)
    {
        if (!dir.isDirectory() && !dir.createDirectory())
            return false;
    }

    return true;
}

juce::File AppPaths::getDocumentsDirectory()
{
#if JUCE_WINDOWS
    const auto resolved = resolveKnownFolder(FOLDERID_Documents);
    if (resolved != juce::File())
        return resolved;
#endif
    return juce::File::getSpecialLocation(juce::File::userDocumentsDirectory);
}

juce::File AppPaths::getLocalAppDataDirectory()
{
#if JUCE_WINDOWS
    const auto resolved = resolveKnownFolder(FOLDERID_LocalAppData);
    if (resolved != juce::File())
        return resolved;
#endif
    return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory);
}

juce::File AppPaths::getDefaultAmpliTubePresetsDirectory()
{
    return getDocumentsDirectory()
        .getChildFile("IK Multimedia")
        .getChildFile("AmpliTube 5")
        .getChildFile("Presets");
}
} // namespace omnitube
