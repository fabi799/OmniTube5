#pragma once

#include <juce_core/juce_core.h>

namespace omnitube
{
// Safe Standalone AmpliTube 5 handoff helpers (PROJECT_SPEC.md §8.1).
// Strictly read-only process detection; NEVER force-closes AmpliTube or invents CLI flags.
class StandaloneLauncher
{
public:
    [[nodiscard]] static bool isProcessRunningByExeName(const juce::String& exeFileName);
    [[nodiscard]] static bool launchStandalone(const juce::File& exePath, juce::String& outError);
    static void revealDirectoryInExplorer(const juce::File& directory);
};
} // namespace omnitube
