#pragma once

#include "amplitube/AmpliTubeLocator.h"
#include "audio/AudioEngine.h"
#include "core/AppPaths.h"
#include "core/AppSettings.h"
#include "core/RecoveryJournal.h"
#include "scenes/SceneManager.h"
#include "tuner/OmniTuneEngine.h"
#include "ui/DashboardComponent.h"
#include "ui/MySoundsComponent.h"
#include "ui/OmniLookAndFeel.h"
#include "ui/OmniTuneComponent.h"
#include "ui/PluginEditorWindow.h"
#include "ui/PracticeComponent.h"
#include "ui/SettingsComponent.h"
#include "ui/StudioAndTheoryComponent.h"
#include "ui/ToneLabComponent.h"

#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <memory>

namespace omnitube::ui
{
class MainComponent final : public juce::Component,
                            private juce::Timer
{
public:
    MainComponent(const AppPaths& paths,
                  AppSettings& settingsStore,
                  SceneManager& scenes,
                  AudioEngine& engine,
                  RecoveryJournal& journal,
                  const StartupDecision& startup,
                  const AmpliTubeInstallationInfo& ampliTubeInfo);
    ~MainComponent() override;

    void paint(juce::Graphics& g) override;
    void resized() override;
    bool keyPressed(const juce::KeyPress& key) override;

private:
    void timerCallback() override;
    void layoutRigTab();
    void openAudioSettingsDialog();
    void updateMuteVisualState();
    void updateControlStates();

    void handleLoadAmpliTubeVst3();
    void handleUnloadAmpliTubeVst3();
    void handleOpenPluginEditor();
    void closePluginEditorWindow();
    void handleSaveSoundAsScene();
    void handleLoadSceneById(const juce::String& sceneId);
    void handleRestoreLastValidated();
    void handleLaunchStandalone();
    void handleReclaimAudio();
    void handleGuitarInputChannelSelected(int hwChannelIndex);
    void refreshGuitarInputSelector();
    void applyVisualModeSettings();

    [[nodiscard]] juce::File findScanWorkerExecutable() const;

    AppPaths appPaths;
    AppSettings& appSettings;
    AppSettingsData settingsData;
    SceneManager& sceneManager;
    AudioEngine& audioEngine;
    RecoveryJournal& recoveryJournal;
    StartupDecision startupDecision;
    AmpliTubeInstallationInfo ampliTubeStatus;
    AudioTelemetrySnapshot latestTelemetry;

    std::unique_ptr<PluginEditorWindow> editorWindow;
    bool awaitingPluginValidation = false;
    juce::String pendingValidationSceneId;
    juce::String activeSceneName { "Ninguna" };
    juce::String rigStatusMessage;
    bool safeModeBannerVisible = false;

    OmniLookAndFeel lookAndFeel;
    juce::TooltipWindow tooltipWindow { this, 550 };

    // Persistent Master Safety Bar (always visible across all tabs — §7, §19)
    juce::Label titleLabel;
    juce::Label versionLabel;
    juce::Label safeModeBanner;
    juce::TextButton safeModeRestoreButton;
    juce::TextButton safeModeContinueButton;

    juce::TextButton emergencyMuteButton;
    juce::TextButton audioSettingsButton;
    juce::TextButton resetClipButton;
    juce::Label guitarInputLabel;
    juce::ComboBox guitarInputBox;
    juce::StringArray lastInputChannelNames;
    juce::Label diMeterLabel;
    juce::Label outMeterLabel;
    juce::Label compactTunerLabel;
    juce::ToggleButton monitorToggle;

    // Real operational tabs only: Inicio, Rig / AmpliTube, Mis sonidos, OmniTune, Práctica y Grabación, Ajustes (§19)
    juce::TabbedComponent tabs { juce::TabbedButtonBar::TabsAtTop };
    DashboardComponent dashboardComponent;
    juce::Component rigTabContent;
    MySoundsComponent mySoundsComponent;
    tuner::OmniTuneEngine omniTuneEngine;
    OmniTuneComponent omniTuneComponent;
    PracticeComponent practiceComponent;
    ToneLabComponent toneLabComponent;
    StudioAndTheoryComponent studioAndTheoryComponent;
    SettingsComponent settingsComponent;

    // Tab 1 (Rig / AmpliTube) controls
    juce::Label inputGainLabel;
    juce::Slider inputGainSlider;
    juce::Label outputGainLabel;
    juce::Slider outputGainSlider;

    juce::Label rigHeaderLabel;
    juce::TextButton loadVst3Button;
    juce::TextButton unloadVst3Button;
    juce::TextButton openEditorButton;
    juce::ToggleButton bypassVst3Toggle;
    juce::TextButton restoreSnapshotButton;
    juce::ToggleButton autoRestoreLastSceneToggle;
    juce::Label rigStatusLabel;

    // §9.4 / §9.6 "Guardar sonido en OmniTube" inline form
    juce::Label saveSectionLabel;
    juce::TextEditor sceneNameInput;
    juce::ComboBox sceneCategoryBox;
    juce::ComboBox sceneTuningBox;
    juce::TextEditor presetHintInput;
    juce::TextEditor sceneNotesInput;
    juce::TextButton saveSoundButton;

    // Standalone handoff & read-only folders (§8.1, §9.2)
    juce::TextButton launchStandaloneButton;
    juce::TextButton reclaimAudioButton;
    juce::TextButton openInstallFolderButton;
    juce::TextButton openPresetsFolderButton;

    // Live audio & AmpliTube telemetry
    juce::Label audioDeviceInfoLabel;
    juce::Label ampliTubeStatusLabel;
};
} // namespace omnitube::ui
