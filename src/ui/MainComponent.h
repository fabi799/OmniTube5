#pragma once

#include "amplitube/AmpliTubeLocator.h"
#include "audio/AudioEngine.h"
#include "core/RecoveryJournal.h"
#include "ui/OmniLookAndFeel.h"
#include "ui/PluginEditorWindow.h"

#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <memory>

namespace omnitube::ui
{
class MainComponent final : public juce::Component,
                            private juce::Timer
{
public:
    MainComponent(AudioEngine& engine,
                  RecoveryJournal& journal,
                  const StartupDecision& startup,
                  const AmpliTubeInstallationInfo& ampliTubeInfo);
    ~MainComponent() override;

    void paint(juce::Graphics& g) override;
    void resized() override;

private:
    void timerCallback() override;
    void openAudioSettingsDialog();
    void updateMuteVisualState();
    void updateControlStates();

    void handleLoadAmpliTubeVst3();
    void handleUnloadAmpliTubeVst3();
    void handleOpenPluginEditor();
    void closePluginEditorWindow();
    void handleCaptureSnapshot();
    void handleRestoreLastValidated();
    void handleLaunchStandalone();
    void handleReclaimAudio();

    [[nodiscard]] juce::File findScanWorkerExecutable() const;

    AudioEngine& audioEngine;
    RecoveryJournal& recoveryJournal;
    StartupDecision startupDecision;
    AmpliTubeInstallationInfo ampliTubeStatus;
    AudioTelemetrySnapshot latestTelemetry;

    std::unique_ptr<PluginEditorWindow> editorWindow;
    bool awaitingPluginValidation = false;
    juce::String pendingValidationSceneId;
    juce::String rigStatusMessage;
    bool safeModeBannerVisible = false;

    OmniLookAndFeel lookAndFeel;

    juce::Label titleLabel;
    juce::Label versionLabel;

    // Safe Mode bar (§32.1)
    juce::Label safeModeBanner;
    juce::TextButton safeModeRestoreButton;
    juce::TextButton safeModeContinueButton;

    // Master & Audio controls
    juce::TextButton emergencyMuteButton;
    juce::ToggleButton monitorToggle;
    juce::Label inputGainLabel;
    juce::Slider inputGainSlider;
    juce::Label outputGainLabel;
    juce::Slider outputGainSlider;
    juce::TextButton audioSettingsButton;
    juce::TextButton resetClipButton;

    // Rig / AmpliTube 5 VST3 controls
    juce::Label rigHeaderLabel;
    juce::TextButton loadVst3Button;
    juce::TextButton unloadVst3Button;
    juce::TextButton openEditorButton;
    juce::ToggleButton bypassVst3Toggle;
    juce::TextButton captureSnapshotButton;
    juce::TextButton restoreSnapshotButton;
    juce::Label rigStatusLabel;

    // Standalone & read-only folders (§8.1, §9.2)
    juce::TextButton launchStandaloneButton;
    juce::TextButton reclaimAudioButton;
    juce::TextButton openInstallFolderButton;
    juce::TextButton openPresetsFolderButton;

    // Live telemetry
    juce::Label audioDeviceInfoLabel;
    juce::Label diMeterLabel;
    juce::Label outMeterLabel;
    juce::Label ampliTubeStatusLabel;
};
} // namespace omnitube::ui
