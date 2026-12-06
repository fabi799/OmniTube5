#pragma once

#include "audio/AudioEngine.h"
#include "core/AppSettings.h"
#include "tuner/OmniTuneEngine.h"
#include "ui/OmniLookAndFeel.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>

namespace omnitube::ui
{
// Tab "Inicio" — Real-data-only workstation dashboard + sample-clock Metronome (PROJECT_SPEC.md §12, §19).
class DashboardComponent final : public juce::Component
{
public:
    explicit DashboardComponent(AudioEngine& engine);

    void updateLiveState(const AudioTelemetrySnapshot& telemetry,
                         const tuner::TunerReading& tunerReading,
                         const juce::String& activeSceneName,
                         const juce::String& guitarProfileName);

    void paint(juce::Graphics& g) override;
    void resized() override;

    std::function<void()> onOpenAudioSettingsRequested;
    std::function<void()> onOpenRigTabRequested;
    std::function<void()> onOpenMySoundsTabRequested;
    std::function<void()> onOpenTunerTabRequested;
    std::function<void()> onOpenPluginEditorRequested;

private:
    void syncMetronomeControlsFromEngine();

    AudioEngine& audioEngine;
    practice::MetronomeTelemetry latestMetroTelemetry;
    AudioTelemetrySnapshot latestAudioTelemetry;

    // Top summary cards (painted boxes with real labels)
    juce::Label audioCardTitle;
    juce::Label audioCardBody;
    juce::TextButton audioCardButton;

    juce::Label rigCardTitle;
    juce::Label rigCardBody;
    juce::TextButton rigOpenTabButton;
    juce::TextButton rigOpenEditorButton;
    juce::TextButton rigMySoundsButton;

    juce::Label tunerCardTitle;
    juce::Label tunerCardBody;
    juce::TextButton tunerOpenButton;

    // Sample-clock Metronome panel (§12)
    juce::Label metroHeaderLabel;
    juce::TextButton metroStartStopButton;
    juce::TextButton metroTapButton;
    juce::TextButton metroBpmMinusButton;
    juce::TextButton metroBpmPlusButton;
    juce::Slider metroBpmSlider;

    juce::Label metroTimeSigLabel;
    juce::ComboBox metroTimeSigBox;
    juce::Label metroSubdivLabel;
    juce::ComboBox metroSubdivBox;
    juce::ToggleButton metroAccentToggle;

    juce::Label metroSwingLabel;
    juce::Slider metroSwingSlider;
    juce::Label metroCountInLabel;
    juce::ComboBox metroCountInBox;
    juce::Label metroVolLabel;
    juce::Slider metroVolSlider;

    juce::Rectangle<int> audioCardBounds;
    juce::Rectangle<int> rigCardBounds;
    juce::Rectangle<int> tunerCardBounds;
    juce::Rectangle<int> metroPanelBounds;
    juce::Rectangle<int> beatStripBounds;
};
} // namespace omnitube::ui
