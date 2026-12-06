#pragma once

#include "PitchDetector.h"
#include <vector>

class MpmPitchDetector : public PitchDetector
{
public:
    MpmPitchDetector(float clarityThreshold = 0.80f);
    ~MpmPitchDetector() override = default;

    void prepare(double sampleRate, float minFrequency = 30.0f, float maxFrequency = 1200.0f,
                 int maxAnalysisSamples = 4096) override;
    PitchResult process(const float* audioBuffer, int numSamples) override;

    void setClarityThreshold(float threshold) { clarityCutoff = threshold; }
    float getClarityThreshold() const { return clarityCutoff; }

private:
    double currentSampleRate = 44100.0;
    float clarityCutoff = 0.80f;
    int minPeriod = 36;
    int maxPeriod = 1470;

    std::vector<float> nsdfBuffer;     // Normalized Square Difference Function
    std::vector<float> cumSq;          // Pre-allocated cumulative squares for O(1) energy terms
    std::vector<int> maxPositions;     // Índices de picos locales
    std::vector<float> periodEstimates;
    std::vector<float> ampEstimates;

    void calculateNSDF(const float* buffer, int numSamples);
    void findPeaks();
    float parabolicInterpolation(int peakIndex, float& outAmp);
};
