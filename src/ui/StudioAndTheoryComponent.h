#pragma once

#include "advanced/MusicTheoryEngine.h"
#include "advanced/PracticeMetricsAnalyzer.h"
#include "audio/AudioEngine.h"
#include "core/AppPaths.h"
#include "tuner/OmniTuneEngine.h"
#include "ui/OmniLookAndFeel.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <memory>
#include <vector>

namespace omnitube::ui
{
// Tab "Estudio y Teoría" (PROJECT_SPEC.md §8, §12, §14, §16, §20):
// Sub-tab 1: Bar-synced Looper & Non-Destructive Offline Reamping (DI -> AmpliTube VST3)
// Sub-tab 2: Real MIDI Controller / MIDI Learn & Live Bend/Vibrato + Rhythmic Timing
// Sub-tab 3: Interactive 24-fret Fretboard (Right/Left-handed, Scales, Chords, CAGED, Voicings, Ear Training)
class StudioAndTheoryComponent final : public juce::Component
{
public:
    StudioAndTheoryComponent(const AppPaths& paths, AudioEngine& engine);

    void updateLiveState(const AudioTelemetrySnapshot& audioTel,
                         const tuner::TunerReading& tunerReading);

    void paint(juce::Graphics& g) override;
    void resized() override;

private:
    class FretboardCanvas final : public juce::Component
    {
    public:
        void paint(juce::Graphics& g) override;

        int numStrings = 6;
        int maxFrets = 15;
        bool leftHanded = false;
        bool showIntervals = false;
        std::vector<advanced::FretboardNote> grid;
    };

    void layoutLooperReampTab();
    void layoutMidiExprTab();
    void layoutTheoryTab();

    void handleExportLoopWav();
    void refreshReampTakesBox();
    void handleRunOfflineReamp();
    void handlePlayLastReamp();

    void refreshMidiDevicesBox();
    void refreshMidiBindingsBox();

    void rebuildTheoryView();
    void handlePlayEarTrainingInterval();

    AppPaths appPaths;
    AudioEngine& audioEngine;
    advanced::TheoryFavoritesStore favoritesStore;
    std::unique_ptr<juce::FileChooser> activeChooser;

    juce::TabbedComponent subTabs { juce::TabbedButtonBar::TabsAtTop };
    juce::Component looperReampTab;
    juce::Component midiExprTab;
    juce::Component theoryTab;

    // --- Sub-tab 1: Looper & Reamping ---
    juce::Label looperHeaderLabel;
    juce::TextButton looperRecPlayButton;
    juce::TextButton looperStopButton;
    juce::TextButton looperUndoButton;
    juce::TextButton looperClearButton;
    juce::ToggleButton looperMuteToggle;
    juce::ToggleButton looperSyncToggle;
    juce::Label looperVolLabel;
    juce::Slider looperVolSlider;
    juce::TextButton looperExportButton;
    juce::Label looperStatusLabel;

    juce::Label reampHeaderLabel;
    juce::ComboBox reampTakeBox;
    juce::TextButton reampRefreshButton;
    juce::TextButton reampRunButton;
    juce::TextButton reampPlayResultButton;
    juce::Label reampStatusLabel;
    std::vector<practice::RecordingTakeRecord> diTakes;
    juce::File lastReampedFile;

    // --- Sub-tab 2: MIDI & Expression ---
    juce::Label midiHeaderLabel;
    juce::ComboBox midiDeviceBox;
    juce::TextButton midiRefreshButton;
    juce::TextButton learnMuteButton;
    juce::TextButton learnBypassButton;
    juce::TextButton learnLooperButton;
    juce::TextButton learnMetroButton;
    juce::TextButton clearBindingsButton;
    juce::Label midiStatusLabel;
    juce::TextEditor midiBindingsBox;
    juce::Array<juce::MidiDeviceInfo> midiDevices;

    juce::Label exprHeaderLabel;
    juce::ComboBox bendTargetBox;
    juce::TextButton resetBendButton;
    juce::Label bendReadoutLabel;
    std::vector<double> recentPitchHz;
    double bendBaseHz = 0.0;

    // --- Sub-tab 3: Interactive Fretboard & Theory ---
    juce::ComboBox theoryTuningBox;
    juce::ComboBox theoryRootBox;
    juce::ComboBox theoryModeBox; // Escala vs Acorde/Arpegio
    juce::ComboBox theoryItemBox;
    juce::ComboBox theoryCagedBox;
    juce::ToggleButton leftHandedToggle;
    juce::ToggleButton intervalsToggle;
    juce::TextButton favoriteToggleButton;
    juce::TextButton earTrainingButton;
    FretboardCanvas fretboardCanvas;
    juce::TextEditor voicingsBox;
};
} // namespace omnitube::ui
