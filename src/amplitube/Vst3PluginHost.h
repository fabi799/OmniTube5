#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>

#include <memory>
#include <vector>

namespace omnitube
{
// Real VST3 host module using official JUCE 9.0.6 VST3PluginFormat & AudioPluginInstance APIs.
// Strictly operates through public VST3 interfaces; never reads or modifies private plugin files.
class Vst3PluginHost
{
public:
    Vst3PluginHost();
    ~Vst3PluginHost();

    // Scans a single .vst3 bundle path in-process (read-only) and populates discovered descriptions
    [[nodiscard]] bool scanVst3File(const juce::File& vst3Path,
                                    std::vector<juce::PluginDescription>& outDescriptions,
                                    juce::String& outError);

    // Scans a single .vst3 bundle path in an isolated subprocess (OmniTube5ScanWorker.exe)
    // so crashes/hangs during discovery never take down the host application (§8.2, §32.1).
    [[nodiscard]] static bool scanVst3InSubprocess(const juce::File& workerExe,
                                                   const juce::File& vst3Path,
                                                   std::vector<juce::PluginDescription>& outDescriptions,
                                                   juce::String& outError,
                                                   int timeoutMs = 15000);

    // Instantiates, configures mono-in/stereo-out (or stereo-in/stereo-out) buses, and calls prepareToPlay
    [[nodiscard]] bool loadPlugin(const juce::PluginDescription& description,
                                  double sampleRate,
                                  int maxBlockSize,
                                  juce::String& outError);

    // Injects an in-memory synthetic AudioPluginInstance for deterministic unit testing (CTest)
    [[nodiscard]] bool loadPluginInstanceForTest(std::unique_ptr<juce::AudioPluginInstance> testInstance,
                                                 const juce::PluginDescription& description,
                                                 double sampleRate,
                                                 int maxBlockSize);

    // Re-prepares an already-loaded plugin when sample rate or block size changes (Message Thread only)
    [[nodiscard]] bool prepareForAudio(double sampleRate, int maxBlockSize);

    void unloadPlugin();
    void setPlayHead(juce::AudioPlayHead* playHead);

    [[nodiscard]] bool isLoaded() const noexcept { return instance != nullptr; }
    [[nodiscard]] const juce::PluginDescription& getLoadedDescription() const noexcept { return loadedDescription; }
    [[nodiscard]] int getTotalNumInputChannels() const noexcept;
    [[nodiscard]] int getTotalNumOutputChannels() const noexcept;
    [[nodiscard]] int getLatencySamples() const noexcept;
    [[nodiscard]] int getNumPrograms() const noexcept;
    [[nodiscard]] juce::String getCurrentProgramName() const;
    [[nodiscard]] int getParameterCount() const noexcept;

    void processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages);

    // Opaque VST3 state persistence via official AudioProcessor::getStateInformation/setStateInformation
    [[nodiscard]] bool captureState(juce::MemoryBlock& outState) const;
    [[nodiscard]] bool restoreState(const juce::MemoryBlock& state, juce::String& outError);

    [[nodiscard]] juce::AudioPluginInstance* getRawInstance() noexcept { return instance.get(); }

private:
    juce::AudioPluginFormatManager formatManager;
    std::unique_ptr<juce::AudioPluginInstance> instance;
    juce::PluginDescription loadedDescription;
    juce::AudioPlayHead* attachedPlayHead = nullptr;
    double preparedSampleRate = 0.0;
    int preparedBlockSize = 0;
};
} // namespace omnitube
