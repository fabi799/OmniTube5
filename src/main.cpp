#include "OmniTubeVersion.h"
#include "amplitube/AmpliTubeLocator.h"
#include "audio/AudioEngine.h"
#include "core/AppPaths.h"
#include "core/RecoveryJournal.h"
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
        appPaths->ensureUserDirectoriesExist();

        recoveryJournal = std::make_unique<RecoveryJournal>(*appPaths);
        const auto startupDecision = recoveryJournal->evaluateStartupState();
        recoveryJournal->beginSession();

        const auto ampliTubeInfo = AmpliTubeLocator::detectDefaultInstallation();

        audioEngine = std::make_unique<AudioEngine>();
        audioEngine->initialiseDefaultDevice();

        mainWindow = std::make_unique<ui::MainWindow>(
            getApplicationName(),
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
            recoveryJournal->endSessionCleanly();
            recoveryJournal.reset();
        }

        appPaths.reset();
    }

    void systemRequestedQuit() override
    {
        quit();
    }

private:
    std::unique_ptr<AppPaths> appPaths;
    std::unique_ptr<RecoveryJournal> recoveryJournal;
    std::unique_ptr<AudioEngine> audioEngine;
    std::unique_ptr<ui::MainWindow> mainWindow;
};
} // namespace omnitube

START_JUCE_APPLICATION(omnitube::OmniTubeApplication)
