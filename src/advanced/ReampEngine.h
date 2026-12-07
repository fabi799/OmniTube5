#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_core/juce_core.h>

namespace omnitube::advanced
{
// Non-destructive offline reamping engine (PROJECT_SPEC.md §14):
// Reads a clean DI WAV strictly read-only, processes through a hosted VST3 plugin instance,
// and writes a new stereo 24-bit PCM Wet WAV while NEVER modifying the original DI file.
[[nodiscard]] bool reampDiFileThroughPlugin(const juce::File& sourceDiWav,
                                            const juce::File& destWetWav,
                                            juce::AudioPluginInstance& plugin,
                                            float inputGainLinear,
                                            float outputGainLinear,
                                            juce::String& outError);
} // namespace omnitube::advanced
