#include "amplitube/Vst3PluginHost.h"
#include "core/AppPaths.h"
#include "core/AudioMath.h"
#include "core/RecoveryJournal.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <string>
#include <vector>

namespace
{
struct ProbeAudioSummary
{
    bool allFinite = true;
    float maxPeak = 0.0f;
    double avgRms = 0.0;
};

ProbeAudioSummary runSyntheticDiBlocks(omnitube::Vst3PluginHost& host,
                                       double sampleRate,
                                       int blockSize,
                                       int numBlocks)
{
    const int numIn = std::max(1, host.getTotalNumInputChannels());
    const int numOut = std::max(2, host.getTotalNumOutputChannels());
    const int numCh = std::max(numIn, numOut);

    juce::AudioBuffer<float> buffer(numCh, blockSize);
    juce::MidiBuffer midi;

    ProbeAudioSummary summary;
    double rmsAccum = 0.0;
    double phase = 0.0;
    const double phaseInc = 2.0 * juce::MathConstants<double>::pi * 440.0 / sampleRate;

    for (int b = 0; b < numBlocks; ++b)
    {
        buffer.clear();
        for (int i = 0; i < blockSize; ++i)
        {
            const float sample = 0.25f * static_cast<float>(std::sin(phase));
            phase += phaseInc;
            for (int ch = 0; ch < numIn; ++ch)
                buffer.setSample(ch, i, sample);
        }

        midi.clear();
        host.processBlock(buffer, midi);

        for (int ch = 0; ch < numOut; ++ch)
        {
            const auto m = omnitube::math::measureBlockMetrics(buffer.getReadPointer(ch), blockSize);
            if (!m.allFinite)
                summary.allFinite = false;
            if (m.peak > summary.maxPeak)
                summary.maxPeak = m.peak;
            rmsAccum += m.rms;
        }
    }

    summary.avgRms = rmsAccum / static_cast<double>(numBlocks * numOut);
    return summary;
}
} // namespace

