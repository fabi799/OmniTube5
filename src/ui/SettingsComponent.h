#pragma once

#include "ai/LocalComputeService.h"
#include "ai/LocalModelManager.h"
#include "amplitube/AmpliTubeLocator.h"
#include "audio/AudioEngine.h"
#include "core/AppPaths.h"
#include "core/AppSettings.h"
#include "ui/OmniLookAndFeel.h"
#include "updater/UpdateManager.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <atomic>
#include <functional>
#include <memory>
#include <thread>

namespace omnitube::ui
{
// Tab "Ajustes" — 2 sub-tabs:
//   1) General y Diagnóstico (guitar input isolation, audio device, profile, safe boot, diagnostics)
//   2) Actualizaciones y Rendimiento (low-power/compact modes, shortcuts, CNG ECDSA/SHA-256 updater, rollback) (§19, §27.11)
class SettingsComponent final : public juce::Component
{
public:
    SettingsComponent(const AppPaths& paths,
                      const AmpliTubeInstallationInfo& ampliTubeInfo);
    ~SettingsComponent() override;

    void syncFromState(const AppSettingsData& settings,
                       const juce::StringArray& inputChannelNames,
                       int selectedInputChannel,
                       const AudioTelemetrySnapshot& telemetry);

    void paint(juce::Graphics& g) override;
    void resized() override;

    std::function<void(int)> onGuitarInputChannelSelected;
    std::function<void()> onOpenAudioSettingsRequested;
    std::function<void(const juce::String&)> onGuitarNameChanged;
    std::function<void(bool)> onAutoRestoreChanged;

    // Phase 9 callbacks
    std::function<void(bool)> onLowPowerVisualModeChanged;
    std::function<void(bool)> onCompactModeChanged;
    std::function<void(const juce::String& channel, bool checkOnStartup, bool installOnExit, const juce::String& manifestUrl)> onUpdateSettingsChanged;
    std::function<updater::UpdateSafetyGuard::ActivitySnapshot()> onQueryUpdateActivity;
    std::function<void()> onRequestRestartForUpdate;

    // Local-First AI settings callback (00_LOCAL_FIRST.md)
    std::function<void(const juce::String& customAiStorageDir, int devicePref, int maxCpuThreads)> onAiSettingsChanged;

private:
    void layoutGeneralTab();
    void layoutUpdatesTab();
    void layoutAiTab();
    void refreshAiStatusAndModels();
    void emitAiSettings();
    void rebuildDiagnosticsText(const AudioTelemetrySnapshot& telemetry);
    void refreshTokenStatusLabel();
    void refreshRollbackList();
    void joinWorkerThread();
    void emitUpdateSettings();

    void handleCheckUpdatesAsync();
    void handleVerifyLocalPackage();
    void handleDownloadUpdateAsync();
    void handleInstallAndRestart();
    void handleRestoreRollback();

    AppPaths appPaths;
    AmpliTubeInstallationInfo ampliTubeInfo;
    updater::UpdateManager updateManager;
    juce::StringArray lastChannelNames;

    juce::TabbedComponent subTabs { juce::TabbedButtonBar::TabsAtTop };
    juce::Component generalTab;
    juce::Component updatesTab;
    juce::Component aiTab;
    ai::LocalModelManager localModelManager;

    // Sub-tab 1: General y Diagnóstico
    juce::Label inputSectionLabel;
    juce::Label inputHintLabel;
    juce::Label guitarInputLabel;
    juce::ComboBox guitarInputBox;
    juce::TextButton openAudioSettingsButton;

    juce::Label profileSectionLabel;
    juce::Label guitarNameLabel;
    juce::TextEditor guitarNameEditor;
    juce::TextButton saveGuitarNameButton;
    juce::ToggleButton autoRestoreToggle;

    juce::Label diagnosticsSectionLabel;
    juce::TextEditor diagnosticsBox;
    juce::TextButton copyDiagnosticsButton;
    juce::Label copyFeedbackLabel;

    // Sub-tab 2: Rendimiento Visual y Actualizaciones (§19, §27.11)
    juce::Label visualSectionLabel;
    juce::ToggleButton lowPowerModeToggle;
    juce::ToggleButton compactModeToggle;
    juce::Label shortcutsHintLabel;

    juce::Label updatesSectionLabel;
    juce::Label installedVersionLabel;
    juce::Label latestVersionLabel;
    juce::Label lastCheckLabel;
    juce::Label channelLabel;
    juce::ComboBox channelBox;
    juce::ToggleButton checkOnStartupToggle;
    juce::ToggleButton installOnExitToggle;

    juce::Label manifestUrlLabel;
    juce::TextEditor manifestUrlEditor;
    juce::TextButton saveManifestUrlButton;

    juce::Label tokenLabel;
    juce::TextEditor tokenInputEditor;
    juce::TextButton saveTokenButton;
    juce::TextButton clearTokenButton;
    juce::Label tokenStatusLabel;

    juce::TextButton checkUpdatesButton;
    juce::TextButton verifyLocalButton;
    juce::TextButton downloadButton;
    juce::TextButton cancelButton;
    juce::TextButton installRestartButton;

    juce::Label rollbackLabel;
    juce::ComboBox rollbackBox;
    juce::TextButton rollbackButton;

    juce::Label progressStatusLabel;
    juce::Label verificationStatusLabel;
    juce::Label errorStatusLabel;
    juce::TextEditor releaseNotesBox;

    // Sub-tab 3: IA Local (00_LOCAL_FIRST.md — almacenamiento portable, GPU/CPU, modelos locales)
    juce::Label aiSectionLabel;
    juce::Label aiStorageLabel;
    juce::TextEditor aiStorageEditor;
    juce::TextButton aiBrowseStorageButton;
    juce::TextButton aiResetStorageButton;
    juce::Label aiStorageHealthLabel;
    juce::Label aiDeviceLabel;
    juce::ComboBox aiDeviceBox;
    juce::Label aiThreadsLabel;
    juce::ComboBox aiThreadsBox;
    juce::TextButton aiProbeButton;
    juce::TextButton aiImportModelButton;
    juce::TextButton aiClearCacheButton;
    juce::ComboBox aiModelSelectBox;
    juce::TextEditor aiDiagnosticsBox;

    // Async update worker state
    std::atomic<bool> workerBusy { false };
    std::atomic<bool> cancelFlag { false };
    std::thread workerThread;
    bool hasDetectedManifest = false;
    updater::UpdateManifest detectedManifest;
    juce::File verifiedPackageZip;
    std::unique_ptr<juce::FileChooser> activeChooser;
};
} // namespace omnitube::ui
