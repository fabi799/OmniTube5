#pragma once

#include "audio/AudioEngine.h"
#include "tuner/OmniTuneEngine.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <memory>
#include <vector>

namespace omnitube::ui
{
// Professional tuner UI (PROJECT_SPEC.md §10.1, §10.2, §10.4):
// - Fluid needle meter (-50 to +50 cents) with configurable tolerance zone
// - Genuine frequency/phase-linked digital strobe strip
// - Mode, Tuning (18 presets), String selector, A4, Tolerance, Algorithm, Mute, and Safe Reference Tone
class OmniTuneComponent final : public juce::Component
{
public:
    OmniTuneComponent(AudioEngine& engine, tuner::OmniTuneEngine& tunerEngine);
    ~OmniTuneComponent() override;

    void setReading(const tuner::TunerReading& reading);

    void paint(juce::Graphics& g) override;
    void resized() override;

private:
    void rebuildStringButtons();
    void applyUiConfigToEngine();
    void updateReferenceToneIfActive();

    void paintNeedleMeter(juce::Graphics& g, juce::Rectangle<float> area) const;
    void paintStrobeStrip(juce::Graphics& g, juce::Rectangle<float> area) const;

    AudioEngine& audioEngine;
    tuner::OmniTuneEngine& tuneEngine;
    tuner::TunerReading latestReading;

    juce::ComboBox modeBox;
    juce::ComboBox tuningBox;
    juce::ComboBox algorithmBox;
    juce::ComboBox toleranceBox;
    juce::Label a4Label;
    juce::Slider a4Slider;
    juce::ToggleButton tunerMuteToggle;
    juce::ToggleButton refToneToggle;

    std::vector<std::unique_ptr<juce::TextButton>> stringButtons;
    int selectedManualString = 0;

    juce::Rectangle<int> meterArea;
    juce::Rectangle<int> strobeArea;
    juce::Rectangle<int> stringButtonsArea;
};
} // namespace omnitube::ui
