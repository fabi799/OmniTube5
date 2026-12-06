#include "ui/MainWindow.h"

namespace omnitube::ui
{
MainWindow::MainWindow(const juce::String& name,
                       AudioEngine& engine,
                       RecoveryJournal& journal,
                       const StartupDecision& startup,
                       const AmpliTubeInstallationInfo& ampliTubeInfo)
    : DocumentWindow(name,
                     colors::kBackground,
                     DocumentWindow::allButtons)
{
    setUsingNativeTitleBar(true);
    setContentOwned(new MainComponent(engine, journal, startup, ampliTubeInfo), true);
    setResizable(true, true);
    setResizeLimits(820, 560, 3840, 2160);
    centreWithSize(getWidth(), getHeight());
    setVisible(true);
}

void MainWindow::closeButtonPressed()
{
    juce::JUCEApplication::getInstance()->systemRequestedQuit();
}
} // namespace omnitube::ui
