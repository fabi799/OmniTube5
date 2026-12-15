#pragma once

#include "amplitube/AmpliTubeLocator.h"
#include "audio/AudioEngine.h"
#include "core/AppPaths.h"
#include "core/AppSettings.h"
#include "core/RecoveryJournal.h"
#include "scenes/SceneManager.h"
#include "tuner/OmniTuneEngine.h"
#include "ui/DashboardComponent.h"
#include "ui/DesignSystem.h"
#include "ui/MySoundsComponent.h"
#include "ui/OmniLookAndFeel.h"
#include "ui/OmniTabsComponent.h"
#include "ui/OmniTuneComponent.h"
#include "ui/PluginEditorWindow.h"
#include "ui/PracticeComponent.h"
#include "ui/SettingsComponent.h"
#include "ui/StudioAndTheoryComponent.h"
#include "ui/StudioWidgets.h"
#include "ui/ToneLabComponent.h"

#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <array>
#include <memory>
#include <optional>

namespace omnitube::ui
{
// 4-Zone Slate & Copper Studio Workstation Shell (REDESIGN_SPEC.md §9, §10.2, ADR-0003):
// - Top Utility Bar (38 px): Scene badge, Audio/SR/Buffer/Latency pill, AmpliTube pill, Quick Metronome, Compact, Inspector
// - Left Navigation Rail (SidebarNav): Rig, Mis sonidos, OmniTune, Inicio, Práctica y Grabación, Tone Lab y Guitarra, Estudio y Teoría, Ajustes
// - Central Workspace + Collapsible Right Contextual Inspector (on Rig)
// - Persistent Bottom Audio Strip (52 px): Isolated Guitar Input, LED DI/OUT meters with peak-hold & CLIP reset, Bypass, MUTE, Monitor SW, Compact Tuner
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

    // Sanitized multi-module screenshot capture for automated visual validation (REDESIGN_SPEC.md §16)
    void captureAllModulesToDirectory(const juce::File& outputDir, int width, int height);

private:
    enum ModuleIndex
    {
        kModRig = 0,
        kModSounds = 1,
        kModTuner = 2,
        kModHome = 3,
        kModPractice = 4,
        kModToneLab = 5,
        kModStudio = 6,
        kModSettings = 7,
        kModOmniTabs = 8,
        kModCount = 9
    };

    void timerCallback() override;
    void selectModule(int index, bool persist = true, bool headlessCapture = false);
    void layoutRigWorkspace();
    void layoutRigInspector();
    void openAudioSettingsDialog();
    void updateMuteVisualState();
    void updateControlStates();

    bool handleLoadRigEngineVst3(RigEngineKind targetEngine);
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
    void refreshRigSceneSelector();
    void stepRigScene(int delta);
    void showQuickScenePopupMenu();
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
    juce::String activeSceneId;
    juce::String activeSceneName { "Ninguna" };
    std::vector<SceneRecord> cachedRigScenes;
    juce::String rigStatusMessage;
    bool safeModeBannerVisible = false;
    int activeModuleIndex = kModRig;
    RigEngineKind selectedRigEngine = RigEngineKind::ampliTube5;

    // UI dirty-check caches (avoid 30 Hz redundant repaints & driver queries while idle)
    std::optional<bool> lastRenderedMuted;
    bool controlStatesInitialized = false;
    bool lastCtrlLoaded = false;
    bool lastCtrlSuspended = false;
    bool lastCtrlBypassed = false;
    bool lastCtrlSafeBanner = false;
    bool lastCtrlCanRestore = false;
    RigEngineKind lastCtrlSelectedEngine = RigEngineKind::ampliTube5;
    juce::String lastCtrlLoadedPluginName;
    juce::String lastCtrlStatusMsg;
    juce::String lastCompactTunerText;
    juce::Colour lastCompactTunerColour;
    juce::String lastKnownDeviceName;
    bool lastKnownDeviceOpen = false;
    int lastKnownInputChannel = -1;
    int settingsSyncTickCounter = 0;

