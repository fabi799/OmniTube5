#pragma once

#include "PitchDetector.h"
#include <vector>

class YinPitchDetector : public PitchDetector
{
public:
    YinPitchDetector(float threshold = 0.15f);
    ~YinPitchDetector() override = default;

    void prepare(double sampleRate, float minFrequency = 30.0f, float maxFrequency = 1200.0f,
                 int maxAnalysisSamples = 4096) override;
    PitchResult process(const float* audioBuffer, int numSamples) override;

    void setThreshold(float threshold) { yinThreshold = threshold; }
    float getThreshold() const { return yinThreshold; }

private:
    double currentSampleRate = 44100.0;
    float yinThreshold = 0.15f;
    int minPeriod = 36;       // sampleRate / maxFrequency
    int maxPeriod = 1470;     // sampleRate / minFrequency
    int bufferSize = 2048;

    std::vector<float> differenceBuffer;
    std::vector<float> cmndfBuffer; // Cumulative Mean Normalized Difference Function
    std::vector<float> cumSq;       // Pre-allocated cumulative square buffer

    void difference(const float* buffer, int bufferLen);
    void cumulativeMeanNormalizedDifference();
    int absoluteThreshold();
    float parabolicInterpolation(int tauEstimate);
};
