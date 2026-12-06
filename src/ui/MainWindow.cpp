#include "ui/MainWindow.h"

namespace omnitube::ui
{
MainWindow::MainWindow(const juce::String& name,
                       const AppPaths& paths,
                       AppSettings& settingsStore,
                       SceneManager& scenes,
                       AudioEngine& engine,
                       RecoveryJournal& journal,
                       const StartupDecision& startup,
                       const AmpliTubeInstallationInfo& ampliTubeInfo)
    : DocumentWindow(name,
                     colors::kBackground,
                     DocumentWindow::allButtons)
{
    setUsingNativeTitleBar(true);
    setContentOwned(new MainComponent(paths, settingsStore, scenes, engine, journal, startup, ampliTubeInfo), true);
    setResizable(true, true);
    setResizeLimits(880, 620, 3840, 2160);
    centreWithSize(getWidth(), getHeight());
    setVisible(true);
}

void MainWindow::closeButtonPressed()
{
    juce::JUCEApplication::getInstance()->systemRequestedQuit();
}
} // namespace omnitube::ui
