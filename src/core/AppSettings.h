#pragma once

#include "core/AppPaths.h"

#include <juce_core/juce_core.h>

namespace omnitube
{
struct AppSettingsData
{
    int schemaVersion = 2;
    juce::String customStandaloneDir;
    juce::String customVst3Dir;
    juce::String customPresetsDir;
    juce::String lastUsedSceneId;
    bool autoLoadLastSceneOnStartup = false;
    int guitarInputChannelIndex = 0;
    juce::String defaultGuitarName { "Squier Affinity Stratocaster HSS" };

    // Schema v2 additions (Phase 9 — OMNI-090 & Redesign UI-030)
    bool lowPowerVisualMode = false;
    bool compactMode = false;
    juce::String updateChannel { "stable" };
    bool checkUpdatesOnStartup = false;
    bool installUpdatesOnExit = true;
    juce::String customUpdateManifestUrl;

    // UI layout persistence (§11.2 — safely clamped on load)
    int lastActiveModule = 0; // 0 = Rig (fast play-ready default)
    int windowWidth = 1360;
    int windowHeight = 820;
    int windowX = -1;
    int windowY = -1;
    bool inspectorVisible = true;
    bool sidebarCollapsed = false;

    // Active Rig VST3 engine preference ("amplitube5" | "tonex")
    juce::String preferredRigEngine { "amplitube5" };
};

// Versioned atomic user settings stored in %LOCALAPPDATA%\OmniTube5\config\settings.json
class AppSettings
{
public:
    explicit AppSettings(const AppPaths& paths);

    [[nodiscard]] AppSettingsData load() const;
    [[nodiscard]] bool save(const AppSettingsData& data) const;
    [[nodiscard]] juce::File getSettingsFile() const;

private:
    AppPaths appPaths;
};
} // namespace omnitube
