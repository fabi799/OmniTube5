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
                     ds::color::kBgMain,
                     DocumentWindow::allButtons),
      appSettings(settingsStore)
{
    setUsingNativeTitleBar(true);
    setIcon(createOmniTubeAppIconImage(64));
    setContentOwned(new MainComponent(paths, settingsStore, scenes, engine, journal, startup, ampliTubeInfo), true);
    setResizable(true, true);
    setResizeLimits(1024, 660, 3840, 2160);

    // Restore persisted window geometry safely clamped to active displays (§11.2)
    const auto cfg = appSettings.load();
    const int w = std::clamp(cfg.windowWidth, 1024, 3840);
    const int h = std::clamp(cfg.windowHeight, 660, 2160);

    bool restoredPos = false;
    if (cfg.windowX >= 0 && cfg.windowY >= 0)
    {
        const auto displayArea = juce::Desktop::getInstance().getDisplays().getTotalBounds(true);
        const juce::Rectangle<int> candidate(cfg.windowX, cfg.windowY, w, h);
        if (displayArea.intersects(candidate.reduced(40)))
        {
            setBounds(candidate);
            restoredPos = true;
        }
    }

    if (!restoredPos)
        centreWithSize(w, h);

    setVisible(true);
}

MainWindow::~MainWindow()
{
    saveWindowGeometry();
}

void MainWindow::saveWindowGeometry()
{
    if (isMinimised() || isFullScreen())
        return;

    auto cfg = appSettings.load();
    const auto b = getBounds();
    if (b.getWidth() >= 1024 && b.getHeight() >= 660)
    {
        cfg.windowWidth = b.getWidth();
        cfg.windowHeight = b.getHeight();
        cfg.windowX = b.getX();
        cfg.windowY = b.getY();
        (void) appSettings.save(cfg);
    }
}

void MainWindow::closeButtonPressed()
{
    saveWindowGeometry();
    juce::JUCEApplication::getInstance()->systemRequestedQuit();
}
} // namespace omnitube::ui
