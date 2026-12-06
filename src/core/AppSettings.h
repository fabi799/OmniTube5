#pragma once

#include "core/AppPaths.h"

#include <juce_core/juce_core.h>

namespace omnitube
{
struct AppSettingsData
{
    int schemaVersion = 1;
    juce::String customStandaloneDir;
    juce::String customVst3Dir;
    juce::String customPresetsDir;
    juce::String lastUsedSceneId;
    bool autoLoadLastSceneOnStartup = false;
    int guitarInputChannelIndex = 0;
    juce::String defaultGuitarName { "Squier Affinity Stratocaster HSS" };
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
