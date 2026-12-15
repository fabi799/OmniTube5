#include "OmniTubeVersion.h"
#include "amplitube/AmpliTubeLocator.h"
#include "audio/AudioEngine.h"
#include "core/AppPaths.h"
#include "core/AppSettings.h"
#include "core/RecoveryJournal.h"
#include "scenes/SceneManager.h"
#include "ui/MainWindow.h"
#include "updater/UpdateManager.h"

#include <juce_gui_basics/juce_gui_basics.h>
#include <memory>

#if JUCE_WINDOWS
 #ifndef WIN32_LEAN_AND_MEAN
  #define WIN32_LEAN_AND_MEAN
 #endif
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #include <windows.h>
#endif

namespace omnitube
{
class OmniTubeApplication final : public juce::JUCEApplication
{
public:
    const juce::String getApplicationName() override { return kAppName; }
    const juce::String getApplicationVersion() override { return kVersionString; }
    bool moreThanOneInstanceAllowed() override { return false; }

    void initialise(const juce::String& commandLine) override
    {
        // Automated sanitized screenshot capture mode (REDESIGN_SPEC.md §16)
        juce::StringArray tokens;
        tokens.addTokens(commandLine, true);
        juce::File captureOutDir;
        int captureW = 1920;
        int captureH = 1080;
        for (int i = 0; i < tokens.size(); ++i)
        {
            const auto t = tokens[i].unquoted();
            if (t == "--capture-ui" && i + 1 < tokens.size())
                captureOutDir = juce::File::getCurrentWorkingDirectory().getChildFile(tokens[++i].unquoted());
            else if (t == "--width" && i + 1 < tokens.size())
                captureW = std::clamp(tokens[++i].unquoted().getIntValue(), 880, 3840);
            else if (t == "--height" && i + 1 < tokens.size())
                captureH = std::clamp(tokens[++i].unquoted().getIntValue(), 620, 2160);
        }

        if (captureOutDir != juce::File())
        {
            // Use public non-user path so zero personal usernames ever appear in sanitized screenshots (§16)
            const juce::File sandboxRoot("C:\\Users\\Public\\OmniTube5_Demo");
            (void) sandboxRoot.deleteRecursively();
            (void) sandboxRoot.createDirectory();

            appPaths = std::make_unique<AppPaths>(sandboxRoot);
            (void) appPaths->ensureUserDirectoriesExist();
            appSettings = std::make_unique<AppSettings>(*appPaths);
            sceneManager = std::make_unique<SceneManager>(*appPaths);
            recoveryJournal = std::make_unique<RecoveryJournal>(*appPaths);
            audioEngine = std::make_unique<AudioEngine>(*appPaths);

            // Sanitized demo installation info: never leaks personal username or private presets
            AmpliTubeInstallationInfo demoInfo;
            demoInfo.standaloneFound = true;
            demoInfo.standaloneExecutable = juce::File("C:\\Program Files\\IK Multimedia\\AmpliTube 5\\AmpliTube 5.exe");
            demoInfo.vst3Found = true;
            demoInfo.vst3BundlePath = juce::File("C:\\Program Files\\Common Files\\VST3\\AmpliTube 5.vst3");
            demoInfo.tonexStandaloneFound = true;
            demoInfo.tonexStandaloneExecutable = juce::File("C:\\Program Files\\IK Multimedia\\TONEX\\TONEX.exe");
            demoInfo.tonexVst3Found = true;
            demoInfo.tonexVst3BundlePath = juce::File("C:\\Program Files\\Common Files\\VST3\\TONEX.vst3");
            demoInfo.presetsDirectoryFound = false;

            StartupDecision cleanStartup;
            ui::MainComponent comp(*appPaths, *appSettings, *sceneManager, *audioEngine, *recoveryJournal, cleanStartup, demoInfo);
            comp.captureAllModulesToDirectory(captureOutDir, captureW, captureH);
            (void) sandboxRoot.deleteRecursively();
            quit();
            return;
        }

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

        // Safe install-on-exit handoff ONLY AFTER audio device & VST3 plugin are cleanly released (§27.8)
        if (appPaths != nullptr && appSettings != nullptr)
        {
            const auto settings = appSettings->load();
            updater::UpdateManager updater(*appPaths);
            updater::UpdateManifest pendingManifest;
            juce::File stagedZip;
            if (settings.installUpdatesOnExit && updater.hasPendingStagedUpdate(&pendingManifest, &stagedZip))
            {
                const auto installDir = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory();
                const auto installScript = installDir.getChildFile("install.ps1");
                if (installScript.existsAsFile())
                {
                    (void) updater.clearPendingStagedUpdate();
                    juce::StringArray cmd;
                    cmd.add("powershell.exe");
                    cmd.add("-ExecutionPolicy");
                    cmd.add("Bypass");
                    cmd.add("-WindowStyle");
                    cmd.add("Hidden");
                    cmd.add("-File");
                    cmd.add(installScript.getFullPathName());
                    cmd.add("-PackageZip");
                    cmd.add(stagedZip.getFullPathName());
                    cmd.add("-InstallDir");
                    cmd.add(installDir.getFullPathName());
#if JUCE_WINDOWS
                    cmd.add("-WaitPid");
                    cmd.add(juce::String(static_cast<int>(GetCurrentProcessId())));
#endif
                    juce::ChildProcess handoff;
                    (void) handoff.start(cmd);
                }
            }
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
