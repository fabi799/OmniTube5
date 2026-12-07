#pragma once

#include "audio/AudioEngine.h"
#include "core/AppPaths.h"
#include "tonelab/GuitarProfileManager.h"
#include "tonelab/IntonationAndTension.h"
#include "tonelab/ToneLabAnalyzer.h"
#include "tuner/OmniTuneEngine.h"
#include "ui/OmniLookAndFeel.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <deque>
#include <vector>

namespace omnitube::ui
{
// Tab "Tone Lab y Guitarra" (PROJECT_SPEC.md §11, §15, §17):
// Sub-tab 1: FFT Spectrum (Log/Lin, DI vs Wet, Peak Hold), Triggered Scope, Spectrogram, Noise 50 Hz, HSS Comparator
// Sub-tab 2: Guided 12th-fret Intonation Assistant + Physical Mersenne String Tension Calculator
// Sub-tab 3: Guitar Profiles (pre-seeded honestly with Squier Affinity Stratocaster HSS) & Maintenance Log
class ToneLabComponent final : public juce::Component
{
public:
    ToneLabComponent(const AppPaths& paths, AudioEngine& engine);

    void updateLiveState(const AudioTelemetrySnapshot& audioTel,
                         const tuner::TunerReading& tunerReading);

    void paint(juce::Graphics& g) override;
    void resized() override;

private:
    class SpectrumAndScopeCanvas final : public juce::Component
    {
    public:
        void paint(juce::Graphics& g) override;

        bool logScale = true;
        bool showDi = true;
        bool showWet = false;
        bool showPeakHold = true;
        bool levelMatchSnapshots = false;

        tonelab::SpectrumResult diSpec;
        tonelab::SpectrumResult wetSpec;
        std::vector<float> diSmoothDb;
        std::vector<float> diPeakHoldDb;
        std::vector<float> wetSmoothDb;
        tonelab::OscilloscopeFrame scopeFrame;
        std::deque<std::vector<float>> spectrogramRows;
        std::vector<tonelab::PickupSnapshot> pickupSnapshots;
    };

    class MaintenanceListModel final : public juce::ListBoxModel
    {
    public:
        explicit MaintenanceListModel(ToneLabComponent& ownerRef) : owner(ownerRef) {}
        int getNumRows() override;
        void paintListBoxItem(int rowNumber, juce::Graphics& g, int width, int height, bool rowIsSelected) override;
    private:
        ToneLabComponent& owner;
    };

    void layoutSpectrumTab();
    void layoutIntonationTab();
    void layoutGuitarsTab();

    void handleCaptureHssSnapshot();
    void handleCaptureIntonationPoint(bool isFretted);
    void handleSaveIntonationToGuitar();
    void refreshTensionDisplay();

    void refreshGuitarProfilesBox();
    void loadSelectedGuitarIntoForm();
    void handleSaveGuitarProfile();
    void handleAddNewGuitar();
    void handleAddMaintenanceEntry();

    AppPaths appPaths;
    AudioEngine& audioEngine;
    tonelab::GuitarProfileManager guitarManager;

    tonelab::SpectrumSmoother diSmoother;
    tonelab::SpectrumSmoother wetSmoother;
    std::vector<float> scratchDi;
    std::vector<float> scratchWet;
    tuner::TunerReading latestTunerReading;

    juce::TabbedComponent subTabs { juce::TabbedButtonBar::TabsAtTop };
    juce::Component spectrumTab;
    juce::Component intonationTab;
    juce::Component guitarsTab;

    // --- Sub-tab 1: Tone Lab (FFT / Scope / Spectrogram / HSS) ---
    juce::ComboBox sourceBox;
    juce::ComboBox fftSizeBox;
    juce::ComboBox windowBox;
    juce::ToggleButton logScaleToggle;
    juce::ToggleButton peakHoldToggle;
    juce::TextButton resetPeakButton;
    juce::ToggleButton freezeScopeToggle;
    SpectrumAndScopeCanvas canvas;
    juce::Label analysisMetricsLabel;

    juce::Label hssHeaderLabel;
    juce::ComboBox pickupPosBox;
    juce::TextButton capturePickupButton;
    juce::ToggleButton levelMatchToggle;
    juce::TextButton clearPickupsButton;
    juce::Label hssMetricsLabel;

    // --- Sub-tab 2: Intonation & Tension (§11) ---
    juce::Label intHeaderLabel;
    juce::ComboBox intStringBox;
    juce::Label intLivePitchLabel;
    juce::TextButton captureHarmonicButton;
    juce::TextButton captureFrettedButton;
    juce::TextButton saveIntonationButton;
    juce::Label intGuidanceLabel;
    juce::TextEditor intResultsBox;
    double capturedHarmonicHz = 0.0;
    double capturedFrettedHz = 0.0;
    std::vector<tonelab::IntonationMeasurement> currentIntonationResults;

    juce::Label tensionHeaderLabel;
    juce::ComboBox tensionGaugeBox;
    juce::ComboBox tensionScaleBox;
    juce::ComboBox tensionTuningBox;
    juce::TextEditor tensionOutputBox;

    // --- Sub-tab 3: Guitars & Maintenance (§17) ---
    std::vector<tonelab::GuitarProfile> guitarProfiles;
    int selectedGuitarIdx = 0;
    MaintenanceListModel maintModel { *this };

    juce::ComboBox guitarSelectBox;
    juce::TextButton addGuitarButton;
    juce::TextButton saveGuitarButton;
    juce::Label guitarStatusLabel;

    juce::TextEditor brandInput;
    juce::TextEditor modelInput;
    juce::TextEditor yearInput;
    juce::TextEditor scaleInput;
    juce::TextEditor gaugeInput;
    juce::TextEditor pickupsInput;
    juce::TextEditor bridgeInput;
    juce::TextEditor modsInput;
    juce::TextEditor manualSetupInput;

    juce::Label maintHeaderLabel;
    juce::ComboBox maintCategoryBox;
    juce::TextEditor maintDescInput;
    juce::TextButton addMaintButton;
    juce::ListBox maintListBox;
};
} // namespace omnitube::ui
