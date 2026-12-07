#pragma once

#include "audio/AudioEngine.h"
#include "core/AppPaths.h"
#include "practice/BackingTrackPlayer.h"
#include "practice/PracticeSessionTracker.h"
#include "practice/SessionRecorder.h"
#include "ui/OmniLookAndFeel.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>
#include <vector>

namespace omnitube::ui
{
// Tab "Práctica y Grabación" (PROJECT_SPEC.md §12, §13, §14, §18):
// - Backing Track player with drag-and-drop, clickable waveform, A-B loop, varispeed, volume, library
// - Lock-free simultaneous DI + Wet WAV recorder (24-bit PCM / 32-bit float) with markers & take playback
// - Speed Trainer controls & manual Practice Session Tracker
class PracticeComponent final : public juce::Component,
                                public juce::FileDragAndDropTarget
{
public:
    PracticeComponent(const AppPaths& paths, AudioEngine& engine);
    ~PracticeComponent() override;

    void updateLiveState(const AudioTelemetrySnapshot& audioTel,
                         const juce::String& activeSceneId,
                         const juce::String& activeSceneName,
                         const juce::String& guitarName);

    void paint(juce::Graphics& g) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent& event) override;

    // Drag & drop local audio files onto Backing Track area (§13)
    bool isInterestedInFileDrag(const juce::StringArray& files) override;
    void filesDropped(const juce::StringArray& files, int x, int y) override;

    std::function<void(const juce::String& sceneId)> onLoadAssociatedSceneRequested;

private:
    class TakesListModel final : public juce::ListBoxModel
    {
    public:
        explicit TakesListModel(PracticeComponent& ownerRef) : owner(ownerRef) {}
        int getNumRows() override;
        void paintListBoxItem(int rowNumber, juce::Graphics& g, int width, int height, bool rowIsSelected) override;
        void selectedRowsChanged(int) override;
    private:
        PracticeComponent& owner;
    };

    void loadTrackFromFile(const juce::File& file);
    void handleOpenTrackDialog();
    void handleSaveTrackToLibrary();
    void handleSelectLibraryTrack();
    void refreshLibraryBox();

    void handleToggleRecording();
    void handleAddRecorderMarker();
    void handlePlaySelectedTake(bool playWet);
    void handleOpenRecordingsFolder();
    void refreshTakesList();

    void applySpeedTrainerConfig();
    void handleTogglePracticeSession();
    void refreshPracticeSummary();

    AppPaths appPaths;
    AudioEngine& audioEngine;
    practice::BackingTrackLibrary trackLibrary;
    practice::PracticeSessionTracker sessionTracker;

    std::vector<practice::BackingTrackMetadata> libraryTracks;
    practice::BackingTrackMetadata currentTrackMeta;
    std::vector<practice::RecordingTakeRecord> recordedTakes;
    TakesListModel takesModel { *this };

    std::unique_ptr<juce::FileChooser> activeChooser;
    AudioTelemetrySnapshot latestAudioTel;
    practice::BackingTrackTelemetry latestTrackTel;
    practice::RecorderTelemetry latestRecTel;
    juce::String currentSceneId;
    juce::String currentSceneName { "Ninguna" };
    juce::String currentGuitarName;
    int recordingsThisSession = 0;

    // Section 1: Backing Tracks (§13)
    juce::Label trackHeaderLabel;
    juce::TextButton openTrackButton;
    juce::ComboBox libraryBox;
    juce::TextButton saveTrackButton;
    juce::TextButton loadSceneButton;
    juce::Label trackStatusLabel;

    juce::TextButton playPauseButton;
    juce::TextButton stopTrackButton;
    juce::TextButton setAButton;
    juce::TextButton setBButton;
    juce::ToggleButton loopToggle;
    juce::Label speedLabel;
    juce::Slider speedSlider;
    juce::Label trackVolLabel;
    juce::Slider trackVolSlider;

    // Section 2: Simultaneous DI + Wet Recorder (§14)
    juce::Label recHeaderLabel;
    juce::TextButton recordButton;
    juce::ComboBox recModeBox;
    juce::ComboBox recDepthBox;
    juce::TextButton recMarkerButton;
    juce::Label recStatusLabel;
    juce::ListBox takesListBox;
    juce::TextButton playDiButton;
    juce::TextButton playWetButton;
    juce::TextButton openRecFolderButton;

    // Section 3: Speed Trainer & Manual Practice Session (§12, §18)
    juce::Label practiceHeaderLabel;
    juce::ToggleButton speedTrainerToggle;
    juce::Label stStartLabel;
    juce::Slider stStartSlider;
    juce::Label stTargetLabel;
    juce::Slider stTargetSlider;
    juce::Label stStepLabel;
    juce::Slider stStepSlider;
    juce::Label stBarsLabel;
    juce::Slider stBarsSlider;

    juce::TextButton sessionStartStopButton;
    juce::TextEditor sessionGoalInput;
    juce::TextEditor sessionNotesInput;
    juce::Label sessionSummaryLabel;

    juce::Rectangle<int> trackPanelBounds;
    juce::Rectangle<int> waveformBounds;
    juce::Rectangle<int> recPanelBounds;
    juce::Rectangle<int> practicePanelBounds;
};
} // namespace omnitube::ui
