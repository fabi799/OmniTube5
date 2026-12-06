#include "amplitube/StandaloneLauncher.h"

#if JUCE_WINDOWS
 #include <windows.h>
 #include <tlhelp32.h>
#endif

namespace omnitube
{
bool StandaloneLauncher::isProcessRunningByExeName(const juce::String& exeFileName)
{
    if (exeFileName.isEmpty())
        return false;

#if JUCE_WINDOWS
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snapshot == INVALID_HANDLE_VALUE)
        return false;

    PROCESSENTRY32W entry {};
    entry.dwSize = sizeof(PROCESSENTRY32W);

    bool found = false;
    if (Process32FirstW(snapshot, &entry))
    {
        do
        {
            if (juce::String(entry.szExeFile).equalsIgnoreCase(exeFileName))
            {
                found = true;
                break;
            }
        } while (Process32NextW(snapshot, &entry));
    }

    CloseHandle(snapshot);
    return found;
#else
    return false;
#endif
}

bool StandaloneLauncher::launchStandalone(const juce::File& exePath, juce::String& outError)
{
    if (!exePath.existsAsFile())
    {
        outError = juce::String::fromUTF8("No se encontró el ejecutable de AmpliTube 5 Standalone en: ")
                 + exePath.getFullPathName();
        return false;
    }

    if (!exePath.startAsProcess())
    {
        outError = juce::String::fromUTF8("Windows no pudo iniciar: ") + exePath.getFullPathName();
        return false;
    }

    outError.clear();
    return true;
}

void StandaloneLauncher::revealDirectoryInExplorer(const juce::File& directory)
{
    if (directory.isDirectory())
        directory.revealToUser();
}
} // namespace omnitube
