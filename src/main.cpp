#include "OmniTubeVersion.h"
#include "amplitube/AmpliTubeLocator.h"
#include "audio/AudioEngine.h"
#include "core/AppPaths.h"
#include "core/AppSettings.h"
#include "core/RecoveryJournal.h"
#include "scenes/SceneManager.h"
#include "ui/MainWindow.h"

#include <juce_gui_basics/juce_gui_basics.h>
#include <memory>

namespace omnitube
{
class OmniTubeApplication final : public juce::JUCEApplication
{
public:
    const juce::String getApplicationName() override { return kAppName; }
    const juce::String getApplicationVersion() override { return kVersionString; }
    bool moreThanOneInstanceAllowed() override { return false; }

    void initialise(const juce::String&) override
    {
        appPaths = std::make_unique<AppPaths>();
        (void) appPaths->ensureUserDirectoriesExist();

        appSettings = std::make_unique<AppSettings>(*appPaths);
        const auto loadedSettings = appSettings->load();

        sceneManager = std::make_unique<SceneManager>(*appPaths);

        recoveryJournal = std::make_unique<RecoveryJournal>(*appPaths);
        const auto startupDecision = recoveryJournal->evaluateStartupState();
        (void) recoveryJournal->beginSession();

        const auto ampliTubeInfo = AmpliTubeLocator::detectDefaultInstallation(
            loadedSettings.customStandaloneDir.isNotEmpty() ? juce::File(loadedSettings.customStandaloneDir) : juce::File(),
            loadedSettings.customVst3Dir.isNotEmpty() ? juce::File(loadedSettings.customVst3Dir) : juce::File(),
            loadedSettings.customPresetsDir.isNotEmpty() ? juce::File(loadedSettings.customPresetsDir) : juce::File());

        audioEngine = std::make_unique<AudioEngine>(*appPaths);
        (void) audioEngine->initialiseDefaultDevice(loadedSettings.guitarInputChannelIndex);

        mainWindow = std::make_unique<ui::MainWindow>(
            getApplicationName(),
            *appPaths,
            *appSettings,
            *sceneManager,
            *audioEngine,
            *recoveryJournal,
            startupDecision,
            ampliTubeInfo);
    }

    void shutdown() override
    {
        // Strict lifecycle: destroy MainWindow (which closes PluginEditorWindow) BEFORE shutting down AudioEngine
        mainWindow.reset();

        if (audioEngine != nullptr)
        {
            audioEngine->shutdown();
            audioEngine.reset();
        }

        if (recoveryJournal != nullptr)
        {
            (void) recoveryJournal->endSessionCleanly();
            recoveryJournal.reset();
        }

        sceneManager.reset();
        appSettings.reset();
        appPaths.reset();
    }

    void systemRequestedQuit() override
    {
        quit();
    }

private:
    std::unique_ptr<AppPaths> appPaths;
    std::unique_ptr<AppSettings> appSettings;
    std::unique_ptr<SceneManager> sceneManager;
    std::unique_ptr<RecoveryJournal> recoveryJournal;
    std::unique_ptr<AudioEngine> audioEngine;
    std::unique_ptr<ui::MainWindow> mainWindow;
};
} // namespace omnitube

START_JUCE_APPLICATION(omnitube::OmniTubeApplication)
