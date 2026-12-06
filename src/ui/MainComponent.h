#pragma once

#include "amplitube/AmpliTubeLocator.h"
#include "audio/AudioEngine.h"
#include "core/RecoveryJournal.h"
#include "ui/OmniLookAndFeel.h"

#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_gui_basics/juce_gui_basics.h>

namespace omnitube::ui
{
class MainComponent final : public juce::Component,
                            private juce::Timer
{
public:
    MainComponent(AudioEngine& engine,
                  const StartupDecision& startup,
                  const AmpliTubeInstallationInfo& ampliTubeInfo);
    ~MainComponent() override;

    void paint(juce::Graphics& g) override;
    void resized() override;

private:
    void timerCallback() override;
    void openAudioSettingsDialog();
    void updateMuteVisualState();

    AudioEngine& audioEngine;
    StartupDecision startupDecision;
    AmpliTubeInstallationInfo ampliTubeStatus;
    AudioTelemetrySnapshot latestTelemetry;

    OmniLookAndFeel lookAndFeel;

    juce::Label titleLabel;
    juce::Label versionLabel;
    juce::Label safeModeBanner;

    juce::TextButton emergencyMuteButton;
    juce::ToggleButton monitorToggle;
    juce::Slider outputGainSlider;
    juce::Label outputGainLabel;
    juce::TextButton audioSettingsButton;
    juce::TextButton resetClipButton;

    juce::Label audioDeviceInfoLabel;
    juce::Label diMeterLabel;
    juce::Label outMeterLabel;
    juce::Label ampliTubeStatusLabel;
};
} // namespace omnitube::ui