int main(int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI juceGuiInit;

    juce::String vst3PathStr = "C:\\Program Files\\Common Files\\VST3\\AmpliTube 5.vst3";
    for (int i = 1; i + 1 < argc; ++i)
    {
        if (std::string(argv[i]) == "--vst3")
            vst3PathStr = juce::String::fromUTF8(argv[i + 1]);
    }

    const juce::File vst3File(vst3PathStr);
    std::cout << "=== OmniTube5 VST3 Host PoC Probe ===" << std::endl;
    std::cout << "Target VST3: " << vst3File.getFullPathName().toStdString() << std::endl;

    omnitube::Vst3PluginHost host;
    std::vector<juce::PluginDescription> descriptions;
    juce::String err;

    // 1. Scan real VST3 metadata
    if (!host.scanVst3File(vst3File, descriptions, err))
    {
        std::cerr << "[FAIL] Scan: " << err.toStdString() << std::endl;
        return 1;
    }

    const auto& desc = descriptions.front();
    std::cout << "[OK]   Discovered plugin:" << std::endl;
    std::cout << "       Name:         " << desc.name.toStdString() << std::endl;
    std::cout << "       Manufacturer: " << desc.manufacturerName.toStdString() << std::endl;
    std::cout << "       Version:      " << desc.version.toStdString() << std::endl;
    std::cout << "       UID:          " << desc.uniqueId << " / " << desc.createIdentifierString().toStdString() << std::endl;
    std::cout << "       Category:     " << desc.category.toStdString() << std::endl;

    constexpr double kSampleRate = 48000.0;
    constexpr int kBlockSize = 256;
    constexpr int kNumBlocks = 16;

    // Isolated temporary directory for RecoveryJournal validation (never touches user data)
    const auto tempDir = juce::File::getSpecialLocation(juce::File::tempDirectory)
                             .getChildFile("omnitube5_vst3_probe_"
                                           + juce::String::toHexString(juce::Random::getSystemRandom().nextInt64()));
    tempDir.createDirectory();
    omnitube::AppPaths probePaths(tempDir);
    omnitube::RecoveryJournal journal(probePaths);
    journal.beginSession();
    journal.beginCandidateAttempt("poc-scene-1", desc.name, desc.version, "loadPlugin");

    // 2. Instantiate Instance #1
    if (!host.loadPlugin(desc, kSampleRate, kBlockSize, err))
    {
        std::cerr << "[FAIL] Load instance #1: " << err.toStdString() << std::endl;
        tempDir.deleteRecursively();
        return 2;
    }

    std::cout << "[OK]   Instance #1 loaded @ " << kSampleRate << " Hz / " << kBlockSize << " samples" << std::endl;
    std::cout << "       Buses (in/out): " << host.getTotalNumInputChannels() << " / " << host.getTotalNumOutputChannels() << std::endl;
    std::cout << "       Latency:        " << host.getLatencySamples() << " samples" << std::endl;
    std::cout << "       Programs:       " << host.getNumPrograms()
              << " (current: '" << host.getCurrentProgramName().toStdString() << "')" << std::endl;
    std::cout << "       Parameters:     " << host.getParameterCount() << std::endl;

    // 3. Process synthetic 440 Hz DI signal through Instance #1
    journal.updateAttemptStage("processBlock");
    const auto run1 = runSyntheticDiBlocks(host, kSampleRate, kBlockSize, kNumBlocks);
    std::cout << std::fixed << std::setprecision(2);
    std::cout << "[OK]   Instance #1 DI pass: finite=" << (run1.allFinite ? "true" : "false")
              << ", avgRMS=" << omnitube::math::linearToDbfs(run1.avgRms) << " dBFS"
              << ", maxPeak=" << omnitube::math::linearToDbfs(run1.maxPeak) << " dBFS" << std::endl;

    if (!run1.allFinite)
    {
        std::cerr << "[FAIL] Non-finite samples produced by instance #1." << std::endl;
        host.unloadPlugin();
        tempDir.deleteRecursively();
        return 3;
    }

    // 4. Capture opaque VST3 state & validate via RecoveryJournal (§32.1)
    juce::MemoryBlock stateA;
    if (!host.captureState(stateA))
    {
        std::cerr << "[FAIL] getStateInformation returned empty state." << std::endl;
        host.unloadPlugin();
        tempDir.deleteRecursively();
        return 4;
    }

    const auto stateHash = omnitube::RecoveryJournal::computeSha256Hex(stateA);
    std::cout << "[OK]   Captured opaque VST3 state: " << stateA.getSize()
              << " bytes, SHA-256=" << stateHash.toStdString() << std::endl;

    omnitube::SceneSnapshotMetadata snapMeta;
    snapMeta.sceneId = "poc-scene-1";
    snapMeta.sceneName = "PoC Probe Scene";
    snapMeta.pluginId = desc.createIdentifierString();
    snapMeta.pluginManufacturer = desc.manufacturerName;
    snapMeta.pluginVersion = desc.version;

    if (!journal.saveCandidatePayload(snapMeta, stateA, err)
        || !journal.markCandidateValidated("poc-scene-1", kNumBlocks, run1.allFinite, err))
    {
        std::cerr << "[FAIL] RecoveryJournal validation: " << err.toStdString() << std::endl;
        host.unloadPlugin();
        tempDir.deleteRecursively();
        return 5;
    }

    // 5. Unload Instance #1 cleanly
    host.unloadPlugin();
    std::cout << "[OK]   Instance #1 unloaded cleanly." << std::endl;

    // 6. Reload state from RecoveryJournal into a brand new Instance #2
    juce::MemoryBlock persistedState;
    omnitube::SceneSnapshotMetadata persistedMeta;
    if (!journal.loadLastKnownGoodPayload(persistedState, persistedMeta, err))
    {
        std::cerr << "[FAIL] Reload from RecoveryJournal: " << err.toStdString() << std::endl;
        tempDir.deleteRecursively();
        return 6;
    }

    if (!host.loadPlugin(desc, kSampleRate, kBlockSize, err))
    {
        std::cerr << "[FAIL] Load instance #2: " << err.toStdString() << std::endl;
        tempDir.deleteRecursively();
        return 7;
    }

    if (!host.restoreState(persistedState, err))
    {
        std::cerr << "[FAIL] setStateInformation on instance #2: " << err.toStdString() << std::endl;
        host.unloadPlugin();
        tempDir.deleteRecursively();
        return 8;
    }

    const auto run2 = runSyntheticDiBlocks(host, kSampleRate, kBlockSize, kNumBlocks);
    const double rmsDeltaDb = std::abs(omnitube::math::linearToDbfs(run1.avgRms)
                                       - omnitube::math::linearToDbfs(run2.avgRms));
    std::cout << "[OK]   Instance #2 restored DI pass: finite=" << (run2.allFinite ? "true" : "false")
              << ", avgRMS=" << omnitube::math::linearToDbfs(run2.avgRms) << " dBFS"
              << ", maxPeak=" << omnitube::math::linearToDbfs(run2.maxPeak) << " dBFS"
              << ", deltaRMS=" << rmsDeltaDb << " dB" << std::endl;

    host.unloadPlugin();
    journal.endSessionCleanly();
    tempDir.deleteRecursively();

    if (!run2.allFinite)
    {
        std::cerr << "[FAIL] Non-finite samples produced by instance #2." << std::endl;
        return 9;
    }

    std::cout << "[PASS] Real VST3 Host PoC completed cleanly." << std::endl;
    return 0;
}
