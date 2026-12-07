#pragma once

#include <juce_core/juce_core.h>

#include <array>
#include <vector>

namespace omnitube::tonelab
{
enum class WindowType
{
    hann = 0,
    blackmanHarris = 1
};

struct SpectrumResult
{
    std::vector<float> frequenciesHz;
    std::vector<float> magnitudesDb; // N/2 + 1 bins in calibrated dBFS
    double sampleRate = 48000.0;
    int fftSize = 4096;

    double peakFrequencyHz = 0.0;
    float peakMagnitudeDb = -120.0f;
    float rmsDbfs = -120.0f;
    float peakDbfs = -120.0f;
    bool clipped = false;
    double spectralCentroidHz = 0.0;

    // 6-band RMS-equivalent energy in dBFS:
    // [0] Sub <80 Hz, [1] Low 80-250, [2] LowMid 250-800,
    // [3] HighMid 800-2500, [4] Presence 2500-6000, [5] Air >6000 Hz
    std::array<float, 6> bandEnergiesDb { -120.0f, -120.0f, -120.0f, -120.0f, -120.0f, -120.0f };
};

struct NoiseAnalysisResult
{
    float broadbandFloorDbfs = -120.0f;
    float hum50HzDb = -120.0f;
    float hum100HzDb = -120.0f;
    float hum150HzDb = -120.0f;
    float hum200HzDb = -120.0f;
    bool clipped = false;
    juce::String disclaimer;
};

struct SustainAnalysisResult
{
    bool attackDetected = false;
    float peakRmsDbfs = -120.0f;
    float noiseFloorDbfs = -120.0f;
    double timeToMinus20DbSec = 0.0;
    bool hasMinus20Db = false;
    double timeToMinus40DbSec = 0.0;
    bool hasMinus40Db = false;
    std::vector<float> decayCurveDb; // Relative dB from peak (0 dB down to floor)
};

struct OscilloscopeFrame
{
    std::vector<float> samples;
    float rmsDbfs = -120.0f;
    float peakDbfs = -120.0f;
    bool clipped = false;
    bool triggered = false;
};

struct PickupSnapshot
{
    juce::String label;
    juce::String guitarName;
    juce::String pickupPosition;
    juce::String stringName;
    juce::String noteName;
    juce::String gainSetting;
    juce::String pluckPosition;
    SpectrumResult spectrum;
    std::vector<float> levelMatchedMagnitudesDb; // RMS-normalized to -20 dBFS for fair spectral overlay
    double sustainT20Sec = 0.0;
};

// Pure deterministic off-RT quantitative analysis functions (PROJECT_SPEC.md §15)
[[nodiscard]] SpectrumResult computeSpectrum(const float* samples,
                                             int numSamples,
                                             double sampleRate,
                                             int fftSize = 4096,
                                             WindowType window = WindowType::hann);

[[nodiscard]] NoiseAnalysisResult analyzeNoiseFloor(const SpectrumResult& spectrum);

[[nodiscard]] SustainAnalysisResult analyzeSustain(const float* samples,
                                                   int numSamples,
                                                   double sampleRate);

[[nodiscard]] OscilloscopeFrame captureTriggeredWaveform(const float* samples,
                                                         int numSamples,
                                                         int displaySamples = 512);

[[nodiscard]] PickupSnapshot createPickupSnapshot(const float* samples,
                                                  int numSamples,
                                                  double sampleRate,
                                                  const juce::String& guitarName,
                                                  const juce::String& pickupPosition,
                                                  const juce::String& stringName,
                                                  const juce::String& noteName,
                                                  const juce::String& gainSetting,
                                                  const juce::String& pluckPosition);

// Maintains exponential smoothing + peak hold for live FFT display
class SpectrumSmoother
{
public:
    void reset();
    void resetPeakHold();
    void update(const SpectrumResult& incoming, float smoothingAlpha = 0.35f);

    [[nodiscard]] const std::vector<float>& getAveragedDb() const noexcept { return averagedDb; }
    [[nodiscard]] const std::vector<float>& getPeakHoldDb() const noexcept { return peakHoldDb; }

private:
    std::vector<float> averagedDb;
    std::vector<float> peakHoldDb;
};
} // namespace omnitube::tonelab
