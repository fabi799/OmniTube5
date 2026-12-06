#pragma once

#include "amplitube/AmpliTubeLocator.h"
#include "audio/AudioEngine.h"
#include "core/AppPaths.h"
#include "core/AppSettings.h"
#include "ui/OmniLookAndFeel.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>

namespace omnitube::ui
{
// Tab "Ajustes" — Guitar input isolation, audio settings, user profile, paths & diagnostics (§19).
class SettingsComponent final : public juce::Component
{
public:
    SettingsComponent(const AppPaths& paths,
                      const AmpliTubeInstallationInfo& ampliTubeInfo);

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

private:
    void rebuildDiagnosticsText(const AudioTelemetrySnapshot& telemetry);

    AppPaths appPaths;
    AmpliTubeInstallationInfo ampliTubeInfo;
    juce::StringArray lastChannelNames;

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
};
} // namespace omnitube::ui
