#pragma once

#include "ui/MainComponent.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace omnitube::ui
{
class MainWindow final : public juce::DocumentWindow
{
public:
    MainWindow(const juce::String& name,
               const AppPaths& paths,
               AppSettings& settingsStore,
               SceneManager& scenes,
               AudioEngine& engine,
               RecoveryJournal& journal,
               const StartupDecision& startup,
               const AmpliTubeInstallationInfo& ampliTubeInfo);
    ~MainWindow() override;

    void closeButtonPressed() override;

private:
    void saveWindowGeometry();

    AppSettings& appSettings;
};
} // namespace omnitube::ui