    OmniLookAndFeel lookAndFeel;
    juce::TooltipWindow tooltipWindow { this, 550 };

    // 1. Top Utility Bar (38 px)
    OmniBrandWidget brandWidget;
    StatusPill scenePill { "Escena: Ninguna", StudioIconType::sounds };
    StatusPill audioPill { "Audio: Sin abrir", StudioIconType::audio };
    StatusPill pluginPill { "AmpliTube 5: No cargado", StudioIconType::plugin };
    StatusPill metroPill { "Click: OFF (120 BPM)", StudioIconType::metronome };
    juce::TextButton compactToggleButton;
    juce::TextButton inspectorToggleButton;

    // Safe Mode recovery banner (§32.1)
    juce::Label safeModeBanner;
    juce::TextButton safeModeRestoreButton;
    juce::TextButton safeModeContinueButton;

    // 2. Left Navigation Rail
    SidebarNav sidebarNav;

    // 3. Central Workspace Modules (8 real modules, zero hidden rendering waste)
    juce::Component rigWorkspace;
    MySoundsComponent mySoundsComponent;
    tuner::OmniTuneEngine omniTuneEngine;
    OmniTuneComponent omniTuneComponent;
    DashboardComponent dashboardComponent;
    PracticeComponent practiceComponent;
    ToneLabComponent toneLabComponent;
    StudioAndTheoryComponent studioAndTheoryComponent;
    SettingsComponent settingsComponent;
    OmniTabsComponent omniTabsComponent;
    std::array<juce::Component*, kModCount> moduleComponents {};

    // Rig Central Workspace controls
    SignalChainWidget signalChainWidget;
    juce::Label quickSceneLabel;
    juce::ComboBox quickSceneBox;
    juce::TextButton prevSceneButton;
    juce::TextButton nextSceneButton;
    juce::TextButton openMySoundsQuickButton;
    std::vector<std::unique_ptr<juce::TextButton>> favoriteSceneButtons;
    StudioKnob inputGainKnob { "ENTRADA DI", 0.0, 2.0, 0.01, 1.0, "x" };
    StudioKnob outputGainKnob { "SALIDA MASTER", 0.0, 1.5, 0.01, 0.25, "x" };
    juce::Label rigEngineLabel;
    juce::ComboBox rigEngineBox;
    juce::TextButton loadVst3Button;
    juce::TextButton openEditorButton;
    juce::TextButton unloadVst3Button;
    juce::ToggleButton bypassVst3Toggle;
    juce::TextButton restoreSnapshotButton;
    juce::Label rigStatusLabel;
    juce::Label audioDeviceInfoLabel;
    juce::Label ampliTubeStatusLabel;

    // 4. Collapsible Right Contextual Inspector (on Rig)
    juce::Component rigInspector;
    juce::Label inspectorHeaderLabel;
    juce::TextEditor sceneNameInput;
    juce::ComboBox sceneCategoryBox;
    juce::ComboBox sceneTuningBox;
    juce::TextEditor presetHintInput;
    juce::TextEditor sceneNotesInput;
    juce::TextButton saveSoundButton;
    juce::ToggleButton autoRestoreLastSceneToggle;
    juce::Label standaloneHeaderLabel;
    juce::TextButton launchStandaloneButton;
    juce::TextButton reclaimAudioButton;
    juce::TextButton openInstallFolderButton;
    juce::TextButton openPresetsFolderButton;

    // 5. Persistent Bottom Audio Strip (52 px)
    juce::Label guitarInputLabel;
    juce::ComboBox guitarInputBox;
    juce::StringArray lastInputChannelNames;
    LevelMeterWidget diMeter { "DI" };
    LevelMeterWidget outMeter { "OUT" };
    juce::TextButton quickBypassButton;
    juce::TextButton emergencyMuteButton;
    juce::ToggleButton monitorToggle;
    juce::TextButton compactTunerButton;
};
} // namespace omnitube::ui
