#pragma once

#include <cmath>
#include <algorithm>

struct PitchResult
{
    float frequency = 0.0f;     // Detected fundamental frequency in Hz (0.0 if unpitched)
    float clarity   = 0.0f;     // Pitch clarity / confidence metric [0.0 - 1.0]
    bool  isPitched = false;    // True if signal passes energy and periodicity thresholds
};

class PitchDetector
{
public:
    virtual ~PitchDetector() = default;

    /**
     * @brief Prepares internal buffers and sets up sample rate boundaries.
     * @param sampleRate Audio sampling rate in Hz (e.g. 44100, 48000).
     * @param minFrequency Lowest target frequency (e.g. ~25 Hz for 5-string drop-tuned bass).
     * @param maxFrequency Highest target frequency (e.g. ~1400 Hz for high guitar frets).
     */
    /** maxAnalysisSamples: el largo maximo de ventana que se le va a pasar a
        process(). Se usa para reservar los buffers internos de una vez y no
        tener que agrandarlos despues, dentro del camino caliente. */
    virtual void prepare(double sampleRate, float minFrequency = 25.0f, float maxFrequency = 1400.0f,
                         int maxAnalysisSamples = 4096) = 0;

    /**
     * @brief Processes a block of mono audio and computes the fundamental pitch.
     * @param audioBuffer Pointer to float samples.
     * @param numSamples Number of samples available in the buffer.
     */
    virtual PitchResult process(const float* audioBuffer, int numSamples) = 0;
};
