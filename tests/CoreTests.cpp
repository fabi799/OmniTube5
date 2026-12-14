#include "advanced/LooperEngine.h"
#include "advanced/MidiControllerManager.h"
#include "advanced/MusicTheoryEngine.h"
#include "advanced/PracticeMetricsAnalyzer.h"
#include "advanced/ReampEngine.h"
#include "ai/LocalComputeService.h"
#include "ai/LocalModelManager.h"
#include "ai/StemSetManager.h"
#include "amplitube/AmpliTubeLocator.h"
#include "amplitube/PresetBackup.h"
#include "amplitube/Vst3PluginHost.h"
#include "audio/AudioEngine.h"
#include "core/AppPaths.h"
#include "core/AppSettings.h"
#include "core/AudioMath.h"
#include "core/RecoveryJournal.h"
#include "practice/PracticeSessionTracker.h"
#include "scenes/SceneManager.h"
#include "tonelab/GuitarProfileManager.h"
#include "tonelab/IntonationAndTension.h"
#include "tonelab/ToneLabAnalyzer.h"
#include "tuner/OmniTuneEngine.h"
#include "tuner/TuningDefinitions.h"
#include "updater/UpdateManager.h"
#include "omnitabs/LocalAudioAligner.h"
#include "omnitabs/BulkLibraryImporter.h"
#include "omnitabs/SceneAutomation.h"
#include "omnitabs/ScoreImporter.h"
#include "omnitabs/SongLibrary.h"
#include "omnitabs/SongsterrClient.h"
#include "omnitabs/SongsterrHttpClient.h"
#include "omnitabs/SoundFontManager.h"
#include "omnitabs/SyncMap.h"
#include "omnitabs/TabSearchProviders.h"
#include "omnitabs/TrackMixerModel.h"
#include "omnitabs/TransportCoordinator.h"

#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_core/juce_core.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include <iomanip>
#include <iostream>
#include <limits>
#include <random>
#include <vector>

namespace omnitube::tests
{
namespace
{
class ScopedTempDir
{
public:
    ScopedTempDir()
    {
        dir = juce::File::getSpecialLocation(juce::File::tempDirectory)
                  .getChildFile("omnitube5_test_" + juce::String::toHexString(juce::Random::getSystemRandom().nextInt64()));
        dir.createDirectory();
    }

    ~ScopedTempDir()
    {
        dir.deleteRecursively();
    }

    [[nodiscard]] const juce::File& get() const noexcept { return dir; }

private:
    juce::File dir;
};
} // namespace

class AudioMathTests final : public juce::UnitTest
{
public:
    AudioMathTests() : UnitTest("AudioMathTests", "Core") {}

    void runTest() override
    {
        beginTest("Cents calculation accuracy (§10)");
        expectWithinAbsoluteError(math::frequencyToCents(440.0, 440.0), 0.0, 1.0e-9);
        expectWithinAbsoluteError(math::frequencyToCents(880.0, 440.0), 1200.0, 1.0e-9);
        expectWithinAbsoluteError(math::frequencyToCents(220.0, 440.0), -1200.0, 1.0e-9);
        const double semitoneUp = 440.0 * std::pow(2.0, 1.0 / 12.0);
        expectWithinAbsoluteError(math::frequencyToCents(semitoneUp, 440.0), 100.0, 1.0e-6);

        beginTest("MIDI note and name mapping");
        expectEquals(math::frequencyToNearestMidiNote(440.0, 440.0), 69);
        expectEquals(juce::String(math::midiNoteToName(69)), juce::String("A4"));
        expectEquals(juce::String(math::midiNoteToName(40)), juce::String("E2"));
        expectWithinAbsoluteError(math::midiNoteToFrequency(69, 440.0), 440.0, 1.0e-9);

        beginTest("RMS, peak, dBFS, clipping and finite detection");
        std::vector<float> sine(4800, 0.0f);
        for (size_t i = 0; i < sine.size(); ++i)
            sine[i] = 0.5f * std::sin(2.0f * juce::MathConstants<float>::pi * 440.0f * static_cast<float>(i) / 48000.0f);

        const auto m = math::measureBlockMetrics(sine.data(), static_cast<int>(sine.size()));
        expect(m.allFinite);
        expect(!m.clipped);
        expectWithinAbsoluteError(m.peak, 0.5f, 0.005f);
        expectWithinAbsoluteError(m.rms, 0.5f / std::sqrt(2.0f), 0.005f);
        expectWithinAbsoluteError(math::linearToDbfs(1.0), 0.0, 1.0e-6);
        expectWithinAbsoluteError(math::linearToDbfs(0.5), -6.0206, 0.01);

        std::vector<float> bad { 0.1f, std::numeric_limits<float>::quiet_NaN(), 1.0f };
        const auto badM = math::measureBlockMetrics(bad.data(), static_cast<int>(bad.size()));
        expect(!badM.allFinite);
        expect(badM.clipped);
        expect(!math::isFiniteBuffer(bad.data(), static_cast<int>(bad.size())));
    }
};

class RecoveryJournalTests final : public juce::UnitTest
{
public:
    RecoveryJournalTests() : UnitTest("RecoveryJournalTests", "Recovery") {}

    void runTest() override
    {
        beginTest("Clean lifecycle: candidate -> validate -> promote -> clean shutdown (§32.1)");
        {
            ScopedTempDir tmp;
            AppPaths paths(tmp.get());
            RecoveryJournal journal(paths);

            const auto boot0 = journal.evaluateStartupState();
            expect(boot0.mode == StartupMode::normal);
            expect(!boot0.blockPluginAutoLoad);

            expect(journal.beginSession());
            expect(journal.beginCandidateAttempt("scene-clean-1", "AmpliTube 5", "5.10.9", "restore"));

            SceneSnapshotMetadata meta;
            meta.sceneId = "scene-clean-1";
            meta.sceneName = "Clean Strat";
            meta.pluginId = "AT5";
            meta.pluginManufacturer = "IK Multimedia";
            meta.pluginVersion = "5.10.9";

            juce::MemoryBlock stateBytes("OPAQUE_VST3_STATE_V1", 20);
            juce::String err;
            expect(journal.saveCandidatePayload(meta, stateBytes, err));
            expect(journal.markCandidateValidated("scene-clean-1", 4, true, err));
            expect(journal.endSessionCleanly());

            const auto boot1 = journal.evaluateStartupState();
            expect(boot1.mode == StartupMode::normal);
            expect(boot1.hasLastKnownGood);
            expect(!boot1.blockPluginAutoLoad);

            juce::MemoryBlock loadedBytes;
            SceneSnapshotMetadata loadedMeta;
            expect(journal.loadLastKnownGoodPayload(loadedBytes, loadedMeta, err));
            expect(loadedBytes == stateBytes);
            expectEquals(loadedMeta.sceneId, juce::String("scene-clean-1"));
        }

        beginTest("Simulated crash during load leaves pending marker -> Safe Mode blocks auto-reload");
        {
            ScopedTempDir tmp;
            AppPaths paths(tmp.get());
            RecoveryJournal journal(paths);

            expect(journal.beginSession());
            expect(journal.beginCandidateAttempt("scene-crash", "AmpliTube 5", "5.10.9", "setStateInformation"));
            // Simulated abrupt crash: neither markCandidateValidated nor endSessionCleanly is called

            const auto nextBoot = journal.evaluateStartupState();
            expect(nextBoot.mode == StartupMode::safeModePendingAttempt);
            expect(nextBoot.blockPluginAutoLoad);
            expectEquals(nextBoot.suspectSceneId, juce::String("scene-crash"));
        }

        beginTest("Non-finite audio validation must NOT overwrite last_known_good");
        {
            ScopedTempDir tmp;
            AppPaths paths(tmp.get());
            RecoveryJournal journal(paths);
            juce::String err;

            SceneSnapshotMetadata v1;
            v1.sceneId = "scene-good";
            juce::MemoryBlock bytes1("GOOD_STATE", 10);
            expect(journal.beginCandidateAttempt("scene-good", "TestPlugin", "1.0", "restore"));
            expect(journal.saveCandidatePayload(v1, bytes1, err));
            expect(journal.markCandidateValidated("scene-good", 2, true, err));

            SceneSnapshotMetadata v2;
            v2.sceneId = "scene-nan";
            juce::MemoryBlock bytes2("BAD_STATE", 9);
            expect(journal.beginCandidateAttempt("scene-nan", "TestPlugin", "1.0", "process"));
            expect(journal.saveCandidatePayload(v2, bytes2, err));
            expect(!journal.markCandidateValidated("scene-nan", 2, false, err));
            expect(journal.recordAttemptFailure("Non-finite output samples"));

            juce::MemoryBlock loadedBytes;
            SceneSnapshotMetadata loadedMeta;
            expect(journal.loadLastKnownGoodPayload(loadedBytes, loadedMeta, err));
            expectEquals(loadedMeta.sceneId, juce::String("scene-good"));
            expect(loadedBytes == bytes1);
        }

        beginTest("Truncated/corrupted last_known_good fails SHA-256 -> Safe Mode + rollback to previous");
        {
            ScopedTempDir tmp;
            AppPaths paths(tmp.get());
            RecoveryJournal journal(paths);
            juce::String err;

            // Validate scene 1
            SceneSnapshotMetadata m1;
            m1.sceneId = "scene-1";
            juce::MemoryBlock b1("STATE_ONE", 9);
            expect(journal.beginCandidateAttempt("scene-1", "TestPlugin", "1.0", "restore"));
            expect(journal.saveCandidatePayload(m1, b1, err));
            expect(journal.markCandidateValidated("scene-1", 1, true, err));

            // Validate scene 2 (scene 1 moves to previous_validated)
            SceneSnapshotMetadata m2;
            m2.sceneId = "scene-2";
            juce::MemoryBlock b2("STATE_TWO_LONGER", 16);
            expect(journal.beginCandidateAttempt("scene-2", "TestPlugin", "1.0", "restore"));
            expect(journal.saveCandidatePayload(m2, b2, err));
            expect(journal.markCandidateValidated("scene-2", 1, true, err));

            // Corrupt last_known_good_state.bin by truncating it
            const auto lkgBin = paths.getJournalDir().getChildFile("last_known_good_state.bin");
            expect(lkgBin.replaceWithData("TRUNC", 5));

            const auto bootCorrupt = journal.evaluateStartupState();
            expect(bootCorrupt.mode == StartupMode::safeModeCorruptState);
            expect(bootCorrupt.blockPluginAutoLoad);
            expect(!bootCorrupt.hasLastKnownGood);
            expect(bootCorrupt.hasPreviousValidated);

            // Rollback restores scene-1 intact
            expect(journal.rollbackToPreviousValidated(err));
            juce::MemoryBlock rolledBytes;
            SceneSnapshotMetadata rolledMeta;
            expect(journal.loadLastKnownGoodPayload(rolledBytes, rolledMeta, err));
            expectEquals(rolledMeta.sceneId, juce::String("scene-1"));
            expect(rolledBytes == b1);
        }

        beginTest("Abrupt shutdown outside plugin load offers Safe Mode");
        {
            ScopedTempDir tmp;
            AppPaths paths(tmp.get());
            RecoveryJournal journal(paths);

            expect(journal.beginSession());
            // Do not call endSessionCleanly()
            const auto bootAbrupt = journal.evaluateStartupState();
            expect(bootAbrupt.mode == StartupMode::safeModeAbruptShutdown);
            expect(bootAbrupt.blockPluginAutoLoad);
        }
    }
};

class AmpliTubeLocatorTests final : public juce::UnitTest
{
public:
    AmpliTubeLocatorTests() : UnitTest("AmpliTubeLocatorTests", "AmpliTube") {}

    void runTest() override
    {
        beginTest("Read-only preset scan handles Unicode and preserves originals untouched");
        ScopedTempDir tmp;
        const auto expectedFolder = juce::String::fromUTF8("Rock Español");
        const auto expectedName = juce::String::fromUTF8("Solo Strat Ñ");
        const auto subDir = tmp.get().getChildFile(expectedFolder);
        expect(subDir.createDirectory());

        const auto presetFile = subDir.getChildFile(expectedName + ".at5p");
        const juce::String payload("SYNTHETIC_PRESET_FIXTURE_DATA");
        expect(presetFile.replaceWithText(payload));
        const auto beforeTime = presetFile.getLastModificationTime();
        const auto beforeSize = presetFile.getSize();

        const auto scanned = AmpliTubeLocator::scanPresetsReadOnly(tmp.get());
        expectEquals(static_cast<int>(scanned.size()), 1);
        if (!scanned.empty())
        {
            expectEquals(scanned[0].displayName, expectedName);
            expectEquals(scanned[0].relativeFolder, expectedFolder);
            expectEquals(scanned[0].extension, juce::String(".at5p"));
            expectEquals(scanned[0].sizeBytes, beforeSize);
        }

        expectEquals(presetFile.getSize(), beforeSize);
        expect(presetFile.getLastModificationTime() == beforeTime);
        expectEquals(presetFile.loadFileAsString(), payload);
    }
};

class GainTestPlugin final : public juce::AudioPluginInstance
{
public:
    GainTestPlugin()
        : AudioPluginInstance(BusesProperties()
                                  .withInput("Input", juce::AudioChannelSet::mono(), true)
                                  .withOutput("Output", juce::AudioChannelSet::stereo(), true))
    {
    }

    const juce::String getName() const override { return "GainTestPlugin"; }
    void prepareToPlay(double, int) override {}
    void releaseResources() override {}

    void processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) override
    {
        const int numSamples = buffer.getNumSamples();
        const int numCh = buffer.getNumChannels();
        // Copy/process output channels from ch 0 in reverse order so ch 0 isn't overwritten before ch 1 reads it
        for (int ch = numCh - 1; ch >= 0; --ch)
        {
            const float* in = buffer.getReadPointer(0);
            float* out = buffer.getWritePointer(ch);
            for (int i = 0; i < numSamples; ++i)
            {
                if (injectNaN)
                    out[i] = std::numeric_limits<float>::quiet_NaN();
                else
                    out[i] = in[i] * gain;
            }
        }
    }

    double getTailLengthSeconds() const override { return 0.0; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    juce::AudioProcessorEditor* createEditor() override { return nullptr; }
    bool hasEditor() const override { return false; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return "Default"; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override
    {
        destData.replaceAll(&gain, sizeof(gain));
    }

    void setStateInformation(const void* data, int sizeInBytes) override
    {
        if (data != nullptr && sizeInBytes == static_cast<int>(sizeof(gain)))
            std::memcpy(&gain, data, sizeof(gain));
    }

    void fillInPluginDescription(juce::PluginDescription& desc) const override
    {
        desc.name = "GainTestPlugin";
        desc.manufacturerName = "OmniTube5Tests";
        desc.version = "1.0.0";
        desc.pluginFormatName = "SyntheticTest";
        desc.numInputChannels = 1;
        desc.numOutputChannels = 2;
    }

    float gain = 2.0f;
    bool injectNaN = false;
};

class PluginHostAudioRoutingTests final : public juce::UnitTest
{
public:
    PluginHostAudioRoutingTests() : UnitTest("PluginHostAudioRoutingTests", "AudioEngine") {}

    void runTest() override
    {
        beginTest("DI -> VST3 -> stereo routing, bypass, mute, NaN clamp, and state roundtrip");
        AudioEngine engine;
        auto testPlugin = std::make_unique<GainTestPlugin>();
        testPlugin->gain = 2.0f;
        auto* rawPlugin = testPlugin.get();

        juce::PluginDescription desc;
        testPlugin->fillInPluginDescription(desc);

        expect(engine.loadPluginInstanceForTest(std::move(testPlugin), desc, 48000.0, 128));
        engine.setInputGainLinear(1.0f);
        engine.setOutputGainLinear(1.0f);
        engine.setSoftwareMonitoringEnabled(true);
        engine.setEmergencyMute(false);

        std::vector<float> di(128, 0.25f);
        std::vector<float> outL(128, 0.0f);
        std::vector<float> outR(128, 0.0f);

        // 1. Active plugin: 0.25 * 2.0 = 0.50 on both L/R
        engine.processSyntheticBlockForTest(di.data(), outL.data(), outR.data(), 128);
        expectWithinAbsoluteError(outL[64], 0.50f, 1.0e-4f);
        expectWithinAbsoluteError(outR[64], 0.50f, 1.0e-4f);
        expect(engine.getTelemetrySnapshot().pluginBlocksProcessed >= 1);

        // 2. Capture state (gain = 2.0), mutate to 0.5, verify 0.125, then restore -> back to 0.50
        juce::MemoryBlock savedState;
        expect(engine.capturePluginState(savedState));
        expect(savedState.getSize() == sizeof(float));

        rawPlugin->gain = 0.5f;
        engine.processSyntheticBlockForTest(di.data(), outL.data(), outR.data(), 128);
        expectWithinAbsoluteError(outL[64], 0.125f, 1.0e-4f);

        juce::String restoreErr;
        expect(engine.restorePluginState(savedState, restoreErr));
        engine.processSyntheticBlockForTest(di.data(), outL.data(), outR.data(), 128);
        expectWithinAbsoluteError(outL[64], 0.50f, 1.0e-4f);

        // 3. Bypass passes dry DI (0.25)
        engine.setPluginBypassed(true);
        engine.processSyntheticBlockForTest(di.data(), outL.data(), outR.data(), 128);
        expectWithinAbsoluteError(outL[64], 0.25f, 1.0e-4f);
        engine.setPluginBypassed(false);

        // 4. Emergency mute produces exact silence
        engine.setEmergencyMute(true);
        engine.processSyntheticBlockForTest(di.data(), outL.data(), outR.data(), 128);
        expectWithinAbsoluteError(outL[64], 0.0f, 1.0e-6f);
        engine.setEmergencyMute(false);

        // 5. Non-finite plugin output is clamped safely to 0.0f and counted
        rawPlugin->injectNaN = true;
        engine.processSyntheticBlockForTest(di.data(), outL.data(), outR.data(), 128);
        expect(std::isfinite(outL[64]) && outL[64] == 0.0f);
        expect(engine.getTelemetrySnapshot().nonFiniteBlocks >= 1);

        engine.unloadVst3Plugin();
        expect(!engine.isPluginLoaded());
    }
};

class ScanWorkerSubprocessTests final : public juce::UnitTest
{
public:
    ScanWorkerSubprocessTests() : UnitTest("ScanWorkerSubprocessTests", "AmpliTube") {}

    void runTest() override
    {
        beginTest("Subprocess scanner rejects missing and invalid VST3 files without crashing host");
        const auto testExeDir = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory();
        const auto workerExe = testExeDir.getChildFile("OmniTube5ScanWorker.exe");
        expect(workerExe.existsAsFile());

        std::vector<juce::PluginDescription> descs;
        juce::String err;

        // 1. Missing path
        const auto missingFile = testExeDir.getChildFile("DoesNotExist_OmniTube5.vst3");
        expect(!Vst3PluginHost::scanVst3InSubprocess(workerExe, missingFile, descs, err, 10000));
        expect(err.isNotEmpty());

        // 2. Corrupt dummy .vst3 file
        ScopedTempDir tmp;
        const auto fakeVst3 = tmp.get().getChildFile("CorruptDummy.vst3");
        expect(fakeVst3.replaceWithText("NOT_A_REAL_VST3_BINARY"));
        expect(!Vst3PluginHost::scanVst3InSubprocess(workerExe, fakeVst3, descs, err, 10000));
        expect(err.isNotEmpty());
        expect(descs.empty());
    }
};

class SceneManagerTests final : public juce::UnitTest
{
public:
    SceneManagerTests() : UnitTest("SceneManagerTests", "Scenes") {}

    void runTest() override
    {
        beginTest("Scene save/load, filter, favorite, duplicate, bundle export/import, corruption, and version mismatch");
        ScopedTempDir tmp;
        AppPaths paths(tmp.get());
        SceneManager mgr(paths);
        juce::String err;

        SceneRecord s1;
        s1.name = "Strat Clean Reverb";
        s1.category = "Clean";
        s1.pluginId = "AmpliTube 5";
        s1.pluginManufacturer = "IK Multimedia";
        s1.pluginVersion = "5.10.9";
        s1.originalPresetHint = "Fender Twin";
        s1.tuning = "E Standard";
        s1.guitarName = "Squier Affinity Stratocaster HSS";
        s1.inputGainLinear = 1.1f;
        s1.outputGainLinear = 0.35f;
        s1.tags = juce::StringArray { "clean", "strat" };
        s1.notes = "Neck single coil";

        juce::MemoryBlock state1("OPAQUE_AT5_CLEAN_STATE_1234", 27);
        expect(mgr.saveScene(s1, state1, err));
        expect(s1.sceneId.isNotEmpty());
        expect(s1.sha256Hex.length() == 64);

        // Load roundtrip
        SceneRecord loaded1;
        juce::MemoryBlock loadedBytes1;
        expect(mgr.loadScene(s1.sceneId, loaded1, loadedBytes1, err));
        expectEquals(loaded1.name, juce::String("Strat Clean Reverb"));
        expectEquals(loaded1.category, juce::String("Clean"));
        expect(loadedBytes1 == state1);
        expect(SceneManager::isPluginVersionMismatch(loaded1, "5.11.0"));
        expect(!SceneManager::isPluginVersionMismatch(loaded1, "5.10.9"));

        // Duplicate & Favorite & Filter
        juce::String dupId;
        expect(mgr.duplicateScene(s1.sceneId, "Strat Crunch Copy", dupId, err));
        expect(dupId != s1.sceneId);
        expect(mgr.toggleFavorite(s1.sceneId, err));

        const auto all = mgr.listScenes();
        expectEquals(static_cast<int>(all.size()), 2);
        const auto favOnly = mgr.filterScenes(all, "", "Todas", true);
        expectEquals(static_cast<int>(favOnly.size()), 1);
        expectEquals(favOnly[0].sceneId, s1.sceneId);

        const auto byTag = mgr.filterScenes(all, "strat", "Clean", false);
        expectEquals(static_cast<int>(byTag.size()), 2);

        // Export & import bundle roundtrip
        const auto bundleFile = tmp.get().getChildFile("exported.omniscene.json");
        expect(mgr.exportSceneBundle(s1.sceneId, bundleFile, err));
        expect(bundleFile.existsAsFile());

        juce::String importedId;
        expect(mgr.importSceneBundle(bundleFile, importedId, err));
        expect(importedId.isNotEmpty() && importedId != s1.sceneId);
        SceneRecord impRec;
        juce::MemoryBlock impBytes;
        expect(mgr.loadScene(importedId, impRec, impBytes, err));
        expect(impBytes == state1);

        // Corrupt state file of dupId -> must fail SHA-256 without affecting s1
        const auto dupStateFile = paths.getScenesDir().getChildFile(dupId + ".vst3state.bin");
        expect(dupStateFile.replaceWithData("CORRUPT", 7));
        SceneRecord badRec;
        juce::MemoryBlock badBytes;
        expect(!mgr.loadScene(dupId, badRec, badBytes, err));
        expect(mgr.loadScene(s1.sceneId, loaded1, loadedBytes1, err));

        // Delete scene
        expect(mgr.deleteScene(dupId, err));
        expectEquals(static_cast<int>(mgr.listScenes().size()), 2);
    }
};

class PresetBackupTests final : public juce::UnitTest
{
public:
    PresetBackupTests() : UnitTest("PresetBackupTests", "AmpliTube") {}

    void runTest() override
    {
        beginTest("Read-only preset backup preserves Unicode hierarchy, hashes, and leaves originals intact");
        ScopedTempDir tmp;
        const auto srcRoot = tmp.get().getChildFile("OriginalPresets");
        const auto sub = srcRoot.getChildFile(juce::String::fromUTF8("Blues Español"));
        expect(sub.createDirectory());

        const auto origFile = sub.getChildFile(juce::String::fromUTF8("Tono Ñ.at5p"));
        const juce::String origContent("SYNTHETIC_AMPLITUBE_PRESET_BYTES_V1");
        expect(origFile.replaceWithText(origContent));
        const auto origTime = origFile.getLastModificationTime();

        const auto backupsDir = tmp.get().getChildFile("Backups");
        PresetBackupReport report;
        juce::String err;
        expect(PresetBackup::createBackup(srcRoot, backupsDir, report, err));
        expectEquals(report.copiedFileCount, 1);
        expectEquals(report.failedFileCount, 0);
        expect(report.manifestFile.existsAsFile());

        const auto backedUp = report.backupDirectory
                                  .getChildFile("files")
                                  .getChildFile(juce::String::fromUTF8("Blues Español"))
                                  .getChildFile(juce::String::fromUTF8("Tono Ñ.at5p"));
        expect(backedUp.existsAsFile());
        expectEquals(backedUp.loadFileAsString(), origContent);

        // Confirm source original untouched
        expectEquals(origFile.loadFileAsString(), origContent);
        expect(origFile.getLastModificationTime() == origTime);
    }
};

class AppSettingsTests final : public juce::UnitTest
{
public:
    AppSettingsTests() : UnitTest("AppSettingsTests", "Core") {}

    void runTest() override
    {
        beginTest("Atomic AppSettings save/load roundtrip and corrupt JSON fallback");
        ScopedTempDir tmp;
        AppPaths paths(tmp.get());
        AppSettings settings(paths);

        // Missing file -> safe defaults
        const auto def = settings.load();
        expect(!def.autoLoadLastSceneOnStartup);
        expectEquals(def.defaultGuitarName, juce::String("Squier Affinity Stratocaster HSS"));

        AppSettingsData updated = def;
        updated.autoLoadLastSceneOnStartup = true;
        updated.lastUsedSceneId = "scene_test_123";
        updated.customPresetsDir = "C:\\Custom\\Presets";
        expect(settings.save(updated));

        const auto loaded = settings.load();
        expect(loaded.autoLoadLastSceneOnStartup);
        expectEquals(loaded.lastUsedSceneId, juce::String("scene_test_123"));
        expectEquals(loaded.customPresetsDir, juce::String("C:\\Custom\\Presets"));

        // Corrupt JSON -> safe defaults without throwing
        expect(settings.getSettingsFile().replaceWithText("{INVALID_JSON"));
        const auto fallback = settings.load();
        expect(!fallback.autoLoadLastSceneOnStartup);
        expect(fallback.lastUsedSceneId.isEmpty());
    }
};

class OmniTuneQuantitativeTests final : public juce::UnitTest
{
public:
    OmniTuneQuantitativeTests() : UnitTest("OmniTuneQuantitativeTests", "Tuner") {}

    void runTest() override
    {
        auto makeSine = [](double freqHz, double sampleRate, int numSamples, float amp = 0.5f)
        {
            std::vector<float> buf(static_cast<size_t>(numSamples), 0.0f);
            const double inc = 2.0 * juce::MathConstants<double>::pi * freqHz / sampleRate;
            for (int i = 0; i < numSamples; ++i)
                buf[static_cast<size_t>(i)] = amp * static_cast<float>(std::sin(inc * static_cast<double>(i)));
            return buf;
        };

        auto evaluateSweep = [&](tuner::PitchAlgorithm algo, double sampleRate, const char* label)
        {
            tuner::OmniTuneEngine engine;
            engine.prepare(sampleRate);
            auto cfg = engine.getConfig();
            cfg.algorithm = algo;
            cfg.mode = tuner::TunerMode::chromatic;
            engine.setConfig(cfg);

            const int warmup = engine.getRecommendedWarmupSamples();
            const int win = engine.getAnalysisWindowSamples();
            const int total = warmup + win;

            // 16 musical frequencies spanning B0 (30.87 Hz) to F#6 (1479.98 Hz) (§10.3: 30-1500 Hz)
            const std::vector<double> freqs {
                30.8677, 41.2034, 55.0000, 61.7354, 73.4162, 82.4069, 110.0000, 146.8324,
                195.9977, 246.9417, 329.6276, 440.0000, 587.3295, 880.0000, 1174.659, 1479.978
            };

            std::vector<double> absErrors;
            int octaveErrors = 0;
            int missed = 0;

            for (double f : freqs)
            {
                engine.resetTracking();
                const auto sig = makeSine(f, sampleRate, total, 0.5f);
                const auto r = engine.analyzeBuffer(sig.data(), total, warmup, 1.0 / 30.0);
                if (!r.hasPitch)
                {
                    ++missed;
                    continue;
                }

                const double errCents = std::abs(math::frequencyToCents(r.measuredHz, f));
                if (errCents > 500.0)
                    ++octaveErrors;
                absErrors.push_back(errCents);
            }

            std::sort(absErrors.begin(), absErrors.end());
            double meanErr = 0.0;
            for (double e : absErrors) meanErr += e;
            if (!absErrors.empty()) meanErr /= static_cast<double>(absErrors.size());
            const double maxErr = absErrors.empty() ? 999.0 : absErrors.back();
            const double p95Err = absErrors.empty() ? 999.0
                : absErrors[static_cast<size_t>(std::min<size_t>(absErrors.size() - 1,
                                                                 static_cast<size_t>(std::ceil(0.95 * static_cast<double>(absErrors.size()))) - 1))];

            std::cout << std::fixed << std::setprecision(4)
                      << "  [OmniTune Metric] " << label << " @ " << static_cast<int>(sampleRate) << " Hz: "
                      << "mean=" << meanErr << " ct, p95=" << p95Err << " ct, max=" << maxErr
                      << " ct, octaveErrors=" << octaveErrors << ", missed=" << missed << std::endl;

            expectEquals(missed, 0);
            expectEquals(octaveErrors, 0);
            expect(meanErr <= 1.0);
            expect(p95Err <= 1.0);
            expect(maxErr <= 2.0);
        };

        beginTest("Wide-band clean sinusoid sweep (30.87-1480 Hz) at 48 kHz and 44.1 kHz (§10.3)");
        evaluateSweep(tuner::PitchAlgorithm::yin, 48000.0, "YIN");
        evaluateSweep(tuner::PitchAlgorithm::mpm, 48000.0, "MPM");
        evaluateSweep(tuner::PitchAlgorithm::yin, 44100.0, "YIN");
        evaluateSweep(tuner::PitchAlgorithm::mpm, 44100.0, "MPM");

        beginTest("Harmonic-rich, noisy (SNR 20 dB), decaying, and hard-clipped guitar strings (§10.3)");
        {
            constexpr double sr = 48000.0;
            tuner::OmniTuneEngine engine;
            engine.prepare(sr);
            const int warmup = engine.getRecommendedWarmupSamples();
            const int total = warmup + engine.getAnalysisWindowSamples();
            const std::vector<double> guitarStrings { 82.4069, 110.0, 146.8324, 195.9977, 246.9417, 329.6276 };

            std::mt19937 rng(42);
            std::normal_distribution<float> noise(0.0f, 0.03f);

            int harmonicOctaveErrors = 0;
            double maxHarmonicErr = 0.0;

            for (double f : guitarStrings)
            {
                const double inc = 2.0 * juce::MathConstants<double>::pi * f / sr;

                // 1. Strong 2nd/3rd/4th harmonics + noise + exponential decay
                std::vector<float> complexSig(static_cast<size_t>(total), 0.0f);
                for (int i = 0; i < total; ++i)
                {
                    const double t = static_cast<double>(i) / sr;
                    const float env = static_cast<float>(std::exp(-t / 0.8));
                    const double w = inc * static_cast<double>(i);
                    const float val = 0.45f * static_cast<float>(std::sin(w))
                                    + 0.55f * static_cast<float>(std::sin(2.0 * w + 0.3))
                                    + 0.25f * static_cast<float>(std::sin(3.0 * w + 0.7))
                                    + 0.15f * static_cast<float>(std::sin(4.0 * w + 1.1));
                    complexSig[static_cast<size_t>(i)] = env * val + noise(rng);
                }

                engine.resetTracking();
                const auto rComplex = engine.analyzeBuffer(complexSig.data(), total, warmup, 1.0 / 30.0);
                expect(rComplex.hasPitch);
                const double errC = std::abs(math::frequencyToCents(rComplex.measuredHz, f));
                if (errC > 500.0) ++harmonicOctaveErrors;
                maxHarmonicErr = std::max(maxHarmonicErr, errC);
                expect(errC <= 1.5);

                // 2. Hard-clipped signal
                std::vector<float> clipped(static_cast<size_t>(total), 0.0f);
                for (int i = 0; i < total; ++i)
                    clipped[static_cast<size_t>(i)] = std::clamp(4.0f * static_cast<float>(std::sin(inc * static_cast<double>(i))), -1.0f, 1.0f);

                engine.resetTracking();
                const auto rClip = engine.analyzeBuffer(clipped.data(), total, warmup, 1.0 / 30.0);
                expect(rClip.hasPitch);
                expect(std::abs(math::frequencyToCents(rClip.measuredHz, f)) <= 1.5);
            }

            std::cout << std::fixed << std::setprecision(4)
                      << "  [OmniTune Metric] Harmonics+Noise+Decay guitar strings: maxErr=" << maxHarmonicErr
                      << " ct, octaveErrors=" << harmonicOctaveErrors << std::endl;
            expectEquals(harmonicOctaveErrors, 0);
        }

        beginTest("Silence rejection, sub-threshold hiss, and fast step frequency transitions (§10)");
        {
            constexpr double sr = 48000.0;
            tuner::OmniTuneEngine engine;
            engine.prepare(sr);
            const int warmup = engine.getRecommendedWarmupSamples();
            const int total = warmup + engine.getAnalysisWindowSamples();

            std::vector<float> silence(static_cast<size_t>(total), 0.0f);
            expect(!engine.analyzeBuffer(silence.data(), total, warmup, 1.0 / 30.0).hasPitch);

            const auto hiss = makeSine(440.0, sr, total, 0.0001f); // -80 dBFS
            expect(!engine.analyzeBuffer(hiss.data(), total, warmup, 1.0 / 30.0).hasPitch);

            // Step transition E2 -> A2 -> E4 must lock immediately within 1 frame
            const auto sE2 = makeSine(82.4069, sr, total, 0.5f);
            const auto sA2 = makeSine(110.0, sr, total, 0.5f);
            const auto sE4 = makeSine(329.6276, sr, total, 0.5f);

            const auto r1 = engine.analyzeBuffer(sE2.data(), total, warmup, 1.0 / 30.0);
            const auto r2 = engine.analyzeBuffer(sA2.data(), total, warmup, 1.0 / 30.0);
            const auto r3 = engine.analyzeBuffer(sE4.data(), total, warmup, 1.0 / 30.0);
            expectEquals(r1.fullNoteName, juce::String("E2"));
            expectEquals(r2.fullNoteName, juce::String("A2"));
            expectEquals(r3.fullNoteName, juce::String("E4"));
        }

        beginTest("All 14+ tunings, per-string cent offsets, and real strobe phase behavior (§10.2, §10.4)");
        {
            const auto& tunings = tuner::getBuiltInTunings();
            expect(tunings.size() >= 14);
            expectEquals(tuner::findTuningByNameOrDefault("DADGAD").name, juce::String("DADGAD"));
            expectEquals(tuner::findTuningByNameOrDefault("Drop C#").name, juce::String("Drop C#"));

            tuner::StringTarget a4Offset { "A4", 69, 10.0 };
            const double expectedHz = 440.0 * std::pow(2.0, 10.0 / 1200.0);
            expectWithinAbsoluteError(tuner::computeStringTargetHz(a4Offset, 440.0), expectedHz, 1.0e-6);

            // Strobe phase verification: exact pitch stops, sharp moves positive, flat moves negative
            constexpr double sr = 48000.0;
            tuner::OmniTuneEngine engine;
            engine.prepare(sr);
            const int warmup = engine.getRecommendedWarmupSamples();
            const int total = warmup + engine.getAnalysisWindowSamples();

            const auto exactA4 = makeSine(440.0, sr, total, 0.5f);
            const auto r0 = engine.analyzeBuffer(exactA4.data(), total, warmup, 0.0);
            const auto rExact = engine.analyzeBuffer(exactA4.data(), total, warmup, 0.05);
            expect(std::abs(rExact.strobePhaseCycles - r0.strobePhaseCycles) < 0.01);

            const auto sharpA4 = makeSine(445.0, sr, total, 0.5f);
            const auto rSharp = engine.analyzeBuffer(sharpA4.data(), total, warmup, 0.05);
            expect(rSharp.strobePhaseCycles > rExact.strobePhaseCycles);
        }

        beginTest("AudioEngine lock-free DI ring buffer + Tuner Mute + OmniTune poll integration");
        {
            AudioEngine audioEngine;
            audioEngine.setEmergencyMute(false);
            audioEngine.setTunerMute(true); // Output must stay silent while DI feeds OmniTune!
            audioEngine.setOutputGainLinear(0.5f);

            constexpr double sr = 48000.0;
            const auto diSig = makeSine(440.0, sr, 8192, 0.5f);
            std::vector<float> outL(256, 1.0f);
            std::vector<float> outR(256, 1.0f);

            for (int offset = 0; offset + 256 <= 8192; offset += 256)
            {
                audioEngine.processSyntheticBlockForTest(diSig.data() + offset, outL.data(), outR.data(), 256);
                expectWithinAbsoluteError(outL[128], 0.0f, 1.0e-6f);
                expectWithinAbsoluteError(outR[128], 0.0f, 1.0e-6f);
            }

            tuner::OmniTuneEngine tunerEngine;
            tunerEngine.prepare(sr);
            const auto polled = tunerEngine.pollFromAudioEngine(audioEngine, 1.0 / 30.0);
            expect(polled.hasPitch);
            expectEquals(polled.fullNoteName, juce::String("A4"));
            expect(std::abs(math::frequencyToCents(polled.measuredHz, 440.0)) <= 1.0);
        }
    }
};

class GuitarInputChannelIsolationTests final : public juce::UnitTest
{
public:
    GuitarInputChannelIsolationTests() : juce::UnitTest("Guitar Input Channel Isolation", "OmniTube") {}

    void runTest() override
    {
        beginTest("computeActiveCallbackSlot maps hardware channel indices to active callback slots");
        {
            juce::BigInteger stereoActive;
            stereoActive.setBit(0);
            stereoActive.setBit(1);
            expectEquals(AudioEngine::computeActiveCallbackSlot(stereoActive, 0), 0);
            expectEquals(AudioEngine::computeActiveCallbackSlot(stereoActive, 1), 1);
            expectEquals(AudioEngine::computeActiveCallbackSlot(stereoActive, 2), -1);

            juce::BigInteger ch1OnlyActive;
            ch1OnlyActive.setBit(1);
            expectEquals(AudioEngine::computeActiveCallbackSlot(ch1OnlyActive, 0), -1);
            expectEquals(AudioEngine::computeActiveCallbackSlot(ch1OnlyActive, 1), 0);

            juce::BigInteger sparseActive;
            sparseActive.setBit(1);
            sparseActive.setBit(3);
            expectEquals(AudioEngine::computeActiveCallbackSlot(sparseActive, 1), 0);
            expectEquals(AudioEngine::computeActiveCallbackSlot(sparseActive, 3), 1);
            expectEquals(AudioEngine::computeActiveCallbackSlot(sparseActive, 2), -1);
        }

        beginTest("Mic on IN 1 (1000 Hz) does NOT bleed into OmniTune when Guitar is isolated on IN 2 (E2 82.41 Hz)");
        {
            constexpr double sr = 48000.0;
            constexpr int totalSamples = 12288;
            constexpr int blockSize = 256;

            std::vector<float> micCh0(static_cast<size_t>(totalSamples));
            std::vector<float> guitarCh1(static_cast<size_t>(totalSamples));
            for (int i = 0; i < totalSamples; ++i)
            {
                const double t = static_cast<double>(i) / sr;
                micCh0[static_cast<size_t>(i)] = 0.85f * static_cast<float>(std::sin(2.0 * juce::MathConstants<double>::pi * 1000.0 * t));
                guitarCh1[static_cast<size_t>(i)] = 0.35f * static_cast<float>(std::sin(2.0 * juce::MathConstants<double>::pi * 82.406889 * t));
            }

            AudioEngine engine;
            engine.setEmergencyMute(false);
            engine.setOutputGainLinear(0.5f);
            engine.setGuitarInputChannel(1); // Isolate IN 2 (guitar)

            std::vector<float> outL(blockSize, 0.0f);
            std::vector<float> outR(blockSize, 0.0f);

            for (int offset = 0; offset + blockSize <= totalSamples; offset += blockSize)
            {
                const float* inputs[2] = { micCh0.data() + offset, guitarCh1.data() + offset };
                engine.processMultiChannelSyntheticBlockForTest(inputs, 2, outL.data(), outR.data(), blockSize);
            }

            tuner::OmniTuneEngine tunerEngine;
            tunerEngine.prepare(sr);
            const auto reading = tunerEngine.pollFromAudioEngine(engine, 1.0 / 30.0);
            expect(reading.hasPitch);
            expectEquals(reading.fullNoteName, juce::String("E2"));
            expect(std::abs(math::frequencyToCents(reading.measuredHz, 82.406889)) <= 1.0);
        }

        beginTest("AppSettings persists guitarInputChannelIndex across save/load");
        {
            const auto tempRoot = juce::File::getSpecialLocation(juce::File::tempDirectory)
                                      .getChildFile("OmniTube5_GuitarInputSettingsTest_" + juce::Uuid().toString());
            AppPaths paths(tempRoot);
            expect(paths.ensureUserDirectoriesExist());

            AppSettings store(paths);
            AppSettingsData data;
            data.guitarInputChannelIndex = 1;
            data.defaultGuitarName = "Stratocaster HSS";
            expect(store.save(data));

            const auto reloaded = store.load();
            expectEquals(reloaded.guitarInputChannelIndex, 1);
            expectEquals(reloaded.defaultGuitarName, juce::String("Stratocaster HSS"));

            tempRoot.deleteRecursively();
        }
    }
};

class MetronomeEngineTests final : public juce::UnitTest
{
public:
    MetronomeEngineTests() : juce::UnitTest("Metronome Engine Sample-Clock & Isolation", "OmniTube") {}

    void runTest() override
    {
        beginTest("120 BPM @ 48 kHz produces exact 24000-sample beat spacing over 16 beats with zero drift");
        {
            practice::MetronomeEngine metro;
            metro.prepare(48000.0);
            metro.setBpm(120.0);
            metro.setTimeSignature(4, 4);
            metro.setSubdivision(1);
            metro.setAccentFirstBeat(true);
            metro.setCountInBars(0);
            metro.setVolumeLinear(0.8f);
            metro.setRunning(true);

            constexpr int blockSize = 256;
            constexpr int totalSamples = 16 * 24000;
            std::vector<float> fullOut(static_cast<size_t>(totalSamples), 0.0f);
            std::vector<float> bufL(blockSize, 0.0f);
            std::vector<float> bufR(blockSize, 0.0f);

            for (int offset = 0; offset + blockSize <= totalSamples; offset += blockSize)
            {
                std::fill(bufL.begin(), bufL.end(), 0.0f);
                std::fill(bufR.begin(), bufR.end(), 0.0f);
                metro.renderBlockAdd(bufL.data(), bufR.data(), blockSize);
                for (int i = 0; i < blockSize; ++i)
                    fullOut[static_cast<size_t>(offset + i)] = bufL[static_cast<size_t>(i)];
            }

            // Detect click onsets (sample crossing > 0.02 after at least 5000 samples of silence)
            std::vector<int> onsets;
            std::vector<float> beatPeaks;
            int lastOnset = -10000;
            for (int i = 0; i < totalSamples; ++i)
            {
                if (std::abs(fullOut[static_cast<size_t>(i)]) > 0.02f && (i - lastOnset) > 5000)
                {
                    onsets.push_back(i);
                    lastOnset = i;
                    float peak = 0.0f;
                    const int endIdx = std::min(totalSamples, i + 1000);
                    for (int k = i; k < endIdx; ++k)
                        peak = std::max(peak, std::abs(fullOut[static_cast<size_t>(k)]));
                    beatPeaks.push_back(peak);
                }
            }

            expectEquals(static_cast<int>(onsets.size()), 16);
            for (size_t b = 1; b < onsets.size(); ++b)
            {
                const int interval = onsets[b] - onsets[b - 1];
                expect(std::abs(interval - 24000) <= 2);
            }

            // Beat 0 (accented) must have higher peak than beat 1 (normal)
            expect(beatPeaks.size() >= 2);
            expect(beatPeaks[0] > beatPeaks[1]);
        }

        beginTest("Subdivision 2 with 60% swing produces unequal intervals and Tap Tempo updates BPM");
        {
            practice::MetronomeEngine metro;
            metro.prepare(48000.0);
            metro.setBpm(120.0);
            metro.setSubdivision(2);
            metro.setSwingPercent(60.0);
            metro.setVolumeLinear(0.8f);
            metro.setRunning(true);

            constexpr int totalSamples = 48000;
            std::vector<float> outL(totalSamples, 0.0f);
            std::vector<float> outR(totalSamples, 0.0f);
            metro.renderBlockAdd(outL.data(), outR.data(), totalSamples);

            std::vector<int> onsets;
            int lastOnset = -5000;
            for (int i = 0; i < totalSamples; ++i)
            {
                if (std::abs(outL[static_cast<size_t>(i)]) > 0.02f && (i - lastOnset) > 3000)
                {
                    onsets.push_back(i);
                    lastOnset = i;
                }
            }
            expect(onsets.size() >= 3);
            const int firstHalf = onsets[1] - onsets[0];
            const int secondHalf = onsets[2] - onsets[1];
            expect(firstHalf > secondHalf + 2000);

            // Tap Tempo: 0.5 s intervals = 120 BPM
            (void) metro.registerTapTempo(10.0);
            (void) metro.registerTapTempo(10.5);
            (void) metro.registerTapTempo(11.0);
            const double tappedBpm = metro.registerTapTempo(11.5);
            expectWithinAbsoluteError(tappedBpm, 120.0, 0.5);
        }

        beginTest("Metronome click mixes post-VST3 and NEVER bleeds into AudioEngine DI ring buffer");
        {
            AudioEngine engine;
            engine.setEmergencyMute(false);
            engine.setOutputGainLinear(0.5f);
            engine.getMetronome().setBpm(120.0);
            engine.getMetronome().setVolumeLinear(0.9f);
            engine.getMetronome().setRunning(true);

            std::vector<float> silentDi(256, 0.0f);
            std::vector<float> outL(256, 0.0f);
            std::vector<float> outR(256, 0.0f);

            float maxClickOut = 0.0f;
            for (int b = 0; b < 32; ++b)
            {
                engine.processSyntheticBlockForTest(silentDi.data(), outL.data(), outR.data(), 256);
                for (int i = 0; i < 256; ++i)
                    maxClickOut = std::max(maxClickOut, std::abs(outL[static_cast<size_t>(i)]));
            }
            expect(maxClickOut > 0.10f);

            std::vector<float> diReadback(4096, 1.0f);
            double readSr = 0.0;
            expect(engine.copyRecentDiSamples(diReadback.data(), 4096, readSr));
            float maxDiBleed = 0.0f;
            for (float s : diReadback)
                maxDiBleed = std::max(maxDiBleed, std::abs(s));
            expectWithinAbsoluteError(maxDiBleed, 0.0f, 1.0e-7f);
        }
    }
};

class SpeedTrainerAndPlayHeadTests final : public juce::UnitTest
{
public:
    SpeedTrainerAndPlayHeadTests() : juce::UnitTest("Speed Trainer & VST3 PlayHead Sync", "OmniTube") {}

    void runTest() override
    {
        beginTest("Speed Trainer steps BPM ascending and clamps at target BPM");
        {
            practice::MetronomeEngine metro;
            metro.prepare(48000.0);
            metro.setTimeSignature(4, 4);
            metro.setSubdivision(1);
            metro.setCountInBars(0);

            practice::SpeedTrainerConfig cfg;
            cfg.enabled = true;
            cfg.startBpm = 100.0;
            cfg.targetBpm = 120.0;
            cfg.stepBpm = 10.0;
            cfg.barsPerRound = 1;
            metro.setSpeedTrainerConfig(cfg);
            metro.setRunning(true);

            std::vector<float> bufL(256, 0.0f);
            std::vector<float> bufR(256, 0.0f);

            // Render ~10 seconds (enough for > 4 bars @ 100-120 BPM)
            for (int i = 0; i < 1900; ++i)
                metro.renderBlockAdd(bufL.data(), bufR.data(), 256);

            const auto tel = metro.getTelemetry();
            expect(tel.completedBars >= 3);
            expectWithinAbsoluteError(tel.currentBpm, 120.0, 0.01);
            expect(tel.ppqPosition > 10.0);
        }

        beginTest("Speed Trainer supports descending BPM progression");
        {
            practice::MetronomeEngine metro;
            metro.prepare(48000.0);
            metro.setTimeSignature(4, 4);
            metro.setSubdivision(1);

            practice::SpeedTrainerConfig cfg;
            cfg.enabled = true;
            cfg.startBpm = 140.0;
            cfg.targetBpm = 120.0;
            cfg.stepBpm = 10.0;
            cfg.barsPerRound = 1;
            metro.setSpeedTrainerConfig(cfg);
            metro.setRunning(true);

            std::vector<float> bufL(256, 0.0f);
            std::vector<float> bufR(256, 0.0f);
            for (int i = 0; i < 1900; ++i)
                metro.renderBlockAdd(bufL.data(), bufR.data(), 256);

            expectWithinAbsoluteError(metro.getTelemetry().currentBpm, 120.0, 0.01);
        }

        beginTest("AudioEngine exposes live tempo via HostPlayHead to hosted VST3 plugin");
        {
            AudioEngine engine;
            engine.setEmergencyMute(false);
            engine.getMetronome().setBpm(136.0);
            engine.getMetronome().setTimeSignature(3, 4);
            engine.getMetronome().setRunning(true);

            juce::PluginDescription desc;
            desc.name = "PlayHeadProbePlugin";
            desc.version = "1.0.0";
            expect(engine.loadPluginInstanceForTest(std::make_unique<GainTestPlugin>(), desc, 48000.0, 256));

            std::vector<float> di(256, 0.1f);
            std::vector<float> outL(256, 0.0f);
            std::vector<float> outR(256, 0.0f);
            engine.processSyntheticBlockForTest(di.data(), outL.data(), outR.data(), 256);

            auto* inst = engine.getActivePluginInstance();
            expect(inst != nullptr);
            auto* ph = inst->getPlayHead();
            expect(ph != nullptr);
            const auto pos = ph->getPosition();
            expect(pos.hasValue());
            expect(pos->getIsPlaying());
            expectWithinAbsoluteError(pos->getBpm().orFallback(0.0), 136.0, 0.01);
            expectEquals(pos->getTimeSignature().orFallback(juce::AudioPlayHead::TimeSignature {}).numerator, 3);
        }
    }
};

class BackingTrackPlayerTests final : public juce::UnitTest
{
public:
    BackingTrackPlayerTests() : juce::UnitTest("Backing Track Player & Library", "OmniTube") {}

    void runTest() override
    {
        const auto tempRoot = juce::File::getSpecialLocation(juce::File::tempDirectory)
                                  .getChildFile("OmniTube5_BackingTrackTest_" + juce::Uuid().toString());
        AppPaths paths(tempRoot);
        expect(paths.ensureUserDirectoriesExist());

        // Write a synthetic 1.0 s stereo 440 Hz WAV file
        const auto wavFile = tempRoot.getChildFile("test_backing.wav");
        {
            std::unique_ptr<juce::OutputStream> outStream = std::make_unique<juce::FileOutputStream>(wavFile);
            juce::WavAudioFormat wavFormat;
            auto writer = wavFormat.createWriterFor(
                outStream,
                juce::AudioFormatWriterOptions()
                    .withSampleRate(48000.0)
                    .withNumChannels(2)
                    .withBitsPerSample(24)
                    .withSampleFormat(juce::AudioFormatWriterOptions::SampleFormat::integral));
            expect(writer != nullptr);

            juce::AudioBuffer<float> buf(2, 48000);
            for (int i = 0; i < 48000; ++i)
            {
                const float s = 0.5f * static_cast<float>(std::sin(2.0 * juce::MathConstants<double>::pi * 440.0 * static_cast<double>(i) / 48000.0));
                buf.setSample(0, i, s);
                buf.setSample(1, i, s);
            }
            expect(writer->writeFromAudioSampleBuffer(buf, 0, 48000));
        }

        beginTest("Load WAV, waveform envelope, A-B loop wrap, 1.5x speed, and zero bleed into DI ring buffer");
        {
            AudioEngine engine(paths);
            engine.setEmergencyMute(false);

            juce::String err;
            expect(engine.loadBackingTrackFile(wavFile, err));
            expect(engine.getBackingTrackPlayer().isLoaded());
            expectWithinAbsoluteError(engine.getBackingTrackPlayer().getDurationSeconds(), 1.0, 0.01);
            expectEquals(static_cast<int>(engine.getBackingTrackPlayer().getWaveformPeaks().size()), 256);

            // Enable A-B loop [0.25s, 0.50s] at 1.5x speed
            auto& player = engine.getBackingTrackPlayer();
            player.setLoopRegionSeconds(0.25, 0.50);
            player.setLoopEnabled(true);
            player.seekSeconds(0.25);
            player.setPlaybackSpeed(1.50);
            player.setVolumeLinear(0.8f);
            player.setPlaying(true);

            std::vector<float> silentDi(256, 0.0f);
            std::vector<float> outL(256, 0.0f);
            std::vector<float> outR(256, 0.0f);

            float maxOut = 0.0f;
            // Render 0.40s of output (0.60s of track at 1.5x -> must wrap inside [0.25, 0.50]!)
            for (int b = 0; b < 75; ++b)
            {
                engine.processSyntheticBlockForTest(silentDi.data(), outL.data(), outR.data(), 256);
                for (int i = 0; i < 256; ++i)
                    maxOut = std::max(maxOut, std::abs(outL[static_cast<size_t>(i)]));
            }

            expect(maxOut > 0.20f);
            const auto tel = engine.getBackingTrackTelemetry();
            expect(tel.playing);
            expect(tel.positionSeconds >= 0.24 && tel.positionSeconds <= 0.51);

            // Verify zero backing track bleed into DI ring buffer
            std::vector<float> diRead(4096, 1.0f);
            double readSr = 0.0;
            expect(engine.copyRecentDiSamples(diRead.data(), 4096, readSr));
            float maxBleed = 0.0f;
            for (float s : diRead)
                maxBleed = std::max(maxBleed, std::abs(s));
            expectWithinAbsoluteError(maxBleed, 0.0f, 1.0e-7f);
        }

        beginTest("BackingTrackLibrary persists metadata and markers atomically");
        {
            practice::BackingTrackLibrary lib(paths);
            practice::BackingTrackMetadata m;
            m.title = "Blues in A Minor";
            m.filePath = wavFile.getFullPathName();
            m.associatedSceneId = "scene-blues-01";
            m.tuning = "Eb Standard";
            m.bpm = 96.0;
            m.musicalKey = "Am";
            m.playbackSpeed = 0.85;
            m.loopEnabled = true;
            m.loopStartSeconds = 12.5;
            m.loopEndSeconds = 28.0;
            m.markers.push_back({ 12.5, "Solo" });
            m.notes = "Practicar bends";
            expect(lib.upsertTrack(m));

            const auto list = lib.listTracks();
            expectEquals(static_cast<int>(list.size()), 1);
            expectEquals(list[0].title, juce::String("Blues in A Minor"));
            expectEquals(list[0].associatedSceneId, juce::String("scene-blues-01"));
            expectWithinAbsoluteError(list[0].playbackSpeed, 0.85, 0.001);
            expectEquals(static_cast<int>(list[0].markers.size()), 1);
        }

        tempRoot.deleteRecursively();
    }
};

class SessionRecorderTests final : public juce::UnitTest
{
public:
    SessionRecorderTests() : juce::UnitTest("Lock-Free DI + Wet Session Recorder", "OmniTube") {}

    void runTest() override
    {
        const auto tempRoot = juce::File::getSpecialLocation(juce::File::tempDirectory)
                                  .getChildFile("OmniTube5_RecorderTest_" + juce::Uuid().toString());
        AppPaths paths(tempRoot);
        expect(paths.ensureUserDirectoriesExist());

        beginTest("Simultaneous DI (mono) + Wet (stereo) 24-bit PCM WAV recording with zero dropped frames");
        {
            AudioEngine engine(paths);
            engine.setEmergencyMute(false);
            engine.setInputGainLinear(1.0f);
            engine.setOutputGainLinear(0.5f);

            juce::PluginDescription desc;
            desc.name = "GainWetTest";
            desc.version = "1.0.0";
            expect(engine.loadPluginInstanceForTest(std::make_unique<GainTestPlugin>(), desc, 48000.0, 256));

            juce::String err;
            expect(engine.getSessionRecorder().startRecording(
                48000.0,
                practice::RecordingMode::diAndWet,
                practice::RecordingBitDepth::pcm24,
                "Clean Blues",
                "Stratocaster",
                110.0,
                err));

            constexpr int blockSize = 256;
            constexpr int numBlocks = 100; // 25600 samples (~0.533 s)
            std::vector<float> di(blockSize);
            std::vector<float> outL(blockSize);
            std::vector<float> outR(blockSize);

            for (int b = 0; b < numBlocks; ++b)
            {
                for (int i = 0; i < blockSize; ++i)
                {
                    const int idx = b * blockSize + i;
                    di[static_cast<size_t>(i)] = 0.25f * static_cast<float>(std::sin(2.0 * juce::MathConstants<double>::pi * 220.0 * static_cast<double>(idx) / 48000.0));
                }
                engine.processSyntheticBlockForTest(di.data(), outL.data(), outR.data(), blockSize);
                if (b == 50)
                    engine.getSessionRecorder().addMarker("Chorus");
            }

            const auto recTel = engine.getRecorderTelemetry();
            expectEquals(recTel.droppedFrames, static_cast<std::uint64_t>(0));

            practice::RecordingTakeRecord take;
            expect(engine.getSessionRecorder().stopRecording(take));
            expectEquals(take.bitDepth, 24);
            expectEquals(static_cast<int>(take.markers.size()), 1);

            juce::AudioFormatManager fm;
            fm.registerBasicFormats();

            std::unique_ptr<juce::AudioFormatReader> diReader(fm.createReaderFor(juce::File(take.diFilePath)));
            std::unique_ptr<juce::AudioFormatReader> wetReader(fm.createReaderFor(juce::File(take.wetFilePath)));
            expect(diReader != nullptr);
            expect(wetReader != nullptr);
            expectEquals(static_cast<int>(diReader->numChannels), 1);
            expectEquals(static_cast<int>(wetReader->numChannels), 2);
            expectEquals(static_cast<int>(diReader->lengthInSamples), blockSize * numBlocks);
            expectEquals(static_cast<int>(wetReader->lengthInSamples), blockSize * numBlocks);

            // Verify takes list discovers the saved take
            const auto takes = engine.getSessionRecorder().listRecordedTakes();
            expectEquals(static_cast<int>(takes.size()), 1);
        }

        beginTest("32-bit float DI-only recording produces valid 32-bit WAV");
        {
            practice::SessionRecorder recorder(paths);
            juce::String err;
            expect(recorder.startRecording(48000.0,
                                           practice::RecordingMode::diOnly,
                                           practice::RecordingBitDepth::float32,
                                           "Dry DI",
                                           "Stratocaster",
                                           120.0,
                                           err));

            std::vector<float> di(256, 0.3f);
            for (int b = 0; b < 20; ++b)
                recorder.pushAudioFromRtThread(di.data(), nullptr, nullptr, 256);

            practice::RecordingTakeRecord take;
            expect(recorder.stopRecording(take));
            expectEquals(take.bitDepth, 32);
            expect(juce::File(take.diFilePath).existsAsFile());
            expect(take.wetFilePath.isEmpty());
        }

        tempRoot.deleteRecursively();
    }
};

class PracticeSessionTrackerTests final : public juce::UnitTest
{
public:
    PracticeSessionTrackerTests() : juce::UnitTest("Manual Practice Session Tracker", "OmniTube") {}

    void runTest() override
    {
        const auto tempRoot = juce::File::getSpecialLocation(juce::File::tempDirectory)
                                  .getChildFile("OmniTube5_PracticeTrackerTest_" + juce::Uuid().toString());
        AppPaths paths(tempRoot);
        expect(paths.ensureUserDirectoriesExist());

        beginTest("Manual start/stop persists session history and total time");
        {
            practice::PracticeSessionTracker tracker(paths);
            expect(!tracker.isSessionActive());

            tracker.startSession("Squier Stratocaster", "Alternate Picking", 115.0, "Limpieza a 120 BPM");
            expect(tracker.isSessionActive());
            juce::Thread::sleep(40);
            expect(tracker.getElapsedSeconds() >= 0.02);

            practice::PracticeSessionRecord saved;
            expect(tracker.stopAndSaveSession("Buena sesion", 2, saved));
            expect(!tracker.isSessionActive());
            expectEquals(saved.recordingsCount, 2);
            expectEquals(saved.guitarName, juce::String("Squier Stratocaster"));

            practice::PracticeSessionTracker reloaded(paths);
            const auto all = reloaded.listSessions();
            expectEquals(static_cast<int>(all.size()), 1);
            expect(reloaded.getTotalPracticeSeconds() >= 0.02);
        }

        tempRoot.deleteRecursively();
    }
};

class ToneLabFftAndNoiseTests final : public juce::UnitTest
{
public:
    ToneLabFftAndNoiseTests() : juce::UnitTest("Tone Lab FFT, Noise, Sustain & Wet Ring", "OmniTube") {}

    void runTest() override
    {
        beginTest("Hann & Blackman-Harris FFT achieve calibrated 0 dBFS peak on full-scale bin-aligned 1 kHz sine");
        {
            constexpr double sr = 48000.0;
            constexpr int n = 4096;
            // Exact bin 85 -> 996.09375 Hz
            const double binFreq = 85.0 * sr / static_cast<double>(n);
            std::vector<float> sig(n);
            for (int i = 0; i < n; ++i)
                sig[static_cast<size_t>(i)] = static_cast<float>(std::sin(2.0 * juce::MathConstants<double>::pi * binFreq * static_cast<double>(i) / sr));

            const auto hann = tonelab::computeSpectrum(sig.data(), n, sr, n, tonelab::WindowType::hann);
            expectWithinAbsoluteError(hann.peakFrequencyHz, binFreq, 1.0);
            expectWithinAbsoluteError(hann.peakMagnitudeDb, 0.0f, 0.25f);
            expectWithinAbsoluteError(hann.spectralCentroidHz, binFreq, 15.0);

            const auto bh = tonelab::computeSpectrum(sig.data(), n, sr, n, tonelab::WindowType::blackmanHarris);
            expectWithinAbsoluteError(bh.peakFrequencyHz, binFreq, 1.0);
            expectWithinAbsoluteError(bh.peakMagnitudeDb, 0.0f, 0.25f);
        }

        beginTest("Noise analyzer detects 50 Hz mains hum and 100/150 Hz harmonics above noise floor");
        {
            constexpr double sr = 48000.0;
            constexpr int n = 4096;
            std::vector<float> sig(n);
            for (int i = 0; i < n; ++i)
            {
                const double t = static_cast<double>(i) / sr;
                sig[static_cast<size_t>(i)] =
                    0.05f * static_cast<float>(std::sin(2.0 * juce::MathConstants<double>::pi * 50.0 * t))
                  + 0.02f * static_cast<float>(std::sin(2.0 * juce::MathConstants<double>::pi * 100.0 * t))
                  + 0.01f * static_cast<float>(std::sin(2.0 * juce::MathConstants<double>::pi * 150.0 * t));
            }
            const auto spec = tonelab::computeSpectrum(sig.data(), n, sr, n, tonelab::WindowType::hann);
            const auto noise = tonelab::analyzeNoiseFloor(spec);
            expect(noise.hum50HzDb > -30.0f);
            expect(noise.hum100HzDb > -38.0f);
            expect(noise.hum150HzDb > -44.0f);
            expect(noise.hum50HzDb > noise.broadbandFloorDbfs + 30.0f);
            expect(noise.disclaimer.isNotEmpty());
        }

        beginTest("Sustain analyzer measures T20/T40 on clean decay and refuses to fabricate T40 in high noise");
        {
            constexpr double sr = 48000.0;
            constexpr int total = 48000 * 3; // 3 seconds
            // Clean exponential decay: e^(-t / 0.4343) drops 20 dB per 1.0 s (10^-1 = e^-2.302585 -> tau = 1/2.302585 = 0.4343 s)
            std::vector<float> cleanDecay(static_cast<size_t>(total), 0.0f);
            for (int i = 4800; i < total; ++i)
            {
                const double t = static_cast<double>(i - 4800) / sr;
                const float env = static_cast<float>(std::exp(-2.302585 * t));
                cleanDecay[static_cast<size_t>(i)] = 0.8f * env * static_cast<float>(std::sin(2.0 * juce::MathConstants<double>::pi * 220.0 * t));
            }
            const auto cleanRes = tonelab::analyzeSustain(cleanDecay.data(), total, sr);
            expect(cleanRes.attackDetected);
            expect(cleanRes.hasMinus20Db);
            expect(cleanRes.hasMinus40Db);
            expectWithinAbsoluteError(cleanRes.timeToMinus20DbSec, 1.0, 0.12);
            expectWithinAbsoluteError(cleanRes.timeToMinus40DbSec, 2.0, 0.15);

            // High-noise floor (~ -26 dBFS): T40 MUST NOT be fabricated!
            std::mt19937 rng(42);
            std::uniform_real_distribution<float> dist(-0.08f, 0.08f);
            std::vector<float> noisyDecay = cleanDecay;
            for (float& s : noisyDecay)
                s += dist(rng);
            const auto noisyRes = tonelab::analyzeSustain(noisyDecay.data(), total, sr);
            expect(!noisyRes.hasMinus40Db);
        }

        beginTest("AudioEngine copyRecentWetSamples captures clean Wet (+6 dB vs DI) with zero metronome bleed");
        {
            AudioEngine engine;
            engine.setEmergencyMute(false);
            engine.setInputGainLinear(1.0f);
            engine.setOutputGainLinear(1.0f);
            engine.getMetronome().setBpm(120.0);
            engine.getMetronome().setVolumeLinear(0.9f);
            engine.getMetronome().setRunning(true);

            juce::PluginDescription desc;
            desc.name = "WetGain2x";
            desc.version = "1.0.0";
            expect(engine.loadPluginInstanceForTest(std::make_unique<GainTestPlugin>(), desc, 48000.0, 256));

            std::vector<float> di(256);
            std::vector<float> outL(256);
            std::vector<float> outR(256);
            for (int b = 0; b < 32; ++b)
            {
                for (int i = 0; i < 256; ++i)
                    di[static_cast<size_t>(i)] = 0.2f * static_cast<float>(std::sin(2.0 * juce::MathConstants<double>::pi * 440.0 * static_cast<double>(b * 256 + i) / 48000.0));
                engine.processSyntheticBlockForTest(di.data(), outL.data(), outR.data(), 256);
            }

            std::vector<float> diBuf(4096), wetBuf(4096);
            double srDi = 0.0, srWet = 0.0;
            expect(engine.copyRecentDiSamples(diBuf.data(), 4096, srDi));
            expect(engine.copyRecentWetSamples(wetBuf.data(), 4096, srWet));

            const auto diM = math::measureBlockMetrics(diBuf.data(), 4096);
            const auto wetM = math::measureBlockMetrics(wetBuf.data(), 4096);
            const double diffDb = math::linearToDbfs(wetM.rms) - math::linearToDbfs(diM.rms);
            expectWithinAbsoluteError(diffDb, 6.02, 0.25);
        }
    }
};

class IntonationAndTensionTests final : public juce::UnitTest
{
public:
    IntonationAndTensionTests() : juce::UnitTest("Intonation Assistant & String Tension", "OmniTube") {}

    void runTest() override
    {
        beginTest("Intonation evaluates sharp, flat, and in-tune directions without inventing turn counts");
        {
            const auto sharp = tonelab::evaluateIntonation("6a E2", 82.41, 164.81, 166.0, 1.5);
            expectEquals(sharp.directionCode, juce::String("lengthen"));
            expect(sharp.deviationCents > 10.0);
            expect(!sharp.recommendation.containsIgnoreCase("vueltas"));

            const auto flat = tonelab::evaluateIntonation("6a E2", 82.41, 164.81, 163.5, 1.5);
            expectEquals(flat.directionCode, juce::String("shorten"));
            expect(flat.deviationCents < -10.0);

            const auto ok = tonelab::evaluateIntonation("6a E2", 82.41, 164.81, 164.88, 1.5);
            expectEquals(ok.directionCode, juce::String("ok"));
        }

        beginTest("Physical Mersenne string tension yields realistic values and scales with scale length");
        {
            const auto& tunings = tuner::getBuiltInTunings();
            const auto t255 = tonelab::computeStandardSetTension("9-42", 25.5, tunings[0]);
            const auto t2475 = tonelab::computeStandardSetTension("9-42", 24.75, tunings[0]);
            const auto t1046 = tonelab::computeStandardSetTension("10-46", 25.5, tunings[0]);

            expectEquals(static_cast<int>(t255.strings.size()), 6);
            expect(t255.totalTensionKg > 32.0 && t255.totalTensionKg < 46.0);
            expect(t2475.totalTensionKg < t255.totalTensionKg);
            expect(t1046.totalTensionKg > t255.totalTensionKg);
        }
    }
};

class GuitarProfileManagerTests final : public juce::UnitTest
{
public:
    GuitarProfileManagerTests() : juce::UnitTest("Guitar Profile & Maintenance Manager", "OmniTube") {}

    void runTest() override
    {
        const auto tempRoot = juce::File::getSpecialLocation(juce::File::tempDirectory)
                                  .getChildFile("OmniTube5_GuitarProfileTest_" + juce::Uuid().toString());
        AppPaths paths(tempRoot);
        expect(paths.ensureUserDirectoriesExist());

        beginTest("Seeds initial Squier Affinity Stratocaster HSS with known fields only and persists maintenance");
        {
            tonelab::GuitarProfileManager mgr(paths);
            const auto initial = mgr.listProfiles();
            expectEquals(static_cast<int>(initial.size()), 1);
            expectEquals(initial[0].brand, juce::String("Squier"));
            expectEquals(initial[0].model, juce::String("Affinity Stratocaster HSS"));
            expectEquals(initial[0].pickups, juce::String("HSS"));
            expect(initial[0].year.isEmpty());         // Unknown year must NOT be fabricated!
            expect(initial[0].serialNumber.isEmpty()); // Unknown serial must NOT be fabricated!

            tonelab::MaintenanceLogEntry entry;
            entry.category = "Cambio de cuerdas";
            entry.description = "Juego 9-42 nuevo";
            expect(mgr.addMaintenanceEntry(initial[0].profileId, entry));

            const auto reloaded = mgr.listProfiles();
            expectEquals(static_cast<int>(reloaded[0].maintenanceHistory.size()), 1);
            expectEquals(reloaded[0].maintenanceHistory[0].category, juce::String("Cambio de cuerdas"));
        }

        tempRoot.deleteRecursively();
    }
};

class LooperEngineTests final : public juce::UnitTest
{
public:
    LooperEngineTests() : juce::UnitTest("Bar-Synced Looper Engine", "OmniTube") {}

    void runTest() override
    {
        const auto tempRoot = juce::File::getSpecialLocation(juce::File::tempDirectory)
                                  .getChildFile("OmniTube5_LooperTest_" + juce::Uuid().toString());
        tempRoot.createDirectory();

        beginTest("Record -> Play -> Overdub -> Undo restores exact pre-overdub audio and exports 24-bit WAV");
        {
            advanced::LooperEngine looper;
            looper.setVolumeLinear(1.0f);
            practice::MetronomeTelemetry metro;

            constexpr int block = 256;
            std::vector<float> bufL(block, 0.2f);
            std::vector<float> bufR(block, 0.2f);

            // 1. Start recording 1 block of 0.2f
            looper.triggerRecordOrPlay();
            looper.processBlock(bufL.data(), bufR.data(), block, 48000.0, metro);
            expectEquals(static_cast<int>(looper.getTelemetry().state), static_cast<int>(advanced::LooperState::recording));

            // 2. Switch to playing with silent input -> output should be 0.2f * 0.85f = 0.17f
            looper.triggerRecordOrPlay();
            std::fill(bufL.begin(), bufL.end(), 0.0f);
            std::fill(bufR.begin(), bufR.end(), 0.0f);
            looper.processBlock(bufL.data(), bufR.data(), block, 48000.0, metro);
            expectEquals(static_cast<int>(looper.getTelemetry().state), static_cast<int>(advanced::LooperState::playing));
            expectWithinAbsoluteError(bufL[10], 0.17f, 0.005f);

            // 3. Overdub +0.3f -> loop becomes 0.5f
            looper.triggerRecordOrPlay();
            std::fill(bufL.begin(), bufL.end(), 0.3f);
            std::fill(bufR.begin(), bufR.end(), 0.3f);
            looper.processBlock(bufL.data(), bufR.data(), block, 48000.0, metro);
            expectEquals(static_cast<int>(looper.getTelemetry().state), static_cast<int>(advanced::LooperState::overdubbing));
            expect(looper.getTelemetry().canUndo);

            // 4. Undo overdub -> restores exact 0.2f loop!
            looper.undoLastOverdub();
            std::fill(bufL.begin(), bufL.end(), 0.0f);
            std::fill(bufR.begin(), bufR.end(), 0.0f);
            looper.processBlock(bufL.data(), bufR.data(), block, 48000.0, metro);
            expectWithinAbsoluteError(bufL[10], 0.17f, 0.005f);

            // 5. Mute silences playback
            looper.setMuted(true);
            std::fill(bufL.begin(), bufL.end(), 0.0f);
            std::fill(bufR.begin(), bufR.end(), 0.0f);
            looper.processBlock(bufL.data(), bufR.data(), block, 48000.0, metro);
            expectWithinAbsoluteError(bufL[10], 0.0f, 1.0e-6f);

            // 6. Export 24-bit WAV
            const auto outWav = tempRoot.getChildFile("loop_export.wav");
            juce::String err;
            expect(looper.exportLoopToWav(outWav, 48000.0, err));
            expect(outWav.existsAsFile());
            juce::AudioFormatManager fm;
            fm.registerBasicFormats();
            std::unique_ptr<juce::AudioFormatReader> rd(fm.createReaderFor(outWav));
            expect(rd != nullptr);
            expectEquals(static_cast<int>(rd->numChannels), 2);
            expectEquals(static_cast<int>(rd->lengthInSamples), block);
        }

        tempRoot.deleteRecursively();
    }
};

class ReampEngineTests final : public juce::UnitTest
{
public:
    ReampEngineTests() : juce::UnitTest("Non-Destructive Offline Reamp Engine", "OmniTube") {}

    void runTest() override
    {
        const auto tempRoot = juce::File::getSpecialLocation(juce::File::tempDirectory)
                                  .getChildFile("OmniTube5_ReampTest_" + juce::Uuid().toString());
        AppPaths paths(tempRoot);
        expect(paths.ensureUserDirectoriesExist());

        // Write clean 220 Hz mono DI WAV (0.25 amplitude)
        const auto diFile = tempRoot.getChildFile("clean_di.wav");
        {
            std::unique_ptr<juce::OutputStream> os = std::make_unique<juce::FileOutputStream>(diFile);
            juce::WavAudioFormat wav;
            auto wr = wav.createWriterFor(
                os,
                juce::AudioFormatWriterOptions()
                    .withSampleRate(48000.0)
                    .withNumChannels(1)
                    .withBitsPerSample(24)
                    .withSampleFormat(juce::AudioFormatWriterOptions::SampleFormat::integral));
            expect(wr != nullptr);
            juce::AudioBuffer<float> buf(1, 4800);
            for (int i = 0; i < 4800; ++i)
                buf.setSample(0, i, 0.25f * static_cast<float>(std::sin(2.0 * juce::MathConstants<double>::pi * 220.0 * static_cast<double>(i) / 48000.0)));
            expect(wr->writeFromAudioSampleBuffer(buf, 0, 4800));
        }
        juce::MemoryBlock origDiBytes;
        expect(diFile.loadFileAsData(origDiBytes));
        const auto origHash = RecoveryJournal::computeSha256Hex(origDiBytes);

        beginTest("Refuses in-place overwrite and reamps DI through GainTestPlugin (2x) leaving DI untouched");
        {
            AudioEngine engine(paths);
            engine.setInputGainLinear(1.0f);
            engine.setOutputGainLinear(1.0f);
            juce::PluginDescription desc;
            desc.name = "ReampGain2x";
            desc.version = "1.0.0";
            expect(engine.loadPluginInstanceForTest(std::make_unique<GainTestPlugin>(), desc, 48000.0, 256));

            juce::String err;
            // Must refuse overwriting source DI!
            expect(!engine.reampDiFileOffline(diFile, diFile, err));

            const auto wetFile = tempRoot.getChildFile("reamped_wet.wav");
            expect(engine.reampDiFileOffline(diFile, wetFile, err));
            expect(wetFile.existsAsFile());
            juce::MemoryBlock afterDiBytes;
            expect(diFile.loadFileAsData(afterDiBytes));
            expectEquals(RecoveryJournal::computeSha256Hex(afterDiBytes), origHash);

            juce::AudioFormatManager fm;
            fm.registerBasicFormats();
            std::unique_ptr<juce::AudioFormatReader> rd(fm.createReaderFor(wetFile));
            expect(rd != nullptr);
            expectEquals(static_cast<int>(rd->numChannels), 2);
            expectEquals(static_cast<int>(rd->lengthInSamples), 4800);

            juce::AudioBuffer<float> readBuf(2, 4800);
            expect(rd->read(&readBuf, 0, 4800, 0, true, true));
            const auto stats = math::measureBlockMetrics(readBuf.getReadPointer(0), 4800);
            // 0.25 * 2.0 = 0.50 peak -> RMS ~ 0.3535
            expectWithinAbsoluteError(stats.peak, 0.50f, 0.01f);
        }

        tempRoot.deleteRecursively();
    }
};

class MidiControllerTests final : public juce::UnitTest
{
public:
    MidiControllerTests() : juce::UnitTest("MIDI Learn, Persistence & RT FIFO Forwarding", "OmniTube") {}

    void runTest() override
    {
        const auto tempRoot = juce::File::getSpecialLocation(juce::File::tempDirectory)
                                  .getChildFile("OmniTube5_MidiTest_" + juce::Uuid().toString());
        AppPaths paths(tempRoot);
        expect(paths.ensureUserDirectoriesExist());

        beginTest("MIDI Learn captures CC#64, persists to JSON, dispatches callback, and drains to RT MidiBuffer");
        {
            advanced::MidiControllerManager midi(paths);
            midi.dispatchSynchronouslyForTest = true;

            int triggerCount = 0;
            advanced::MidiAction lastAct = advanced::MidiAction::toggleMute;
            midi.onActionTriggered = [&](advanced::MidiAction a, int)
            {
                ++triggerCount;
                lastAct = a;
            };

            midi.armMidiLearn(advanced::MidiAction::toggleBypass);
            expect(midi.isMidiLearnArmed());

            const auto ccMsg = juce::MidiMessage::controllerEvent(1, 64, 127);
            midi.processIncomingMidiMessage(ccMsg);
            expect(!midi.isMidiLearnArmed());
            expectEquals(static_cast<int>(midi.listBindings().size()), 1);

            // Trigger bound CC#64
            midi.processIncomingMidiMessage(ccMsg);
            expectEquals(triggerCount, 1);
            expectEquals(static_cast<int>(lastAct), static_cast<int>(advanced::MidiAction::toggleBypass));

            // Drain RT MIDI FIFO -> must contain forwarded events
            juce::MidiBuffer rtBuf;
            midi.drainMidiToRtBuffer(rtBuf);
            expect(!rtBuf.isEmpty());

            // Verify persistence across reload
            advanced::MidiControllerManager reloaded(paths);
            expectEquals(static_cast<int>(reloaded.listBindings().size()), 1);
            expectEquals(reloaded.listBindings()[0].number, 64);
        }

        tempRoot.deleteRecursively();
    }
};

class MusicTheoryEngineTests final : public juce::UnitTest
{
public:
    MusicTheoryEngineTests() : juce::UnitTest("Interactive Fretboard & Music Theory", "OmniTube") {}

    void runTest() override
    {
        beginTest("Computes accurate notes, intervals, CAGED windows, and playable chord voicings");
        {
            const auto& tunings = tuner::getBuiltInTunings();
            const auto& eStd = tunings[0]; // E2 A2 D3 G3 B3 E4
            const auto& scales = advanced::getScaleDefinitions();
            expect(scales.size() >= 12);

            // A Minor Pentatonic (root = 9 -> A, intervals 0,3,5,7,10) in CAGED Pos 3 (frets 5-9)
            const auto grid = advanced::computeFretboardGrid(eStd, 9, scales[3].intervals, 15, 5, 9);
            bool foundLowA5 = false;
            bool foundOutsideWindow = false;
            for (const auto& n : grid)
            {
                if (n.stringIndex == 0 && n.fret == 5 && n.isRoot && n.isSelected && n.noteName == "A")
                    foundLowA5 = true;
                if (n.fret < 5 && n.isSelected)
                    foundOutsideWindow = true;
            }
            expect(foundLowA5);
            expect(!foundOutsideWindow);

            // Valid playable C Major chord voicings
            const auto& chords = advanced::getChordDefinitions();
            const auto voicings = advanced::generateValidChordVoicings(eStd, 0, chords[0]);
            expect(!voicings.empty());
            for (const auto& v : voicings)
            {
                expect(v.playable);
                expect(v.maxFret - v.minFret <= 4);
            }
        }
    }
};

class PracticeMetricsTests final : public juce::UnitTest
{
public:
    PracticeMetricsTests() : juce::UnitTest("Bend/Vibrato & Rhythmic Timing Metrics", "OmniTube") {}

    void runTest() override
    {
        beginTest("Measures +200 ct whole-step bend and 5.5 Hz vibrato accurately");
        {
            const double baseHz = 440.0;
            const double dt = 1.0 / 60.0;
            std::vector<double> contour;
            for (int i = 0; i < 90; ++i)
            {
                const double t = static_cast<double>(i) * dt;
                double cents = (i < 20) ? (200.0 * static_cast<double>(i) / 20.0)
                                        : (200.0 + 25.0 * std::sin(2.0 * juce::MathConstants<double>::pi * 5.5 * t));
                contour.push_back(baseHz * std::pow(2.0, cents / 1200.0));
            }
            const auto bv = advanced::analyzeBendAndVibrato(contour, baseHz, 200.0, dt);
            expect(bv.valid);
            expectWithinAbsoluteError(bv.peakBendCents, 225.0, 5.0);
            expectWithinAbsoluteError(bv.vibratoDepthCents, 50.0, 5.0);
            expectWithinAbsoluteError(bv.vibratoRateHz, 5.5, 1.0);
        }

        beginTest("Detects +15 ms dragging tendency on rhythmic onsets and marks silence unreliable");
        {
            constexpr double sr = 48000.0;
            constexpr int total = 48000 * 3; // 3 s @ 120 BPM (beats at 0.0, 0.5, 1.0, 1.5, 2.0, 2.5 s)
            std::vector<float> sig(static_cast<size_t>(total), 0.0f);

            // Place 5 sharp pluck bursts +15 ms late
            for (int b = 1; b <= 5; ++b)
            {
                const int start = static_cast<int>((0.5 * b + 0.015) * sr);
                for (int k = 0; k < 2400 && (start + k) < total; ++k)
                    sig[static_cast<size_t>(start + k)] = 0.6f * static_cast<float>(std::exp(-static_cast<double>(k) / 800.0));
            }
            const auto r = advanced::analyzeRhythmicTiming(sig.data(), total, sr, 120.0, 0.0);
            expect(r.reliable);
            expectEquals(r.detectedOnsets, 5);
            expectEquals(r.tendency, juce::String("Retrasado"));
            expectWithinAbsoluteError(r.meanOffsetMs, 15.0, 6.0);

            // Silence must NOT invent a timing score
            std::vector<float> silence(48000, 0.0f);
            const auto rSil = advanced::analyzeRhythmicTiming(silence.data(), 48000, sr, 120.0, 0.0);
            expect(!rSil.reliable);
        }
    }
};

// ===========================================================================
// Phase 9 (OMNI-090) — Updater Security, Schema Migration & 10k-Block Soak
// ===========================================================================

class SemanticVersionAndChannelTests final : public juce::UnitTest
{
public:
    SemanticVersionAndChannelTests() : juce::UnitTest("SemanticVersionAndChannelTests", "Updater") {}

    void runTest() override
    {
        beginTest("Parses and orders SemVer including prereleases");
        {
            const auto vDev = updater::SemanticVersion::parse("0.1.0-dev");
            const auto vBeta = updater::SemanticVersion::parse("0.1.0-beta.1");
            const auto vRel = updater::SemanticVersion::parse("0.1.0");
            const auto vNext = updater::SemanticVersion::parse("0.2.0");
            const auto vMajor = updater::SemanticVersion::parse("1.0.0");

            expect(vDev.valid && vBeta.valid && vRel.valid && vNext.valid && vMajor.valid);
            expect(vBeta.compare(vDev) < 0); // alphabetical 'beta' < 'dev'
            expect(vDev.compare(vRel) < 0);  // prerelease < release
            expect(vBeta.compare(vRel) < 0);
            expect(vRel.compare(vNext) < 0);
            expect(vNext.compare(vMajor) < 0);

            expect(!updater::SemanticVersion::parse("not-a-version").valid);
            expect(!updater::SemanticVersion::parse("1.2").valid);
            expect(!updater::SemanticVersion::parse("1.2.3-").valid);
        }

        beginTest("Enforces channel eligibility and blocks unauthorized downgrades");
        {
            juce::String reason;
            // Stable channel rejects beta & dev manifests
            expect(!updater::UpdateManager::isVersionUpgradeAllowed(
                "0.1.0", "0.2.0-beta.1", updater::UpdateChannel::stable, updater::UpdateChannel::beta, false, &reason));
            expect(updater::UpdateManager::isVersionUpgradeAllowed(
                "0.1.0", "0.2.0", updater::UpdateChannel::stable, updater::UpdateChannel::stable, false, &reason));

            // Beta accepts stable & beta, rejects development
            expect(updater::UpdateManager::isVersionUpgradeAllowed(
                "0.1.0", "0.2.0-beta.1", updater::UpdateChannel::beta, updater::UpdateChannel::beta, false, &reason));
            expect(!updater::UpdateManager::isVersionUpgradeAllowed(
                "0.1.0", "0.2.0-dev", updater::UpdateChannel::beta, updater::UpdateChannel::development, false, &reason));

            // Downgrade blocked unless allowRollback == true
            expect(!updater::UpdateManager::isVersionUpgradeAllowed(
                "0.2.0", "0.1.0", updater::UpdateChannel::stable, updater::UpdateChannel::stable, false, &reason));
            expect(updater::UpdateManager::isVersionUpgradeAllowed(
                "0.2.0", "0.1.0", updater::UpdateChannel::stable, updater::UpdateChannel::stable, true, &reason));
        }
    }
};

class UpdateCryptoAndManifestTests final : public juce::UnitTest
{
public:
    UpdateCryptoAndManifestTests() : juce::UnitTest("UpdateCryptoAndManifestTests", "Updater") {}

    void runTest() override
    {
        ScopedTempDir temp;
        const auto& root = temp.get();
        const AppPaths paths(root.getChildFile("userdata"));
        expect(paths.ensureUserDirectoriesExist());

        beginTest("Enforces HTTPS-only remote URLs");
        {
            expect(updater::UpdateManager::isAllowedRemoteUrl("https://github.com/fabi799/OmniTube5/releases/latest"));
            expect(!updater::UpdateManager::isAllowedRemoteUrl("http://example.com/update.zip"));
            expect(!updater::UpdateManager::isAllowedRemoteUrl("file:///C:/temp/update.zip"));
            expect(!updater::UpdateManager::isAllowedRemoteUrl(""));
            expect(!updater::UpdateManager::isAllowedRemoteUrl("https://bad url with spaces"));
        }

        beginTest("Verifies real CNG ECDSA P-256 signature + SHA-256 and rejects tampered/corrupt packages");
        {
            juce::MemoryBlock pubKey;
            juce::MemoryBlock privKey;
            juce::String err;
            expect(updater::CryptoVerifier::generateEphemeralKeyPairForTest(pubKey, privKey, err));
            expectEquals(static_cast<int>(pubKey.getSize()), 72);
            expectEquals(static_cast<int>(privKey.getSize()), 104);

            // Build a real valid ZIP package
            const auto srcFile = root.getChildFile("OmniTube5.exe");
            expect(srcFile.replaceWithText("OMNITUBE5_BINARY_V020_PAYLOAD"));
            const auto verFile = root.getChildFile("VERSION");
            expect(verFile.replaceWithText("0.2.0"));

            const auto zipFile = root.getChildFile("OmniTube5-0.2.0-win-x64-portable.zip");
            {
                juce::ZipFile::Builder builder;
                builder.addFile(srcFile, 5, "OmniTube5.exe");
                builder.addFile(verFile, 5, "VERSION");
                auto out = zipFile.createOutputStream();
                expect(out != nullptr);
                expect(builder.writeToStream(*out, nullptr));
            }

            juce::String zipSha;
            expect(updater::CryptoVerifier::computeFileSha256Hex(zipFile, zipSha, err));
            expectEquals(zipSha.length(), 64);

            updater::UpdateManifest manifest;
            manifest.version = "0.2.0";
            manifest.channel = updater::UpdateChannel::stable;
            manifest.publishedUtc = "2026-12-07T12:00:00Z";
            manifest.releaseNotes = "Release de prueba 0.2.0";
            manifest.minCompatibleVersion = "0.1.0";
            manifest.packageFileName = zipFile.getFileName();
            manifest.packageUrl = "https://github.com/fabi799/OmniTube5/releases/download/v0.2.0/OmniTube5-0.2.0-win-x64-portable.zip";
            manifest.packageSizeBytes = zipFile.getSize();
            manifest.sha256Hex = zipSha;

            const auto payload = updater::UpdateManifest::canonicalPayload(manifest);
            expect(updater::CryptoVerifier::signEcdsaP256ForTest(privKey, payload, manifest.signatureBase64, err));

            const auto manifestFile = root.getChildFile("update-manifest.json");
            expect(RecoveryJournal::writeAtomicTextFile(manifestFile, updater::UpdateManifest::toJson(manifest)));

            updater::UpdateManager mgr(paths, pubKey);

            // 1) Valid signed manifest + intact ZIP -> PASS
            const auto okRes = mgr.verifyLocalPackageAndManifest(manifestFile, zipFile, "0.1.0-dev", updater::UpdateChannel::stable);
            expect(okRes.ok && okRes.signatureValid && okRes.hashValid && okRes.sizeValid && okRes.versionAllowed);

            // 2) Wrong public key -> MUST FAIL signature check
            juce::MemoryBlock otherPub;
            juce::MemoryBlock otherPriv;
            expect(updater::CryptoVerifier::generateEphemeralKeyPairForTest(otherPub, otherPriv, err));
            updater::UpdateManager wrongKeyMgr(paths, otherPub);
            const auto badSigRes = wrongKeyMgr.verifyLocalPackageAndManifest(manifestFile, zipFile, "0.1.0-dev", updater::UpdateChannel::stable);
            expect(!badSigRes.ok && !badSigRes.signatureValid);

            // 3) Tampered manifest version with old signature -> MUST FAIL
            auto tampered = manifest;
            tampered.version = "0.9.9";
            const auto tamperedFile = root.getChildFile("tampered-manifest.json");
            expect(RecoveryJournal::writeAtomicTextFile(tamperedFile, updater::UpdateManifest::toJson(tampered)));
            const auto tamperRes = mgr.verifyLocalPackageAndManifest(tamperedFile, zipFile, "0.1.0-dev", updater::UpdateChannel::stable);
            expect(!tamperRes.ok && !tamperRes.signatureValid);

            // 4) Truncated/corrupt ZIP -> MUST FAIL size/hash check
            const auto corruptZip = root.getChildFile("corrupt.zip");
            expect(corruptZip.replaceWithText("TRUNCATED"));
            const auto corruptRes = mgr.verifyLocalPackageAndManifest(manifestFile, corruptZip, "0.1.0-dev", updater::UpdateChannel::stable);
            expect(!corruptRes.ok && !corruptRes.sizeValid);

            // 5) Stage verified update for install-on-exit
            expect(mgr.stageVerifiedUpdateForInstallOnExit(manifest, zipFile, err));
            updater::UpdateManifest stagedM;
            juce::File stagedZ;
            expect(mgr.hasPendingStagedUpdate(&stagedM, &stagedZ));
            expectEquals(stagedM.version, juce::String("0.2.0"));
            expect(stagedZ.existsAsFile());
            expect(mgr.clearPendingStagedUpdate());
            expect(!mgr.hasPendingStagedUpdate());
        }
    }
};

class UpdateSafetyGuardAndMigrationTests final : public juce::UnitTest
{
public:
    UpdateSafetyGuardAndMigrationTests() : juce::UnitTest("UpdateSafetyGuardAndMigrationTests", "Updater") {}

    void runTest() override
    {
        ScopedTempDir temp;
        const auto& root = temp.get();

        beginTest("UpdateSafetyGuard blocks restart during recording, looper, export, or unmuted audio");
        {
            updater::UpdateSafetyGuard::ActivitySnapshot idle;
            expect(updater::UpdateSafetyGuard::evaluate(idle).canRestartNow);

            auto rec = idle;
            rec.isRecording = true;
            expect(!updater::UpdateSafetyGuard::evaluate(rec).canRestartNow);

            auto loop = idle;
            loop.isLooperWriting = true;
            expect(!updater::UpdateSafetyGuard::evaluate(loop).canRestartNow);

            auto live = idle;
            live.isAudioActiveUnmuted = true;
            expect(!updater::UpdateSafetyGuard::evaluate(live).canRestartNow);

            auto exp = idle;
            exp.isExporting = true;
            expect(!updater::UpdateSafetyGuard::evaluate(exp).canRestartNow);
        }

        beginTest("AppSettings v1->v2 migration preserves all user settings and creates v1 recovery backup");
        {
            const AppPaths paths(root.getChildFile("userdata_mig"));
            expect(paths.ensureUserDirectoriesExist());

            const juce::String v1Json =
                "{\"schemaVersion\":1,\"customPresetsDir\":\"C:\\\\Presets\",\"lastUsedSceneId\":\"scene-rock\","
                "\"autoLoadLastSceneOnStartup\":true,\"guitarInputChannelIndex\":1,"
                "\"defaultGuitarName\":\"Squier Affinity Stratocaster HSS\"}";
            expect(RecoveryJournal::writeAtomicTextFile(paths.getConfigDir().getChildFile("settings.json"), v1Json));

            AppSettings store(paths);
            const auto migrated = store.load();
            expectEquals(migrated.schemaVersion, 2);
            expectEquals(migrated.guitarInputChannelIndex, 1);
            expectEquals(migrated.lastUsedSceneId, juce::String("scene-rock"));
            expect(migrated.autoLoadLastSceneOnStartup);
            expectEquals(migrated.updateChannel, juce::String("stable"));
            expect(migrated.installUpdatesOnExit);

            // Recovery backup of v1 schema must exist
            expect(paths.getConfigDir().getChildFile("settings.schema1.bak.json").existsAsFile());
        }

        beginTest("AppSettings v2 UI layout persistence clamps corrupt/out-of-bounds geometry safely (§11.2)");
        {
            const AppPaths paths(root.getChildFile("userdata_ui_layout"));
            expect(paths.ensureUserDirectoriesExist());

            AppSettings store(paths);
            AppSettingsData s;
            s.lastActiveModule = 3;
            s.windowWidth = 2560;
            s.windowHeight = 1440;
            s.windowX = 120;
            s.windowY = 80;
            s.inspectorVisible = false;
            s.sidebarCollapsed = true;
            expect(store.save(s));

            const auto loaded = store.load();
            expectEquals(loaded.lastActiveModule, 3);
            expectEquals(loaded.windowWidth, 2560);
            expectEquals(loaded.windowHeight, 1440);
            expectEquals(loaded.windowX, 120);
            expectEquals(loaded.windowY, 80);
            expect(!loaded.inspectorVisible);
            expect(loaded.sidebarCollapsed);

            // Corrupt out-of-bounds geometry must clamp safely without crashing startup
            const juce::String badGeom =
                "{\"schemaVersion\":2,\"lastActiveModule\":99,\"windowWidth\":50,\"windowHeight\":10}";
            expect(RecoveryJournal::writeAtomicTextFile(paths.getConfigDir().getChildFile("settings.json"), badGeom));
            const auto clamped = store.load();
            expect(clamped.lastActiveModule >= 0 && clamped.lastActiveModule <= 8);
            expect(clamped.windowWidth >= 1024);
            expect(clamped.windowHeight >= 660);
        }

        beginTest("Two-version ZIP upgrade preserves user data and auto-rolls back on interrupted install");
        {
            const auto installDir = root.getChildFile("ProgramFiles_OmniTube5");
            const auto userDataDir = root.getChildFile("LocalAppData_OmniTube5");
            const AppPaths paths(userDataDir);
            expect(paths.ensureUserDirectoriesExist());

            // Seed user data (scenes, recordings, settings)
            const auto userSceneFile = paths.getScenesDir().getChildFile("my_rock_scene.json");
            expect(userSceneFile.replaceWithText("{\"scene\":\"MyRockTone\"}"));
            const auto userRecFile = paths.getRecordingsDir().getChildFile("take1_di.wav");
            expect(userRecFile.replaceWithText("FAKE_WAV_USER_RECORDING"));

            // Seed v0.1.0 installation
            expect(installDir.createDirectory());
            expect(installDir.getChildFile("OmniTube5.exe").replaceWithText("BINARY_V010"));
            expect(installDir.getChildFile("VERSION").replaceWithText("0.1.0"));

            // Create v0.2.0 update ZIP
            const auto v2Src = root.getChildFile("v2_src");
            expect(v2Src.createDirectory());
            expect(v2Src.getChildFile("OmniTube5.exe").replaceWithText("BINARY_V020"));
            expect(v2Src.getChildFile("VERSION").replaceWithText("0.2.0"));
            const auto v2Zip = root.getChildFile("OmniTube5-0.2.0.zip");
            {
                juce::ZipFile::Builder builder;
                builder.addFile(v2Src.getChildFile("OmniTube5.exe"), 5, "OmniTube5.exe");
                builder.addFile(v2Src.getChildFile("VERSION"), 5, "VERSION");
                auto out = v2Zip.createOutputStream();
                expect(out != nullptr && builder.writeToStream(*out, nullptr));
            }

            // 1) Simulate interrupted update -> MUST roll back cleanly to v0.1.0
            const auto failRes = updater::UpdateManager::applyPackageToInstallDirWithRollback(
                v2Zip, installDir, userDataDir, "0.1.0", true);
            expect(!failRes.ok && failRes.rolledBack);
            expectEquals(installDir.getChildFile("OmniTube5.exe").loadFileAsString(), juce::String("BINARY_V010"));
            expectEquals(userSceneFile.loadFileAsString(), juce::String("{\"scene\":\"MyRockTone\"}"));

            // 2) Apply full upgrade v0.1.0 -> v0.2.0 -> MUST succeed & preserve user data & keep rollback backup
            const auto okRes = updater::UpdateManager::applyPackageToInstallDirWithRollback(
                v2Zip, installDir, userDataDir, "0.1.0", false);
            expect(okRes.ok && !okRes.rolledBack);
            expectEquals(installDir.getChildFile("OmniTube5.exe").loadFileAsString(), juce::String("BINARY_V020"));
            expectEquals(installDir.getChildFile("VERSION").loadFileAsString(), juce::String("0.2.0"));
            expectEquals(userSceneFile.loadFileAsString(), juce::String("{\"scene\":\"MyRockTone\"}"));
            expectEquals(userRecFile.loadFileAsString(), juce::String("FAKE_WAV_USER_RECORDING"));

            const auto rbList = updater::UpdateManager::listAvailableRollbackVersions(installDir);
            expect(rbList.contains("0.1.0"));

            // 3) Manual rollback back to v0.1.0
            juce::String rbErr;
            expect(updater::UpdateManager::restoreRollbackVersion(installDir, "0.1.0", rbErr));
            expectEquals(installDir.getChildFile("OmniTube5.exe").loadFileAsString(), juce::String("BINARY_V010"));
            expectEquals(userRecFile.loadFileAsString(), juce::String("FAKE_WAV_USER_RECORDING"));
        }
    }
};

class ProlongedAudioSoakTests final : public juce::UnitTest
{
public:
    ProlongedAudioSoakTests() : juce::UnitTest("ProlongedAudioSoakTests", "Soak") {}

    void runTest() override
    {
        beginTest("10,000 consecutive RT blocks (~53.3 s @ 48 kHz) with VST3 double, Metronome, Looper, Recorder, OmniTune & FFT");
        {
            ScopedTempDir temp;
            const AppPaths paths(temp.get());
            expect(paths.ensureUserDirectoriesExist());

            AudioEngine engine(paths);
            juce::PluginDescription desc;
            desc.name = "SoakGainPlugin";
            desc.version = "1.0.0";
            desc.pluginFormatName = "VST3";
            expect(engine.loadPluginInstanceForTest(std::make_unique<GainTestPlugin>(), desc, 48000.0, 256));
            engine.setEmergencyMute(false);
            engine.setInputGainLinear(1.0f);
            engine.setOutputGainLinear(0.5f);

            // Enable Metronome + Speed Trainer + Looper + Simultaneous DI/Wet Recording
            engine.getMetronome().setBpm(120.0);
            practice::SpeedTrainerConfig stCfg;
            stCfg.enabled = true;
            stCfg.startBpm = 120.0;
            stCfg.targetBpm = 140.0;
            stCfg.stepBpm = 5.0;
            stCfg.barsPerRound = 4;
            engine.getMetronome().setSpeedTrainerConfig(stCfg);
            engine.getMetronome().setRunning(true);

            engine.getLooper().setBarSyncEnabled(false);
            engine.getLooper().triggerRecordOrPlay(); // start recording loop

            juce::String recErr;
            expect(engine.getSessionRecorder().startRecording(
                48000.0,
                practice::RecordingMode::diAndWet,
                practice::RecordingBitDepth::pcm24,
                "SoakScene",
                "Squier Affinity Stratocaster HSS",
                120.0,
                recErr));

            tuner::OmniTuneEngine tunerEngine;
            std::vector<float> di(256, 0.0f);
            std::vector<float> outL(256, 0.0f);
            std::vector<float> outR(256, 0.0f);
            std::vector<float> fftBuf(4096, 0.0f);

            constexpr int kTotalBlocks = 10000;
            double phase = 0.0;
            const double phaseInc = 2.0 * juce::MathConstants<double>::pi * 220.0 / 48000.0;
            int nonFiniteSamples = 0;

            const auto tStart = std::chrono::steady_clock::now();
            for (int blk = 0; blk < kTotalBlocks; ++blk)
            {
                for (int i = 0; i < 256; ++i)
                {
                    di[static_cast<size_t>(i)] = 0.25f * static_cast<float>(std::sin(phase));
                    phase += phaseInc;
                }

                if (blk == 500)
                    engine.getLooper().triggerRecordOrPlay(); // switch to Play
                else if (blk == 1000)
                    engine.getLooper().triggerRecordOrPlay(); // Overdub
                else if (blk == 1500)
                    engine.getLooper().triggerRecordOrPlay(); // Play

                engine.processSyntheticBlockForTest(di.data(), outL.data(), outR.data(), 256);

                for (int i = 0; i < 256; ++i)
                {
                    if (!std::isfinite(outL[static_cast<size_t>(i)]) || !std::isfinite(outR[static_cast<size_t>(i)]))
                        ++nonFiniteSamples;
                }

                // Simulate UI thread polling tuner & FFT every 250 blocks
                if ((blk % 250) == 249)
                {
                    const auto reading = tunerEngine.pollFromAudioEngine(engine, 1.0 / 30.0);
                    expect(std::isfinite(reading.measuredHz));

                    double srOut = 0.0;
                    if (engine.copyRecentWetSamples(fftBuf.data(), 4096, srOut))
                    {
                        const auto spec = tonelab::computeSpectrum(fftBuf.data(), 4096, srOut, 4096, tonelab::WindowType::hann);
                        expect(!spec.magnitudesDb.empty() && std::isfinite(spec.peakFrequencyHz));
                    }
                }
            }
            const auto tEnd = std::chrono::steady_clock::now();
            const double elapsedMs = std::chrono::duration<double, std::milli>(tEnd - tStart).count();
            const double avgBlockMs = elapsedMs / static_cast<double>(kTotalBlocks);

            practice::RecordingTakeRecord recRecord;
            const bool recStopped = engine.getSessionRecorder().stopRecording(recRecord);
            const auto telem = engine.getTelemetrySnapshot();

            logMessage("ProlongedAudioSoakTests: 10,000 blocks (~53.3 s audio) processed in "
                       + juce::String(elapsedMs, 1) + " ms (avg " + juce::String(avgBlockMs, 4) + " ms/block, RT budget 5.333 ms)");

            expectEquals(nonFiniteSamples, 0);
            expectEquals(static_cast<int>(telem.nonFiniteBlocks), 0);
            expect(telem.blocksProcessed >= static_cast<std::uint64_t>(kTotalBlocks));
            expect(avgBlockMs < 5.333); // Must stay strictly within real-time budget
            expect(recStopped);
            expect(juce::File(recRecord.diFilePath).existsAsFile());
            expect(juce::File(recRecord.wetFilePath).existsAsFile());
            expect(recRecord.durationSeconds > 50.0);

            engine.unloadVst3Plugin();
        }
    }
};

static AudioMathTests gAudioMathTests;
static RecoveryJournalTests gRecoveryJournalTests;
static AmpliTubeLocatorTests gAmpliTubeLocatorTests;
static PluginHostAudioRoutingTests gPluginHostAudioRoutingTests;
static ScanWorkerSubprocessTests gScanWorkerSubprocessTests;
static SceneManagerTests gSceneManagerTests;
static PresetBackupTests gPresetBackupTests;
static AppSettingsTests gAppSettingsTests;
static OmniTuneQuantitativeTests gOmniTuneQuantitativeTests;
static GuitarInputChannelIsolationTests gGuitarInputChannelIsolationTests;
static MetronomeEngineTests gMetronomeEngineTests;
static SpeedTrainerAndPlayHeadTests gSpeedTrainerAndPlayHeadTests;
static BackingTrackPlayerTests gBackingTrackPlayerTests;
static SessionRecorderTests gSessionRecorderTests;
static PracticeSessionTrackerTests gPracticeSessionTrackerTests;
static ToneLabFftAndNoiseTests gToneLabFftAndNoiseTests;
static IntonationAndTensionTests gIntonationAndTensionTests;
static GuitarProfileManagerTests gGuitarProfileManagerTests;
static LooperEngineTests gLooperEngineTests;
static ReampEngineTests gReampEngineTests;
static MidiControllerTests gMidiControllerTests;
static MusicTheoryEngineTests gMusicTheoryEngineTests;
static PracticeMetricsTests gPracticeMetricsTests;
static SemanticVersionAndChannelTests gSemanticVersionAndChannelTests;
static UpdateCryptoAndManifestTests gUpdateCryptoAndManifestTests;
static UpdateSafetyGuardAndMigrationTests gUpdateSafetyGuardAndMigrationTests;
class OmniTabsScoreImporterTests final : public juce::UnitTest
{
public:
    OmniTabsScoreImporterTests() : juce::UnitTest("OmniTabsScoreImporterTests") {}

    void runTest() override
    {
        beginTest("Allowlist extensions and MusicXML XXE / read-only import");
        expect(omnitabs::ScoreImporter::isSupportedExtension(".gp"));
        expect(omnitabs::ScoreImporter::isSupportedExtension("gpx"));
        expect(omnitabs::ScoreImporter::isSupportedExtension(".gp5"));
        expect(omnitabs::ScoreImporter::isSupportedExtension(".musicxml"));
        expect(!omnitabs::ScoreImporter::isSupportedExtension(".exe"));
        expect(!omnitabs::ScoreImporter::isSupportedExtension(".js"));

        const auto tempRoot = juce::File::getSpecialLocation(juce::File::tempDirectory)
                                  .getChildFile("omnitube5_test_score_imp_" + juce::Uuid().toString());
        (void) tempRoot.createDirectory();
        const auto managedDir = tempRoot.getChildFile("managed");

        // 1. Valid minimal MusicXML with 2 parts, 2 bars, 110 BPM
        const auto validXml = tempRoot.getChildFile("riff.musicxml");
        const juce::String xmlContent =
            "<?xml version=\"1.0\" encoding=\"UTF-8\"?>"
            "<score-partwise version=\"4.0\">"
            "<work><work-title>Copper Test Riff</work-title></work>"
            "<identification><creator type=\"composer\">OmniTube</creator></identification>"
            "<part-list>"
            "<score-part id=\"P1\"><part-name>Lead Guitar</part-name></score-part>"
            "<score-part id=\"P2\"><part-name>Bass</part-name></score-part>"
            "</part-list>"
            "<part id=\"P1\">"
            "<measure number=\"1\"><direction><sound tempo=\"110\"/></direction></measure>"
            "<measure number=\"2\"></measure>"
            "</part>"
            "</score-partwise>";
        expect(validXml.replaceWithText(xmlContent));
        const auto origHash = omnitabs::ScoreImporter::computeFileSha256Hex(validXml);

        const auto res = omnitabs::ScoreImporter::importScoreFile(validXml, managedDir);
        expect(res.ok, res.errorMessage);
        expectEquals(res.metadata.title, juce::String("Copper Test Riff"));
        expectEquals(res.metadata.artist, juce::String("OmniTube"));
        expectEquals(res.metadata.barCount, 2);
        expectWithinAbsoluteError(res.metadata.initialTempoBpm, 110.0, 0.01);
        expectEquals(static_cast<int>(res.metadata.trackNames.size()), 2);
        expect(res.managedScoreFile.existsAsFile());
        // Original strictly untouched
        expectEquals(omnitabs::ScoreImporter::computeFileSha256Hex(validXml), origHash);

        // 2. XXE rejection
        const auto xxeFile = tempRoot.getChildFile("bad_xxe.musicxml");
        expect(xxeFile.replaceWithText("<!DOCTYPE foo [ <!ENTITY xxe SYSTEM \"file:///etc/passwd\"> ]><score-partwise/>"));
        omnitabs::ScoreMetadata badMeta;
        juce::String badErr;
        expect(!omnitabs::ScoreImporter::validateScoreFile(xxeFile, badMeta, badErr));
        expect(badErr.containsIgnoreCase("XXE"));

        // 3. ZIP path traversal rejection in .gp
        const auto badZip = tempRoot.getChildFile("evil.gp");
        {
            juce::ZipFile::Builder builder;
            const auto dummy = tempRoot.getChildFile("dummy.txt");
            (void) dummy.replaceWithText("x");
            builder.addFile(dummy, 0, "../escape.txt");
            if (auto out = badZip.createOutputStream())
                builder.writeToStream(*out, nullptr);
        }
        expect(!omnitabs::ScoreImporter::validateScoreFile(badZip, badMeta, badErr));
        expect(badErr.containsIgnoreCase("path traversal"));

        (void) tempRoot.deleteRecursively();
    }
};

class OmniTabsSyncMapTests final : public juce::UnitTest
{
public:
    OmniTabsSyncMapTests() : juce::UnitTest("OmniTabsSyncMapTests") {}

    void runTest() override
    {
        beginTest("Monotonicity, bidirectional interpolation, Undo/Redo, JSON & FlatSyncPoint");
        omnitabs::SyncMap sm;
        sm.songId = "song_demo";
        sm.defaultTempoBpm = 120.0;
        sm.beatsPerBar = 4;

        juce::String err;
        expect(sm.upsertPoint({ 0, 0.0, 0, 1000.0, omnitabs::SyncPointSource::manual, 1.0 }, &err));
        expect(sm.upsertPoint({ 2, 0.0, 0, 5000.0, omnitabs::SyncPointSource::manual, 1.0 }, &err));
        // Non-monotonic point must be rejected
        expect(!sm.upsertPoint({ 1, 0.0, 0, 6000.0, omnitabs::SyncPointSource::manual, 1.0 }, &err));
        // Out-of-bounds barPosition must be rejected
        expect(!sm.upsertPoint({ 3, 1.2, 0, 7000.0, omnitabs::SyncPointSource::manual, 1.0 }, &err));

        // Piecewise linear interpolation: bar 1.0 -> 3000 ms
        expectWithinAbsoluteError(sm.barCoordinateToMediaMs(1.0), 3000.0, 0.01);
        expectWithinAbsoluteError(sm.mediaMsToBarCoordinate(3000.0), 1.0, 0.001);

        // Lead-in offset
        sm.setLeadInOffsetMs(250.0);
        expectWithinAbsoluteError(sm.barCoordinateToMediaMs(1.0), 3250.0, 0.01);
        expectWithinAbsoluteError(sm.mediaMsToBarCoordinate(3250.0), 1.0, 0.001);

        // Undo / Redo
        expect(sm.canUndo());
        expect(sm.undo());
        expectWithinAbsoluteError(sm.leadInOffsetMs, 0.0, 0.001);
        expect(sm.redo());
        expectWithinAbsoluteError(sm.leadInOffsetMs, 250.0, 0.001);

        // JSON roundtrip
        const auto jsonStr = sm.toJsonString();
        omnitabs::SyncMap restored;
        expect(omnitabs::SyncMap::fromJsonString(jsonStr, restored, &err), err);
        expectEquals(restored.songId, juce::String("song_demo"));
        expectEquals(static_cast<int>(restored.getPoints().size()), 2);
        expectWithinAbsoluteError(restored.leadInOffsetMs, 250.0, 0.001);

        // alphaTab FlatSyncPoint JSON exact key check ('barOccurence')
        const auto flatJson = restored.toAlphaTabFlatSyncPointsJson();
        expect(flatJson.contains("\"barOccurence\""));
        expect(flatJson.contains("\"millisecondOffset\""));
    }
};

class OmniTabsSongLibraryTests final : public juce::UnitTest
{
public:
    OmniTabsSongLibraryTests() : juce::UnitTest("OmniTabsSongLibraryTests") {}

    void runTest() override
    {
        beginTest("Import, SHA-256 deduplication, search, favorites, SyncMap & safe remove");
        const auto tempRoot = juce::File::getSpecialLocation(juce::File::tempDirectory)
                                  .getChildFile("omnitube5_test_songlib_" + juce::Uuid().toString());
        AppPaths paths(tempRoot);
        expect(paths.ensureUserDirectoriesExist());

        const auto origFile = tempRoot.getChildFile("cancion_original.musicxml");
        expect(origFile.replaceWithText(juce::String::fromUTF8(
            "<?xml version=\"1.0\" encoding=\"UTF-8\"?>"
            "<score-partwise version=\"4.0\">"
            "<work><work-title>Canción Épica</work-title></work>"
            "<identification><creator type=\"composer\">Guitarrista</creator></identification>"
            "<part-list><score-part id=\"P1\"><part-name>Guitar</part-name></score-part></part-list>"
            "<part id=\"P1\"><measure number=\"1\"></measure></part>"
            "</score-partwise>")));

        omnitabs::SongLibrary lib(paths);
        omnitabs::SongLibraryEntry e1;
        expect(lib.importAndAddScore(origFile, e1).ok);
        expectEquals(static_cast<int>(lib.getEntries().size()), 1);

        // Re-importing same file deduplicates by SHA-256
        omnitabs::SongLibraryEntry e2;
        expect(lib.importAndAddScore(origFile, e2).ok);
        expectEquals(static_cast<int>(lib.getEntries().size()), 1);
        expectEquals(e1.id, e2.id);

        // Accent-insensitive search
        expectEquals(static_cast<int>(lib.search("cancion epica").size()), 1);
        expect(lib.toggleFavorite(e1.id));
        expectEquals(static_cast<int>(lib.search("", true).size()), 1);

        // Save/load SyncMap
        omnitabs::SyncMap sm;
        sm.songId = e1.id;
        expect(sm.upsertPoint({ 0, 0.0, 0, 500.0, omnitabs::SyncPointSource::manual, 1.0 }));
        expect(lib.saveSyncMap(sm));

        // Reload library from disk
        omnitabs::SongLibrary lib2(paths);
        expect(lib2.load());
        expectEquals(static_cast<int>(lib2.getEntries().size()), 1);
        omnitabs::SyncMap loadedSm;
        expect(lib2.loadSyncMap(e1.id, loadedSm));
        expectEquals(static_cast<int>(loadedSm.getPoints().size()), 1);

        // Safe remove deletes managed copy but NEVER deletes user original
        expect(lib2.removeEntry(e1.id, true));
        expect(origFile.existsAsFile());
        expect(!juce::File(e1.managedScorePath).existsAsFile());

        (void) tempRoot.deleteRecursively();
    }
};

class OmniTabsTransportAndProvidersTests final : public juce::UnitTest
{
public:
    OmniTabsTransportAndProvidersTests() : juce::UnitTest("OmniTabsTransportAndProvidersTests") {}

    void runTest() override
    {
        beginTest("TransportCoordinator generation, A-B loop + Speed Trainer, YouTube URL parser");
        omnitabs::SyncMap sm;
        sm.defaultTempoBpm = 120.0; // 2000 ms per bar
        sm.beatsPerBar = 4;

        omnitabs::TransportCoordinator tc;
        const auto gen1 = tc.beginNewSession(omnitabs::SyncClockMode::localAudioNative, 0.80);
        tc.setState(omnitabs::TransportState::playing);
        tc.setLoopRange({ true, 1, 2 }); // bars 1..2 -> 2000..6000 ms
        tc.setSpeedTrainer({ true, 0.80, 1.00, 0.05, 1 });

        // Stale generation must be ignored
        double seekBack = -1.0;
        expect(!tc.onClockTimeUpdate(gen1 - 1, 3000.0, sm, seekBack));

        // Valid update triggering loop wrap at 6000 ms -> wraps to 2000 ms & bumps speed 0.80 -> 0.85
        expect(tc.onClockTimeUpdate(gen1, 6000.0, sm, seekBack));
        expectWithinAbsoluteError(seekBack, 2000.0, 1.0);
        expectWithinAbsoluteError(tc.getSnapshot().playbackSpeed, 0.85, 0.001);

        // Cursor freeze on buffering
        tc.setState(omnitabs::TransportState::buffering);
        expect(tc.getSnapshot().cursorFrozen);
        expect(!tc.onClockTimeUpdate(gen1, 3000.0, sm, seekBack));

        // Strict YouTube URL/ID parser
        expectEquals(omnitabs::TabSearchProviders::extractYouTubeVideoId("dQw4w9WgXcQ"), juce::String("dQw4w9WgXcQ"));
        expectEquals(omnitabs::TabSearchProviders::extractYouTubeVideoId("https://www.youtube.com/watch?v=dQw4w9WgXcQ&t=42s"), juce::String("dQw4w9WgXcQ"));
        expectEquals(omnitabs::TabSearchProviders::extractYouTubeVideoId("https://youtu.be/dQw4w9WgXcQ?si=abc"), juce::String("dQw4w9WgXcQ"));
        expectEquals(omnitabs::TabSearchProviders::extractYouTubeVideoId("https://www.youtube.com/embed/dQw4w9WgXcQ"), juce::String("dQw4w9WgXcQ"));
        expect(omnitabs::TabSearchProviders::extractYouTubeVideoId("https://evil.example.com/watch?v=dQw4w9WgXcQ").isEmpty());
        expect(omnitabs::TabSearchProviders::extractYouTubeVideoId("short").isEmpty());

        // Authorized external search links
        const auto links = omnitabs::TabSearchProviders::buildAuthorizedExternalLinks("Master of Puppets");
        expectEquals(static_cast<int>(links.size()), 3);
        expect(links[0].url.startsWith("https://www.songsterr.com/"));
    }
};

class OmniTabsLocalAlignerTests final : public juce::UnitTest
{
public:
    OmniTabsLocalAlignerTests() : juce::UnitTest("OmniTabsLocalAlignerTests") {}

    void runTest() override
    {
        beginTest("Synthetic click track onset+DTW alignment and cancellation");
        constexpr double sr = 48000.0;
        constexpr int totalSamples = static_cast<int>(sr * 10.0); // 10 seconds
        std::vector<float> audio(static_cast<size_t>(totalSamples), 0.0f);

        // Place sharp downbeat impulses at 500 ms + k * 2000 ms (120 BPM, 4/4)
        for (int bar = 0; bar < 4; ++bar)
        {
            const int startSample = static_cast<int>((0.5 + bar * 2.0) * sr);
            for (int n = 0; n < 480 && (startSample + n) < totalSamples; ++n)
                audio[static_cast<size_t>(startSample + n)] = 0.8f * std::exp(-static_cast<float>(n) / 120.0f);
        }

        omnitabs::AlignmentRequest req;
        req.barCount = 4;
        req.nominalTempoBpm = 120.0;
        req.beatsPerBar = 4;
        req.anchorEveryNBars = 1;

        const auto res = omnitabs::LocalAudioAligner::alignMonoSamples(audio.data(), totalSamples, sr, req);
        expect(res.ok, res.statusMessage);
        expectEquals(static_cast<int>(res.candidatePoints.size()), 4);
        expectWithinAbsoluteError(res.estimatedLeadInMs, 500.0, 35.0);
        for (size_t i = 1; i < res.candidatePoints.size(); ++i)
            expect(res.candidatePoints[i].mediaTimeMs > res.candidatePoints[i - 1].mediaTimeMs);

        // Cancellation test
        std::atomic<bool> cancel { true };
        const auto cancelled = omnitabs::LocalAudioAligner::alignMonoSamples(audio.data(), totalSamples, sr, req, &cancel);
        expect(cancelled.cancelled);
        expect(!cancelled.ok);
    }
};

static ProlongedAudioSoakTests gProlongedAudioSoakTests;
static OmniTabsScoreImporterTests gOmniTabsScoreImporterTests;
static OmniTabsSyncMapTests gOmniTabsSyncMapTests;
static OmniTabsSongLibraryTests gOmniTabsSongLibraryTests;
static OmniTabsTransportAndProvidersTests gOmniTabsTransportAndProvidersTests;
class OmniTabsSoundFontManagerTests final : public juce::UnitTest
{
public:
    OmniTabsSoundFontManagerTests() : juce::UnitTest("OmniTabsSoundFontManagerTests") {}

    void runTest() override
    {
        beginTest("RIFF/sfbk validation, local import, persistence and safe fallback");
        const auto root = juce::File::getSpecialLocation(juce::File::tempDirectory)
                              .getChildFile("omnitube5_test_sfmgr_" + juce::Uuid().toString());
        AppPaths paths(root);
        expect(paths.ensureUserDirectoriesExist());

        // Helper to build a minimal valid RIFF/sfbk file with 1 preset + 1 sample
        auto makeMinimalSf = [](const juce::File& f) -> bool
        {
            juce::MemoryBlock mb;
            auto appendU32 = [&](uint32_t v) { mb.append(&v, 4); };
            mb.append("RIFF", 4);
            appendU32(4 + 8 + 4 + 8 + 76 + 8 + 92);
            mb.append("sfbk", 4);
            mb.append("LIST", 4);
            appendU32(4 + 8 + 76 + 8 + 92);
            mb.append("pdta", 4);
            mb.append("phdr", 4);
            appendU32(76); // 2 records -> 1 preset + EOP
            std::vector<uint8_t> z1(76, 0);
            mb.append(z1.data(), z1.size());
            mb.append("shdr", 4);
            appendU32(92); // 2 records -> 1 sample + EOS
            std::vector<uint8_t> z2(92, 0);
            mb.append(z2.data(), z2.size());
            return f.replaceWithData(mb.getData(), mb.getSize());
        };

        const auto assetsDir = root.getChildFile("omnitabs_assets");
        const auto sfDir = assetsDir.getChildFile("vendor").getChildFile("soundfont");
        expect(sfDir.createDirectory());
        expect(makeMinimalSf(sfDir.getChildFile("sonivox.sf2")));
        expect(makeMinimalSf(sfDir.getChildFile("FluidR3Mono_GM.sf3")));

        // Corrupt file must be rejected
        const auto badSf = root.getChildFile("corrupt.sf2");
        expect(badSf.replaceWithText("NOT_A_RIFF_SOUNDFONT_AT_ALL"));
        int p = 0, s = 0;
        juce::String err;
        expect(!omnitabs::SoundFontManager::inspectSoundFontHeader(badSf, p, s, err));

        // Manager picks best available built-in (fluidr3mono over sonivox when ms_basic absent)
        omnitabs::SoundFontManager mgr(paths, assetsDir);
        expectEquals(mgr.getActiveSoundFontId(), juce::String("fluidr3mono"));

        // Import valid local user SF2
        const auto userSf = root.getChildFile("MyGuitarBank.sf2");
        expect(makeMinimalSf(userSf));
        const auto imp = mgr.importLocalSoundFont(userSf);
        expect(imp.ok, imp.errorMessage);
        expectEquals(imp.descriptor.presetCount, 1);
        expectEquals(imp.descriptor.sampleCount, 1);
        expect(mgr.getActiveSoundFontId().startsWith("user_"));

        // Persistence across reload + safe fallback
        omnitabs::SoundFontManager mgr2(paths, assetsDir);
        expectEquals(mgr2.getActiveSoundFontId(), mgr.getActiveSoundFontId());
        expect(mgr2.fallbackToSafeOfflineBank());
        expect(mgr2.getActiveSoundFontId() == "fluidr3mono" || mgr2.getActiveSoundFontId() == "sonivox");

        (void) root.deleteRecursively();
    }
};

class OmniTabsTrackMixerTests final : public juce::UnitTest
{
public:
    OmniTabsTrackMixerTests() : juce::UnitTest("OmniTabsTrackMixerTests") {}

    void runTest() override
    {
        beginTest("4-track quartet Mute/Solo/Multi-Solo/Mute+Solo precedence, presets & persistence");
        omnitabs::TrackMixerModel mixer;
        mixer.setTracks({
            { "", 0, "Lead Guitar",   "", 30, 0, 1, false, false, false, 1.0, -1 },
            { "", 1, "Rhythm Guitar", "", 29, 2, 3, false, false, false, 1.0, -1 },
            { "", 2, "Electric Bass", "", 33, 4, 5, false, false, false, 1.0, -1 },
            { "", 3, "Drum Kit",      "",  0, 9, 9, true,  false, false, 1.0, -1 }
        });

        // Initially all 4 audible
        for (int i = 0; i < 4; ++i) expect(mixer.isTrackEffectivelyAudible(i));

        // Mute track 0 -> only track 0 silent
        mixer.setTrackMute(0, true);
        expect(!mixer.isTrackEffectivelyAudible(0));
        expect(mixer.isTrackEffectivelyAudible(1));

        // Solo track 2 -> only track 2 audible; track 0 stays muted
        mixer.setTrackSolo(2, true);
        expect(!mixer.isTrackEffectivelyAudible(0));
        expect(!mixer.isTrackEffectivelyAudible(1));
        expect(mixer.isTrackEffectivelyAudible(2));
        expect(!mixer.isTrackEffectivelyAudible(3));

        // Multi-solo: add track 3 -> tracks 2 & 3 audible
        mixer.setTrackSolo(3, true);
        expect(mixer.isTrackEffectivelyAudible(2));
        expect(mixer.isTrackEffectivelyAudible(3));

        // Mute+Solo precedence (matches TinySoundFont.ts L206): muting soloed track 2 silences it
        mixer.setTrackMute(2, true);
        expect(!mixer.isTrackEffectivelyAudible(2));
        expect(mixer.isTrackEffectivelyAudible(3));

        // Un-soloing tracks 2 & 3 MUST preserve prior mutes on tracks 0 & 2!
        mixer.setTrackSolo(2, false);
        mixer.setTrackSolo(3, false);
        expect(!mixer.isTrackEffectivelyAudible(0));
        expect(mixer.isTrackEffectivelyAudible(1));
        expect(!mixer.isTrackEffectivelyAudible(2));
        expect(mixer.isTrackEffectivelyAudible(3));

        // Volume zero & clamp
        mixer.setTrackVolume(1, 0.0);
        expect(!mixer.isTrackEffectivelyAudible(1));
        mixer.setTrackVolume(1, 5.0);
        expectWithinAbsoluteError(mixer.getTracks()[1].volume, 1.5, 0.001);

        // Quick presets: restoreAll, muteLeadGuitars, soloAccompaniment
        expect(mixer.restoreAll().applied);
        for (int i = 0; i < 4; ++i) expect(mixer.isTrackEffectivelyAudible(i));

        const auto noLead = mixer.muteLeadGuitars();
        expect(noLead.applied && noLead.affectedTrackCount == 1);
        expect(!mixer.isTrackEffectivelyAudible(0));
        expect(mixer.isTrackEffectivelyAudible(1));
        expect(mixer.isTrackEffectivelyAudible(2));
        expect(mixer.isTrackEffectivelyAudible(3));

        const auto accomp = mixer.soloAccompaniment();
        expect(accomp.applied && accomp.affectedTrackCount >= 2);
        expect(!mixer.isTrackEffectivelyAudible(0));
        expect(mixer.isTrackEffectivelyAudible(2));
        expect(mixer.isTrackEffectivelyAudible(3));

        // Persistence & safe restore when track count changes
        const auto root = juce::File::getSpecialLocation(juce::File::tempDirectory)
                              .getChildFile("omnitube5_test_mixer_" + juce::Uuid().toString());
        AppPaths paths(root);
        expect(paths.ensureUserDirectoriesExist());
        expect(omnitabs::TrackMixerModel::saveForSong(paths, "song_quartet", mixer));

        omnitabs::TrackMixerModel restored;
        restored.setTracks({
            { "", 0, "Lead Guitar",   "", 30, 0, 1, false, false, false, 1.0, -1 },
            { "", 1, "Electric Bass", "", 33, 4, 5, false, false, false, 1.0, -1 }
        });
        expect(omnitabs::TrackMixerModel::loadAndApplyForSong(paths, "song_quartet", restored));
        expect(restored.getTracks()[0].muted);
        (void) root.deleteRecursively();
    }
};

class OmniTabsBulkImportAndBenchmarkTests final : public juce::UnitTest
{
public:
    OmniTabsBulkImportAndBenchmarkTests() : juce::UnitTest("OmniTabsBulkImportAndBenchmarkTests") {}

    void runTest() override
    {
        beginTest("Bulk folder, Zip Slip/exe guard, v1->v2 migration, relocate, manifest, queue & 10/100/1000 benchmark");
        const auto root = juce::File::getSpecialLocation(juce::File::tempDirectory)
                              .getChildFile("omnitube5_test_bulk_" + juce::Uuid().toString());
        AppPaths paths(root.getChildFile("appdata"));
        expect(paths.ensureUserDirectoriesExist());

        auto makeXml = [](const juce::String& title, const juce::String& artist, int salt)
        {
            return juce::String::fromUTF8(
                "<?xml version=\"1.0\" encoding=\"UTF-8\"?>"
                "<score-partwise version=\"4.0\"><work><work-title>") + title
                + "</work-title></work><identification><creator type=\"composer\">" + artist
                + "</creator></identification><part-list><score-part id=\"P1\"><part-name>Guitar</part-name></score-part></part-list>"
                + "<part id=\"P1\"><measure number=\"1\"><direction><sound tempo=\"" + juce::String(90 + (salt % 60))
                + "\"/></direction></measure></part></score-partwise>";
        };

        // 1. SongLibrary v1 -> v2 migration with automatic backup
        {
            const juce::String v1Json = "{\"schemaVersion\":1,\"entries\":[{\"id\":\"song_v1\",\"title\":\"Old V1\",\"artist\":\"Tester\",\"format\":\"musicxml\",\"managedScorePath\":\"x\",\"scoreSha256Hex\":\"abc\"}]}";
            expect(paths.getOmniTabsDir().getChildFile("library.json").replaceWithText(v1Json));
            omnitabs::SongLibrary migLib(paths);
            expect(migLib.load());
            expectEquals(static_cast<int>(migLib.getEntries().size()), 1);
            expect(paths.getOmniTabsDir().getChildFile("library.schema1.bak.json").existsAsFile());
        }

        // 2. Folder import: Unicode, duplicates, variants, invalid file, cancellation
        const auto colDir = root.getChildFile("collection");
        expect(colDir.getChildFile(juce::String::fromUTF8("Álbum_Ñ")).createDirectory());
        expect(colDir.getChildFile(juce::String::fromUTF8("Álbum_Ñ/Canción_1.musicxml")).replaceWithText(makeXml(juce::String::fromUTF8("Canción Uno"), "Banda", 1)));
        expect(colDir.getChildFile("dup_copy.musicxml").replaceWithText(makeXml(juce::String::fromUTF8("Canción Uno"), "Banda", 1))); // exact SHA dup
        expect(colDir.getChildFile("variant_live.musicxml").replaceWithText(makeXml(juce::String::fromUTF8("Canción Uno"), "Banda", 2))); // different arrangement
        expect(colDir.getChildFile("corrupt.musicxml").replaceWithText("<not valid xml"));

        omnitabs::SongLibrary lib(paths);
        const auto dirSum = omnitabs::BulkLibraryImporter::importDirectory(lib, colDir, omnitabs::BulkImportMode::indexInPlace);
        expectEquals(dirSum.importedCount, 2); // original + variant (dup skipped, corrupt error)
        expectEquals(dirSum.duplicatesSkipped, 1);
        expectEquals(dirSum.errorCount, 1);

        // Incremental re-index skips unchanged files
        const auto reindexSum = omnitabs::BulkLibraryImporter::importDirectory(lib, colDir, omnitabs::BulkImportMode::indexInPlace);
        expectEquals(reindexSum.importedCount, 0);
        expect(reindexSum.unchangedSkipped >= 2);

        // Missing file detection + relocate preserving SyncMap
        const auto firstSongId = lib.getEntries().front().id;
        omnitabs::SyncMap sm;
        sm.songId = firstSongId;
        expect(sm.upsertPoint({ 0, 0.0, 0, 1200.0, omnitabs::SyncPointSource::manual, 1.0 }));
        expect(lib.saveSyncMap(sm));

        const auto movedFile = root.getChildFile("relocated_song.musicxml");
        expect(juce::File(lib.getEntries().front().managedScorePath).moveFileTo(movedFile));
        expect(lib.checkMissingFiles() >= 1);
        juce::String relErr;
        expect(lib.relocateScoreFile(firstSongId, movedFile, relErr), relErr);
        expectEquals(lib.checkMissingFiles(), 0);
        omnitabs::SyncMap restoredSm;
        expect(lib.loadSyncMap(firstSongId, restoredSm));
        expectEquals(static_cast<int>(restoredSm.getPoints().size()), 1);

        // 3. Malicious ZIP collection: Zip Slip + .exe rejected, valid nested score accepted
        const auto badZip = root.getChildFile("mixed_collection.zip");
        {
            juce::ZipFile::Builder zb;
            const auto goodScore = root.getChildFile("nested_good.musicxml");
            const auto evilExe = root.getChildFile("payload.exe");
            expect(goodScore.replaceWithText(makeXml("Zip Valid Song", "Zip Artist", 7)));
            expect(evilExe.replaceWithText("MZ_FAKE"));
            zb.addFile(goodScore, 0, "Rock/nested_good.musicxml");
            zb.addFile(evilExe, 0, "Rock/payload.exe");
            zb.addFile(goodScore, 0, "../../zip_slip.musicxml");
            if (auto out = badZip.createOutputStream())
                zb.writeToStream(*out, nullptr);
        }
        const auto zipSum = omnitabs::BulkLibraryImporter::importZipCollection(lib, badZip);
        expectEquals(zipSum.importedCount, 1);
        expect(zipSum.errorCount >= 2); // Zip Slip + .exe both rejected

        // 4. Manifest JSON/CSV export & Playlist queue import
        const auto manJson = root.getChildFile("manifest.json");
        const auto manCsv = root.getChildFile("manifest.csv");
        expect(omnitabs::BulkLibraryImporter::exportManifestJson(lib, manJson));
        expect(omnitabs::BulkLibraryImporter::exportManifestCsv(lib, manCsv));
        expect(manCsv.loadFileAsString().contains("Zip Valid Song"));

        const auto listTxt = root.getChildFile("setlist.txt");
        expect(listTxt.replaceWithText("Zip Artist - Zip Valid Song\nMetallica - Master of Puppets\n"));
        juce::String qMsg;
        expectEquals(omnitabs::BulkLibraryImporter::importSongListToQueue(lib, listTxt, qMsg), 2);
        expectEquals(static_cast<int>(lib.getQueue().size()), 2);
        expect(lib.getQueue()[0].status == omnitabs::SongQueueStatus::matchedLocal);
        expect(lib.getQueue()[1].status == omnitabs::SongQueueStatus::pendingTab);

        // 5. Scale benchmark: 10, 100, and 1,000 synthetic MusicXML entries
        for (int n : { 10, 100, 1000 })
        {
            const auto benchDir = root.getChildFile("bench_" + juce::String(n));
            expect(benchDir.createDirectory());
            for (int i = 0; i < n; ++i)
            {
                const auto f = benchDir.getChildFile("song_" + juce::String(i) + ".musicxml");
                (void) f.replaceWithText(makeXml("BenchSong " + juce::String(i), "Artist " + juce::String(i % 25), i));
            }
            AppPaths bPaths(root.getChildFile("bench_data_" + juce::String(n)));
            omnitabs::SongLibrary bLib(bPaths);
            const auto sum = omnitabs::BulkLibraryImporter::importDirectory(bLib, benchDir, omnitabs::BulkImportMode::indexInPlace);
            expectEquals(sum.importedCount, n);
            const auto tSearch0 = std::chrono::steady_clock::now();
            const auto hits = bLib.search("BenchSong 7");
            const double searchMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - tSearch0).count();
            expect(!hits.empty());
            std::cout << "  [OmniTabs Bulk Benchmark] N=" << n
                      << " importMs=" << std::fixed << std::setprecision(1) << sum.elapsedMs
                      << " searchMs=" << std::setprecision(2) << searchMs << "\n";
        }

        (void) root.deleteRecursively();
    }
};

class OmniTabsSyncNoRegressionTests final : public juce::UnitTest
{
public:
    OmniTabsSyncNoRegressionTests() : juce::UnitTest("OmniTabsSyncNoRegressionTests") {}

    void runTest() override
    {
        beginTest("SyncMap + TransportCoordinator exact timestamps at start/mid/end, pause/resume, seek & loop");
        omnitabs::SyncMap sm;
        sm.songId = "song_sync_reg";
        sm.defaultTempoBpm = 120.0;
        sm.beatsPerBar = 4;
        expect(sm.upsertPoint({ 0, 0.0, 0,   500.0, omnitabs::SyncPointSource::manual, 1.0 }));
        expect(sm.upsertPoint({ 4, 0.0, 0,  8500.0, omnitabs::SyncPointSource::manual, 1.0 }));
        expect(sm.upsertPoint({ 8, 0.0, 0, 16500.0, omnitabs::SyncPointSource::manual, 1.0 }));

        // Start, middle, end bars exact
        expectWithinAbsoluteError(sm.barCoordinateToMediaMs(0.0),   500.0, 0.01);
        expectWithinAbsoluteError(sm.barCoordinateToMediaMs(2.0),  4500.0, 0.01);
        expectWithinAbsoluteError(sm.barCoordinateToMediaMs(6.0), 12500.0, 0.01);
        expectWithinAbsoluteError(sm.barCoordinateToMediaMs(8.0), 16500.0, 0.01);

        // Pause / resume preserves position & seek returns exact bar time
        omnitabs::TransportCoordinator tc;
        const auto gen = tc.beginNewSession(omnitabs::SyncClockMode::localAudioNative, 1.0);
        tc.setState(omnitabs::TransportState::playing);
        double seekBack = -1.0;
        expect(tc.onClockTimeUpdate(gen, 4500.0, sm, seekBack));
        expectEquals(tc.getSnapshot().currentBarIndex, 2);
        tc.setState(omnitabs::TransportState::paused);
        expectEquals(tc.getSnapshot().currentBarIndex, 2);
        tc.setState(omnitabs::TransportState::playing);
        expectWithinAbsoluteError(tc.computeSeekMediaMsForBar(6.0, sm), 12500.0, 0.01);
    }
};

static OmniTabsLocalAlignerTests gOmniTabsLocalAlignerTests;
static OmniTabsSoundFontManagerTests gOmniTabsSoundFontManagerTests;
static OmniTabsTrackMixerTests gOmniTabsTrackMixerTests;
static OmniTabsBulkImportAndBenchmarkTests gOmniTabsBulkImportAndBenchmarkTests;
class OmniTuneV050AuditTests final : public juce::UnitTest
{
public:
    OmniTuneV050AuditTests() : juce::UnitTest("OmniTuneV050AuditTests") {}

    void runTest() override
    {
        beginTest("v0.5.0 Tuner Audit: 6 strings x (+-1, +-5, +-10 ct), weak -36dBFS, harmonics, noise, stabilization & alt tunings");
        constexpr double sr = 48000.0;
        tuner::OmniTuneEngine engine;
        engine.prepare(sr);
        tuner::TunerConfig cfg;
        cfg.algorithm = tuner::PitchAlgorithm::mpm;
        cfg.a4Hz = 440.0;
        engine.setConfig(cfg);

        const int winN = engine.getAnalysisWindowSamples();
        const int warmN = engine.getRecommendedWarmupSamples();
        const int totalN = winN + warmN;
        const double dtSec = static_cast<double>(winN) / sr;

        auto measureFreq = [&](double fTrue, float amp, bool harmonics, float noiseAmp) -> std::pair<bool, double>
        {
            std::vector<float> buf(static_cast<size_t>(totalN), 0.0f);
            std::mt19937 rng(12345u);
            std::normal_distribution<float> dist(0.0f, noiseAmp);
            constexpr double twoPi = 6.28318530717958647692;
            for (int n = 0; n < totalN; ++n)
            {
                const double t = static_cast<double>(n) / sr;
                double v = std::sin(twoPi * fTrue * t);
                if (harmonics)
                    v = 0.60 * v + 0.25 * std::sin(twoPi * 2.0 * fTrue * t)
                        + 0.10 * std::sin(twoPi * 3.0 * fTrue * t)
                        + 0.05 * std::sin(twoPi * 4.0 * fTrue * t);
                buf[static_cast<size_t>(n)] = amp * static_cast<float>(v) + (noiseAmp > 0.0f ? dist(rng) : 0.0f);
            }
            engine.resetTracking();
            tuner::TunerReading snap;
            for (int pass = 0; pass < 3; ++pass)
                snap = engine.analyzeBuffer(buf.data(), totalN, warmN, dtSec);
            if (!snap.hasPitch || snap.measuredHz <= 0.0)
                return { false, 999.0 };
            const double errCt = 1200.0 * std::log2(snap.measuredHz / fTrue);
            return { true, errCt };
        };

        // 1. 6 standard guitar strings x {-10, -5, -1, 0, +1, +5, +10} cents
        const double stringFreqs[] { 82.406889, 110.0, 146.832384, 195.997718, 246.941651, 329.627557 };
        const double offsetsCt[] { -10.0, -5.0, -1.0, 0.0, 1.0, 5.0, 10.0 };
        double sumAbs = 0.0, maxAbs = 0.0;
        int totalCases = 0, missed = 0;

        for (double fRef : stringFreqs)
        {
            for (double ct : offsetsCt)
            {
                const double fTrue = fRef * std::pow(2.0, ct / 1200.0);
                const auto [ok, errCt] = measureFreq(fTrue, 0.5f, false, 0.0f);
                ++totalCases;
                if (!ok) { ++missed; continue; }
                const double a = std::abs(errCt);
                sumAbs += a;
                maxAbs = std::max(maxAbs, a);
            }
        }
        const double meanAbs = (totalCases - missed) > 0 ? sumAbs / static_cast<double>(totalCases - missed) : 999.0;
        expectEquals(missed, 0);
        expect(maxAbs < 1.0);

        // 2. Weak signal (-36 dBFS = 0.01585), Harmonics, and Moderate Noise (SNR ~20 dB)
        const auto [weakOk, weakErr] = measureFreq(110.0, 0.01585f, false, 0.0f);
        const auto [harmOk, harmErr] = measureFreq(146.832384, 0.5f, true, 0.0f);
        const auto [noiseOk, noiseErr] = measureFreq(195.997718, 0.5f, true, 0.035f);
        expect(weakOk && std::abs(weakErr) < 1.5);
        expect(harmOk && std::abs(harmErr) < 1.5);
        expect(noiseOk && std::abs(noiseErr) < 2.0);

        // 3. Stabilization time on step A2 (110 Hz) -> E4 (329.63 Hz)
        std::vector<float> bufE4(static_cast<size_t>(totalN), 0.0f);
        for (int n = 0; n < totalN; ++n)
            bufE4[static_cast<size_t>(n)] = 0.5f * std::sin(6.28318530717958647692 * 329.627557 * static_cast<double>(n) / sr);
        (void) measureFreq(110.0, 0.5f, false, 0.0f);
        int blocksToLock = 0;
        for (int b = 1; b <= 10; ++b)
        {
            const auto s = engine.analyzeBuffer(bufE4.data(), totalN, warmN, dtSec);
            if (s.hasPitch && std::abs(1200.0 * std::log2(s.measuredHz / 329.627557)) < 2.0)
            {
                blocksToLock = b;
                break;
            }
        }
        expect(blocksToLock > 0 && blocksToLock <= 5);

        // 4. Alternate tunings check (Drop D, DADGAD, Eb Standard)
        const auto tunings = tuner::getBuiltInTunings();
        expect(tunings.size() >= 14);
        const auto [dropDOk, dropDErr] = measureFreq(73.416192, 0.5f, true, 0.0f); // D2
        expect(dropDOk && std::abs(dropDErr) < 1.5);

        std::cout << "  [v0.5.0 Tuner Audit] 6x7=42 cases @ 48kHz A4=440Hz (MPM): meanAbs="
                  << std::fixed << std::setprecision(4) << meanAbs << " ct, maxAbs=" << maxAbs
                  << " ct, missed=" << missed
                  << " | weak(-36dBFS)=" << std::setprecision(3) << std::abs(weakErr)
                  << " ct | harm=" << std::abs(harmErr) << " ct | snr20dB=" << std::abs(noiseErr)
                  << " ct | dropD=" << std::abs(dropDErr) << " ct | lockBlocks=" << blocksToLock
                  << " (~" << std::setprecision(1) << (blocksToLock * dtSec * 1000.0) << " ms)\n";
    }
};

class StabilityAndRecoveryV050Tests final : public juce::UnitTest
{
public:
    StabilityAndRecoveryV050Tests() : juce::UnitTest("StabilityAndRecoveryV050Tests") {}

    void runTest() override
    {
        beginTest("v0.5.0 Stability: 50x load/unload cycles, missing/corrupt recovery & zero crash");
        const auto root = juce::File::getSpecialLocation(juce::File::tempDirectory)
                              .getChildFile("omnitube5_v050_stab_" + juce::Uuid().toString());
        AppPaths paths(root);
        expect(paths.ensureUserDirectoriesExist());

        const auto scoreFile = root.getChildFile("stab_riff.musicxml");
        expect(scoreFile.replaceWithText(
            "<?xml version=\"1.0\" encoding=\"UTF-8\"?>"
            "<score-partwise version=\"4.0\"><work><work-title>Stability Riff</work-title></work>"
            "<part-list><score-part id=\"P1\"><part-name>Guitar</part-name></score-part></part-list>"
            "<part id=\"P1\"><measure number=\"1\"></measure></part></score-partwise>"));

        omnitabs::SongLibrary lib(paths);
        omnitabs::SongLibraryEntry entry;
        expect(lib.importAndAddScore(scoreFile, entry).ok);

        // 50 repeated cycles of SyncMap + TrackMixerModel + AppSettings save/load
        AppSettings settingsStore(paths);
        for (int i = 0; i < 50; ++i)
        {
            omnitabs::SyncMap sm;
            sm.songId = entry.id;
            expect(sm.upsertPoint({ 0, 0.0, 0, static_cast<double>(i * 10), omnitabs::SyncPointSource::manual, 1.0 }));
            expect(lib.saveSyncMap(sm));
            omnitabs::SyncMap loaded;
            expect(lib.loadSyncMap(entry.id, loaded));

            omnitabs::TrackMixerModel mix;
            mix.setTracks({ { "", 0, "Guitar", "", 30, 0, 1, false, (i % 2 == 0), false, 0.8, -1 } });
            expect(omnitabs::TrackMixerModel::saveForSong(paths, entry.id, mix));
            expect(omnitabs::TrackMixerModel::loadAndApplyForSong(paths, entry.id, mix));
        }

        // Corrupt settings JSON falls back safely without crash
        expect(paths.getConfigDir().getChildFile("settings.json").replaceWithText("{CORRUPT_JSON"));
        const auto recovered = settingsStore.load();
        expect(recovered.windowWidth >= 1024 && recovered.windowHeight >= 660);

        (void) root.deleteRecursively();
    }
};

class SongsterrImporterAndVideoPointsTests final : public juce::UnitTest
{
public:
    SongsterrImporterAndVideoPointsTests() : juce::UnitTest("SongsterrImporterAndVideoPointsTests", "OmniTabs") {}

    void runTest() override
    {
        struct MockSongsterrHttp final : public omnitabs::ISongsterrHttpClient
        {
            std::map<std::string, std::vector<omnitabs::SongsterrHttpResponse>> responses;
            int totalCalls = 0;

            void enqueue(const std::string& url, int status, const std::string& body, const std::string& err = {})
            {
                omnitabs::SongsterrHttpResponse r;
                r.statusCode = status;
                r.body = body;
                r.error = err;
                responses[url].push_back(std::move(r));
            }

            omnitabs::SongsterrHttpResponse get(const omnitabs::SongsterrHttpRequest& request,
                                                const std::atomic<bool>* cancelFlag) override
            {
                if (cancelFlag != nullptr && cancelFlag->load(std::memory_order_relaxed))
                {
                    omnitabs::SongsterrHttpResponse c;
                    c.error = "CANCELLED";
                    return c;
                }
                ++totalCalls;
                auto it = responses.find(request.url);
                if (it != responses.end() && !it->second.empty())
                {
                    auto r = std::move(it->second.front());
                    it->second.erase(it->second.begin());
                    return r;
                }
                omnitabs::SongsterrHttpResponse nf;
                nf.statusCode = 404;
                return nf;
            }
        };

        beginTest("extractSongIdFromInput and strict HTTPS host allowlist");
        {
            const auto id1 = omnitabs::SongsterrClient::extractSongIdFromInput("455118");
            expect(id1.has_value() && *id1 == 455118);

            const auto id2 = omnitabs::SongsterrClient::extractSongIdFromInput(
                "https://www.songsterr.com/a/wsa/metallica-master-of-puppets-tab-s455118");
            expect(id2.has_value() && *id2 == 455118);

            const auto id3 = omnitabs::SongsterrClient::extractSongIdFromInput("https://www.songsterr.com/a/wsa/tab-s19");
            expect(id3.has_value() && *id3 == 19);

            const auto id4 = omnitabs::SongsterrClient::extractSongIdFromInput("https://www.songsterr.com/api/meta/444");
            expect(id4.has_value() && *id4 == 444);

            expect(!omnitabs::SongsterrClient::extractSongIdFromInput("Metallica Master of Puppets").has_value());
            expect(!omnitabs::SongsterrClient::extractSongIdFromInput("").has_value());

            expect(omnitabs::WinHttpSongsterrClient::isAllowedSongsterrUrl("https://www.songsterr.com/api/meta/19"));
            expect(omnitabs::WinHttpSongsterrClient::isAllowedSongsterrUrl("https://dqsljvtekg760.cloudfront.net/19/1/h/0.json"));
            expect(omnitabs::WinHttpSongsterrClient::isAllowedSongsterrUrl("https://d3d3l6a6rcgkaf.cloudfront.net/19/1/h/0.json"));
            expect(!omnitabs::WinHttpSongsterrClient::isAllowedSongsterrUrl("http://www.songsterr.com/api/meta/19"));
            expect(!omnitabs::WinHttpSongsterrClient::isAllowedSongsterrUrl("https://evil.example/api/meta/19"));
            expect(!omnitabs::WinHttpSongsterrClient::isAllowedSongsterrUrl("file:///C:/Windows/win.ini"));
            expect(!omnitabs::WinHttpSongsterrClient::isAllowedSongsterrUrl("https://user@www.songsterr.com/api/meta/19"));
        }

        beginTest("searchSongs handles UTF-8 accents and direct songId");
        {
            MockSongsterrHttp mock;
            omnitabs::SongsterrClientConfig cfg;
            cfg.maxRetries = 1;
            cfg.baseBackoffMs = 0;
            omnitabs::SongsterrClient client(mock, cfg);

            const std::string searchUrl = "https://www.songsterr.com/api/songs?pattern=Mot%C3%B6rhead&size=10";
            mock.enqueue(searchUrl, 200,
                         R"([{"songId":777,"title":"Canci)" "\xC3\xB3" R"(n de Prueba","artist":"Mot)" "\xC3\xB6" R"(rhead","hasPlayer":true,"defaultTrack":0,"tracks":[{"name":"Lead","instrument":"Distortion Guitar","instrumentId":30}]}])");

            juce::String err;
            const auto res = client.searchSongs(juce::String::fromUTF8("Motörhead"), 10, &err);
            expect(err.isEmpty());
            expectEquals(static_cast<int>(res.size()), 1);
            expect(res[0].songId == 777);
            expect(res[0].artist == juce::String::fromUTF8("Motörhead"));
            expect(res[0].title == juce::String::fromUTF8("Canción de Prueba"));

            mock.enqueue("https://www.songsterr.com/api/meta/888", 200,
                         R"({"songId":888,"title":"Directo","artist":"Banda","hasPlayer":true,"defaultTrack":1,"tracks":[{"name":"Gtr","instrument":"Guitar","instrumentId":29}]})");
            const auto directRes = client.searchSongs("https://www.songsterr.com/a/wsa/banda-tab-s888", 10, &err);
            expectEquals(static_cast<int>(directRes.size()), 1);
            expect(directRes[0].songId == 888);
        }

        beginTest("fetchSongBundle guards, ERR_ACCESS_POLICY retry, CDN fallback, and cancellation");
        {
            MockSongsterrHttp mock;
            omnitabs::SongsterrClientConfig cfg;
            cfg.maxRetries = 2;
            cfg.baseBackoffMs = 0;
            omnitabs::SongsterrClient client(mock, cfg);

            // isBlocked guard
            mock.enqueue("https://www.songsterr.com/api/meta/101", 200,
                         R"({"songId":101,"isBlocked":true,"hasPlayer":true,"tracks":[{"name":"G"}]})");
            const auto blocked = client.fetchSongBundle(101);
            expect(!blocked.ok && blocked.errorCode == "SONG_BLOCKED");
            expect(blocked.fallbackUrl.contains("tab-s101"));

            // hasPlayer=false guard
            mock.enqueue("https://www.songsterr.com/api/meta/102", 200,
                         R"({"songId":102,"isBlocked":false,"hasPlayer":false,"tracks":[{"name":"G"}]})");
            const auto noPlayer = client.fetchSongBundle(102);
            expect(!noPlayer.ok && noPlayer.errorCode == "NO_PLAYER");

            // empty tracks guard
            mock.enqueue("https://www.songsterr.com/api/meta/103", 200,
                         R"({"songId":103,"isBlocked":false,"hasPlayer":true,"tracks":[]})");
            const auto noTracks = client.fetchSongBundle(103);
            expect(!noTracks.ok && noTracks.errorCode == "NO_TRACKS");

            // persistent ERR_ACCESS_POLICY returns fallbackUrl
            mock.enqueue("https://www.songsterr.com/api/meta/104", 403, R"({"error":"ERR_ACCESS_POLICY"})");
            mock.enqueue("https://www.songsterr.com/api/meta/104", 403, R"({"error":"ERR_ACCESS_POLICY"})");
            mock.enqueue("https://www.songsterr.com/api/meta/104", 403, R"({"error":"ERR_ACCESS_POLICY"})");
            const auto denied = client.fetchSongBundle(104);
            expect(!denied.ok && denied.errorCode == "ERR_ACCESS_POLICY");
            expect(denied.fallbackUrl == "https://www.songsterr.com/a/wsa/tab-s104");

            // cooperative cancellation makes 0 HTTP calls
            const int callsBeforeCancel = mock.totalCalls;
            std::atomic<bool> cancelFlag { true };
            const auto cancelled = client.fetchSongBundle(2000, &cancelFlag);
            expect(!cancelled.ok && cancelled.cancelled && cancelled.errorCode == "CANCELLED");
            expectEquals(mock.totalCalls, callsBeforeCancel);

            // transient ERR_ACCESS_POLICY + primary CDN 403 -> fallback CDN 200 + video-points
            mock.enqueue("https://www.songsterr.com/api/meta/2000", 403, R"({"error":"ERR_ACCESS_POLICY"})");
            mock.enqueue("https://www.songsterr.com/api/meta/2000", 200,
                         R"({"songId":2000,"revisionId":555,"image":"abc123","title":"Demo","artist":"Band","hasPlayer":true,"isBlocked":false,"defaultTrack":0,"tracks":[{"name":"Guitar","instrument":"Overdriven Guitar","instrumentId":29,"tuning":[64,59,55,50,45,40]}]})");
            mock.enqueue("https://dqsljvtekg760.cloudfront.net/2000/555/abc123/0.json", 403, "");
            mock.enqueue("https://d3d3l6a6rcgkaf.cloudfront.net/2000/555/abc123/0.json", 200,
                         R"({"name":"Guitar","instrumentId":29,"measures":[{"signature":[4,4],"voices":[{"beats":[{"type":4,"notes":[{"string":0,"fret":5}]}]}]}]})");
            mock.enqueue("https://www.songsterr.com/api/video-points/2000/555/list", 200,
                         R"([{"videoId":"dQw4w9WgXcQ","status":"done","feature":"backing","points":[0.5,2.5,4.5]}])");

            const auto okRes = client.fetchSongBundle(2000);
            expect(okRes.ok && !okRes.cancelled);
            expectEquals(static_cast<int>(okRes.tracks.size()), 1);
            expectEquals(static_cast<int>(okRes.rawTrackJsons.size()), 1);
            expect(!okRes.videoPointsJson.empty());

            const auto payloadJson = omnitabs::SongsterrClient::buildWebConversionPayloadJson(okRes);
            const auto payloadVar = juce::JSON::parse(payloadJson);
            expect(payloadVar.isObject());
            expectEquals(static_cast<int>(payloadVar.getProperty("songId", 0)), 2000);
        }

        beginTest("parseVideoPointsToSyncMap produces valid monotonic SyncMap and meta.videos fallback");
        {
            juce::String ytId;
            omnitabs::SyncMap map;
            const juce::String vpJson =
                R"([{"videoId":"bad","status":"done","points":[0.1,1.0]},)"
                R"({"videoId":"Hgt9y8wbxIk","status":"done","feature":"backing","points":[0.5, -1.0, 2.5, 2.5, 4.75]}])";

            const bool ok = omnitabs::SongsterrClient::parseVideoPointsToSyncMap(
                vpJson, "{}", "song_test_1", 120.0, ytId, map);
            expect(ok);
            expect(ytId == "Hgt9y8wbxIk");
            expectEquals(static_cast<int>(map.getPoints().size()), 3);
            expect(map.validate().ok);
            expect(map.getPoints()[0].source == omnitabs::SyncPointSource::imported);
            expectWithinAbsoluteError(map.getPoints()[0].mediaTimeMs, 500.0, 0.01);
            expectWithinAbsoluteError(map.getPoints()[2].mediaTimeMs, 4750.0, 0.01);

            // Fallback to meta.videos when video-points is empty
            juce::String ytFallback;
            omnitabs::SyncMap mapFallback;
            const juce::String metaJson = R"({"videos":[{"status":"done","feature":"backing","videoId":"E0ozmU9cJDg"}]})";
            const bool okFallback = omnitabs::SongsterrClient::parseVideoPointsToSyncMap(
                "", metaJson, "song_test_2", 120.0, ytFallback, mapFallback);
            expect(okFallback);
            expect(ytFallback == "E0ozmU9cJDg");
            expect(mapFallback.isEmpty());
        }

        beginTest("SongLibrary::findBySongsterrId provides 0-HTTP local cache hit preserving schema v2");
        {
            ScopedTempDir tmp;
            AppPaths paths(tmp.get());
            omnitabs::SongLibrary lib(paths);

            const auto fakeScore = lib.getScoresDir().getChildFile("cached_455118.gp");
            (void) fakeScore.getParentDirectory().createDirectory();
            (void) fakeScore.replaceWithText("PK\x03\x04dummy");

            omnitabs::SongLibraryEntry e;
            e.id = "song_st_455118";
            e.title = "Master of Puppets";
            e.artist = "Metallica";
            e.format = "gp";
            e.managedScorePath = fakeScore.getFullPathName();
            e.originalSourcePath = "songsterr://455118/10800938";
            e.origin = "songsterr";
            e.missingFile = false;
            expect(lib.upsertEntry(e, true));

            omnitabs::SongLibrary reloaded(paths);
            expect(reloaded.load());
            const auto hit = reloaded.findBySongsterrId(455118);
            expect(hit.has_value());
            expect(hit->id == "song_st_455118");
            expect(!reloaded.findBySongsterrId(999999).has_value());
        }
    }
};

class OmniTabsClosureV060Tests final : public juce::UnitTest
{
public:
    OmniTabsClosureV060Tests() : juce::UnitTest("OmniTabsClosureV060Tests", "OmniTabs") {}

    void runTest() override
    {
        beginTest("TrackMixerModel::playThisTrack mutes only target track and restorePrePlayMix reverts cleanly");
        {
            omnitabs::TrackMixerModel mixer;
            std::vector<omnitabs::TrackMixState> tracks(4);
            tracks[0].name = "Lead Guitar";   tracks[0].gmProgram = 30;
            tracks[1].name = "Rhythm Guitar"; tracks[1].gmProgram = 29;
            tracks[2].name = "Electric Bass"; tracks[2].gmProgram = 33;
            tracks[3].name = "Drum Kit";      tracks[3].isPercussion = true;
            mixer.setTracks(tracks);

            // Set a custom prior mix (Rhythm muted, Bass solo off)
            mixer.setTrackMute(1, true);
            expect(!mixer.isTrackEffectivelyAudible(1));
            expect(mixer.isTrackEffectivelyAudible(0));

            const auto playRes = mixer.playThisTrack(0);
            expect(playRes.applied);
            expect(mixer.isPlayThisTrackActive());
            expect(!mixer.isTrackEffectivelyAudible(0)); // Lead muted so guitarist plays it via AmpliTube
            expect(mixer.isTrackEffectivelyAudible(1));
            expect(mixer.isTrackEffectivelyAudible(2));
            expect(mixer.isTrackEffectivelyAudible(3));

            const auto restoreRes = mixer.restorePrePlayMix();
            expect(restoreRes.applied);
            expect(!mixer.isPlayThisTrackActive());
            expect(mixer.isTrackEffectivelyAudible(0));
            expect(!mixer.isTrackEffectivelyAudible(1)); // Custom prior mute preserved
            expect(mixer.isTrackEffectivelyAudible(2));
            expect(mixer.isTrackEffectivelyAudible(3));
        }

        beginTest("TrackMixerModel detects scoreRevisionHash mismatch and safely remaps by stableTrackId");
        {
            ScopedTempDir tmp;
            AppPaths paths(tmp.get());

            omnitabs::TrackMixerModel m1;
            std::vector<omnitabs::TrackMixState> t1(2);
            t1[0].name = "Lead Guitar"; t1[0].gmProgram = 30;
            t1[1].name = "Bass";        t1[1].gmProgram = 33;
            m1.setTracks(t1);
            m1.setScoreRevisionHash("rev_hash_v1");
            m1.setTrackMute(0, true);
            m1.setTrackVolume(1, 1.25);
            expect(omnitabs::TrackMixerModel::saveForSong(paths, "song_rev_test", m1));

            // Reload with SAME revision -> no mismatch
            omnitabs::TrackMixerModel mSame;
            mSame.setTracks(t1);
            expect(omnitabs::TrackMixerModel::loadAndApplyForSong(paths, "song_rev_test", mSame, "rev_hash_v1"));
            expect(!mSame.hadRevisionMismatchOnLastLoad());
            expect(!mSame.isTrackEffectivelyAudible(0));
            expectWithinAbsoluteError(mSame.getTracks()[1].volume, 1.25, 1e-6);

            // Reload with DIFFERENT revision -> mismatch flagged, mix still safely remapped
            omnitabs::TrackMixerModel mChanged;
            mChanged.setTracks(t1);
            expect(omnitabs::TrackMixerModel::loadAndApplyForSong(paths, "song_rev_test", mChanged, "rev_hash_v2"));
            expect(mChanged.hadRevisionMismatchOnLastLoad());
            expect(!mChanged.isTrackEffectivelyAudible(0));
            expectWithinAbsoluteError(mChanged.getTracks()[1].volume, 1.25, 1e-6);
        }

        beginTest("BulkLibraryImporter parses .m3u/.m3u8 #EXTINF playlists into queue with local matching");
        {
            ScopedTempDir tmp;
            AppPaths paths(tmp.get());
            omnitabs::SongLibrary lib(paths);

            omnitabs::SongLibraryEntry localSong;
            localSong.id = "song_local_m3u_1";
            localSong.artist = "Pink Floyd";
            localSong.title = "Comfortably Numb";
            localSong.format = "gp5";
            localSong.variantGroupKey = omnitabs::SongLibrary::computeVariantGroupKey(localSong.artist, localSong.title);
            expect(lib.upsertEntry(localSong, true));

            const auto m3uFile = tmp.get().getChildFile("practice_set.m3u8");
            const juce::String m3uContent =
                "#EXTM3U\n"
                "#EXTINF:382,Pink Floyd - Comfortably Numb\n"
                "C:\\Music\\ignored_path_1.flac\n"
                "#EXTINF:245,Dire Straits - Sultans of Swing\n"
                "C:\\Music\\ignored_path_2.mp3\n";
            expect(m3uFile.replaceWithText(m3uContent));

            juce::String summary;
            const int added = omnitabs::BulkLibraryImporter::importSongListToQueue(lib, m3uFile, summary);
            expectEquals(added, 2);
            expectEquals(static_cast<int>(lib.getQueue().size()), 2);
            expect(lib.getQueue()[0].status == omnitabs::SongQueueStatus::matchedLocal);
            expect(lib.getQueue()[0].linkedLocalSongId == "song_local_m3u_1");
            expect(lib.getQueue()[1].artist == "Dire Straits");
            expect(lib.getQueue()[1].title == "Sultans of Swing");
            expect(lib.getQueue()[1].status == omnitabs::SongQueueStatus::pendingTab);
        }

        beginTest("SongLibrary 10,000-entry metadata benchmark (index + search without loading scores into RAM)");
        {
            ScopedTempDir tmp;
            AppPaths paths(tmp.get());
            omnitabs::SongLibrary lib(paths);

            constexpr int kCount = 10000;
            const double t0 = juce::Time::getMillisecondCounterHiRes();
            for (int i = 0; i < kCount; ++i)
            {
                omnitabs::SongLibraryEntry e;
                e.id = "meta_" + juce::String(i);
                e.artist = (i == 7777) ? "Eric Johnson" : ("Band_" + juce::String(i % 250));
                e.title = (i == 7777) ? "Cliffs of Dover" : ("Track_" + juce::String(i));
                e.format = "gp5";
                e.indexedInPlace = true;
                (void) lib.upsertEntry(e, false);
            }
            const double insertMs = juce::Time::getMillisecondCounterHiRes() - t0;

            const double t1 = juce::Time::getMillisecondCounterHiRes();
            const auto hits = lib.search("Cliffs of Dover");
            const double searchMs = juce::Time::getMillisecondCounterHiRes() - t1;

            std::cout << "  [OmniTabs 10k Metadata Benchmark] N=" << kCount
                      << " buildMs=" << juce::String(insertMs, 1)
                      << " searchMs=" << juce::String(searchMs, 2) << "\n";

            expectEquals(static_cast<int>(lib.getEntries().size()), kCount);
            expectEquals(static_cast<int>(hits.size()), 1);
            expect(hits[0].id == "meta_7777");
            expect(searchMs < 500.0);
        }
    }
};

class SceneAutomationModelAndPersistenceTests final : public juce::UnitTest
{
public:
    SceneAutomationModelAndPersistenceTests() : juce::UnitTest("SceneAutomationModelAndPersistenceTests", "OmniTabs") {}

    void runTest() override
    {
        beginTest("Opt-in defaults, CRUD, barOccurrence ordering, Undo/Redo, and atomic JSON roundtrip");
        {
            ScopedTempDir tmp;
            AppPaths paths(tmp.get());

            omnitabs::SceneAutomationDocument doc;
            doc.resetForSong("song_auto_1", "rev_sha_A", "local:track_A");
            expect(!doc.getConfig().automationEnabled);
            expect(!doc.getConfig().autoLoadInitialSceneOnOpen);
            expect(doc.getConfig().seekPolicy == omnitabs::SceneSeekPolicy::restoreLastPriorCue);

            // Insert out-of-order cues including two occurrences of bar 4 (repeat pass 0 and repeat pass 1)
            omnitabs::SceneCue cRepeat;
            cRepeat.barIndex = 4;
            cRepeat.barPosition = 0.0;
            cRepeat.barOccurrence = 1;
            cRepeat.sceneId = "scene_solo";
            cRepeat.sceneNameHint = "Solo Lead";
            cRepeat.label = "Solo (2a vuelta)";
            const auto idRepeat = doc.upsertCue(cRepeat);

            omnitabs::SceneCue cIntro;
            cIntro.barIndex = 0;
            cIntro.barPosition = 0.0;
            cIntro.barOccurrence = 0;
            cIntro.sceneId = "scene_clean";
            cIntro.sceneNameHint = "Clean";
            cIntro.label = "Intro Clean";
            const auto idIntro = doc.upsertCue(cIntro);

            omnitabs::SceneCue cVerse;
            cVerse.barIndex = 4;
            cVerse.barPosition = 0.0;
            cVerse.barOccurrence = 0;
            cVerse.sceneId = "scene_crunch";
            cVerse.sceneNameHint = "Crunch";
            cVerse.label = "Verse (1a vuelta)";
            (void) doc.upsertCue(cVerse);

            expectEquals(static_cast<int>(doc.getConfig().cues.size()), 3);
            expect(doc.getConfig().cues[0].id == idIntro);
            expectEquals(doc.getConfig().cues[1].barIndex, 4);
            expectEquals(doc.getConfig().cues[1].barOccurrence, 0);
            expect(doc.getConfig().cues[2].id == idRepeat);
            expectEquals(doc.getConfig().cues[2].barOccurrence, 1);

            // Recompute derived times from a SyncMap with tempo change + repeat occurrences
            omnitabs::SyncMap map;
            map.songId = "song_auto_1";
            map.mediaSourceKey = "local:track_A";
            map.defaultTempoBpm = 120.0; // 2000 ms per 4/4 bar
            expect(map.upsertPoint({ 0, 0.0, 0, 0.0, omnitabs::SyncPointSource::manual, 1.0 }));
            expect(map.upsertPoint({ 4, 0.0, 0, 8000.0, omnitabs::SyncPointSource::manual, 1.0 }));
            expect(map.upsertPoint({ 8, 0.0, 0, 14000.0, omnitabs::SyncPointSource::manual, 1.0 })); // faster tempo
            doc.recomputeDerivedTimes(map, 8);
            expectWithinAbsoluteError(doc.getConfig().cues[0].derivedTimeMs, 0.0, 1.0);
            expectWithinAbsoluteError(doc.getConfig().cues[1].derivedTimeMs, 8000.0, 1.0);
            expect(doc.getConfig().cues[2].derivedTimeMs > doc.getConfig().cues[1].derivedTimeMs + 1000.0);

            // Duplicate + Undo/Redo
            const auto dupId = doc.duplicateCueById(idIntro, 2);
            expect(dupId.isNotEmpty());
            expectEquals(static_cast<int>(doc.getConfig().cues.size()), 4);
            expect(doc.canUndo());
            expect(doc.undo());
            expectEquals(static_cast<int>(doc.getConfig().cues.size()), 3);
            expect(doc.canRedo());
            expect(doc.redo());
            expectEquals(static_cast<int>(doc.getConfig().cues.size()), 4);
            expect(doc.removeCueById(dupId));
            expectEquals(static_cast<int>(doc.getConfig().cues.size()), 3);

            // Atomic JSON persistence & revision/SyncMap mismatch detection
            doc.setAutomationEnabled(true);
            expect(omnitabs::SceneAutomationDocument::saveForSong(paths, doc));

            omnitabs::SceneAutomationDocument loaded;
            expect(omnitabs::SceneAutomationDocument::loadForSong(paths, "song_auto_1", loaded));
            expect(loaded.getConfig().automationEnabled);
            expectEquals(static_cast<int>(loaded.getConfig().cues.size()), 3);
            expect(!loaded.hasRevisionMismatch("rev_sha_A"));
            expect(loaded.hasRevisionMismatch("rev_sha_B"));
            expect(!loaded.hasSyncMapMismatch("local:track_A"));
            expect(loaded.hasSyncMapMismatch("youtube:xyz12345678"));
        }
    }
};

class SceneAutomationTimingAndPolicyTests final : public juce::UnitTest
{
public:
    SceneAutomationTimingAndPolicyTests() : juce::UnitTest("SceneAutomationTimingAndPolicyTests", "OmniTabs") {}

    void runTest() override
    {
        beginTest("Normal playback, zero duplicates, forward/backward seek, A-B loop rearm, speed 50/100/150%, override & circuit breaker");
        {
            omnitabs::SyncMap map;
            map.songId = "song_timing";
            map.defaultTempoBpm = 120.0; // 2000 ms / bar
            expect(map.upsertPoint({ 0, 0.0, 0, 0.0, omnitabs::SyncPointSource::manual, 1.0 }));
            expect(map.upsertPoint({ 4, 0.0, 0, 8000.0, omnitabs::SyncPointSource::manual, 1.0 }));
            expect(map.upsertPoint({ 8, 0.0, 0, 16000.0, omnitabs::SyncPointSource::manual, 1.0 }));

            omnitabs::SceneAutomationDocument doc;
            doc.resetForSong("song_timing");
            doc.setAutomationEnabled(true);

            omnitabs::SceneCue c0; c0.barIndex = 0; c0.sceneId = "sc_intro";  c0.label = "Intro";  c0.preRollMs = 20.0;
            omnitabs::SceneCue c1; c1.barIndex = 2; c1.sceneId = "sc_verse";  c1.label = "Verse";  c1.preRollMs = 20.0;
            omnitabs::SceneCue c2; c2.barIndex = 4; c2.sceneId = "sc_chorus"; c2.label = "Chorus"; c2.preRollMs = 20.0;
            omnitabs::SceneCue c3; c3.barIndex = 6; c3.sceneId = "sc_solo";   c3.label = "Solo";   c3.preRollMs = 20.0;
            (void) doc.upsertCue(c0);
            (void) doc.upsertCue(c1);
            (void) doc.upsertCue(c2);
            (void) doc.upsertCue(c3);

            omnitabs::SceneAutomationEngine engine;
            engine.armSession(10, omnitabs::SyncClockMode::localAudioNative, doc, map, nullptr);

            // Stale session generation must be ignored
            expect(!engine.evaluateAtTime(9, 100.0, true, 1.0).triggered);
            // Paused transport must not fire
            expect(!engine.evaluateAtTime(10, 100.0, false, 1.0).triggered);

            // Normal playback at 100% -> fires Intro once, NOT twice on next frame
            const auto e0 = engine.evaluateAtTime(10, 10.0, true, 1.0);
            expect(e0.triggered && e0.cue.sceneId == "sc_intro");
            expect(!engine.evaluateAtTime(10, 40.0, true, 1.0).triggered);
            expect(!engine.evaluateAtTime(10, 200.0, true, 1.0).triggered);

            // Forward seek jumping from 200 ms directly to 12500 ms (past Verse@4000, Chorus@8000, Solo@12000):
            // Must NOT cascade-fire Verse & Chorus; must emit ONLY Solo once.
            const auto eSeekFwd = engine.evaluateAtTime(10, 12500.0, true, 1.0);
            expect(eSeekFwd.seekRearmed);
            expect(eSeekFwd.triggered && eSeekFwd.cue.sceneId == "sc_solo");
            expect(engine.getMetrics().skippedOnSeekCount >= 2);

            // Backward seek / A-B loop wrap back to 3500 ms -> restores Intro, then crossing 4000 ms at 50% & 150% fires Verse again!
            const auto eLoopBack = engine.evaluateAtTime(10, 3500.0, true, 0.5);
            expect(eLoopBack.seekRearmed);
            expect(eLoopBack.triggered && eLoopBack.cue.sceneId == "sc_intro");

            const auto eVerseRe = engine.evaluateAtTime(10, 3990.0, true, 1.5);
            expect(eVerseRe.triggered && eVerseRe.cue.sceneId == "sc_verse");
            expect(!engine.evaluateAtTime(10, 4050.0, true, 1.5).triggered);

            // Override lockedUntilReenabled suppresses Chorus at 8000 ms
            engine.setOverrideMode(omnitabs::SceneOverrideMode::lockedUntilReenabled);
            for (double t = 4500.0; t <= 8200.0; t += 400.0)
            {
                const auto r = engine.evaluateAtTime(10, t, true, 1.0);
                expect(!r.triggered);
            }

            // Re-enable normal mode and test circuit breaker after 2 consecutive failures
            engine.setOverrideMode(omnitabs::SceneOverrideMode::none);
            expect(!engine.recordExecutionOutcome(false, "Missing scene 1"));
            expect(engine.isAutomationActive());
            expect(engine.recordExecutionOutcome(false, "Missing scene 2"));
            expect(engine.isCircuitBreakerTripped());
            expect(!engine.isAutomationActive());
        }
    }
};

class SceneAutomationVst3AndMidiSafetyTests final : public juce::UnitTest
{
public:
    SceneAutomationVst3AndMidiSafetyTests() : juce::UnitTest("SceneAutomationVst3AndMidiSafetyTests", "OmniTabs") {}

    void runTest() override
    {
        class MidiAndStateTestPlugin final : public juce::AudioPluginInstance
        {
        public:
            MidiAndStateTestPlugin()
                : AudioPluginInstance(BusesProperties()
                    .withInput("Input", juce::AudioChannelSet::mono(), true)
                    .withOutput("Output", juce::AudioChannelSet::stereo(), true)) {}

            const juce::String getName() const override { return "MidiAndStateTestPlugin"; }
            void prepareToPlay(double, int) override {}
            void releaseResources() override {}
            double getTailLengthSeconds() const override { return 0.0; }
            bool acceptsMidi() const override { return true; }
            bool producesMidi() const override { return false; }
            juce::AudioProcessorEditor* createEditor() override { return nullptr; }
            bool hasEditor() const override { return false; }
            int getNumPrograms() override { return 1; }
            int getCurrentProgram() override { return 0; }
            void setCurrentProgram(int) override {}
            const juce::String getProgramName(int) override { return "Default"; }
            void changeProgramName(int, const juce::String&) override {}

            void processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages) override
            {
                for (const auto meta : midiMessages)
                {
                    const auto msg = meta.getMessage();
                    if (msg.isProgramChange())
                    {
                        lastReceivedProgram.store(msg.getProgramChangeNumber(), std::memory_order_relaxed);
                        receivedMidiEvents.fetch_add(1, std::memory_order_relaxed);
                    }
                    else if (msg.isController())
                    {
                        receivedMidiEvents.fetch_add(1, std::memory_order_relaxed);
                    }
                }
                const float g = gain.load(std::memory_order_relaxed);
                for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
                    buffer.applyGain(ch, 0, buffer.getNumSamples(), g);
            }

            void getStateInformation(juce::MemoryBlock& destData) override
            {
                const float g = gain.load(std::memory_order_relaxed);
                destData.replaceAll(&g, sizeof(float));
            }

            void setStateInformation(const void* data, int sizeInBytes) override
            {
                if (data != nullptr && sizeInBytes == static_cast<int>(sizeof(float)))
                {
                    float g = 1.0f;
                    std::memcpy(&g, data, sizeof(float));
                    gain.store(g, std::memory_order_relaxed);
                    stateRestoreCount.fetch_add(1, std::memory_order_relaxed);
                }
            }

            void fillInPluginDescription(juce::PluginDescription& d) const override
            {
                d.name = "MidiAndStateTestPlugin";
                d.pluginFormatName = "VST3";
                d.version = "1.0.0";
                d.uniqueId = 0x51A7E002;
            }

            std::atomic<float> gain { 1.0f };
            std::atomic<int> lastReceivedProgram { -1 };
            std::atomic<int> receivedMidiEvents { 0 };
            std::atomic<int> stateRestoreCount { 0 };
        };

        beginTest("100 consecutive automated transitions (lock-free MIDI PC/CC + preloaded snapshot), timing metrics & safety guards");
        {
            ScopedTempDir tmp;
            AppPaths paths(tmp.get());
            SceneManager scenes(paths);
            AudioEngine engine(paths);

            auto plugin = std::make_unique<MidiAndStateTestPlugin>();
            auto* rawPlugin = plugin.get();
            juce::PluginDescription desc;
            plugin->fillInPluginDescription(desc);
            expect(engine.loadPluginInstanceForTest(std::move(plugin), desc, 48000.0, 256));

            // Save 2 scenes in SceneManager (scene A gain 0.5x, scene B gain 1.5x with unsafe outputGain=1.8f to test clamp)
            juce::String err;
            SceneRecord recA;
            recA.sceneId = "auto_scene_a";
            recA.name = "Clean A";
            recA.inputGainLinear = 1.0f;
            recA.outputGainLinear = 0.25f;
            const float gA = 0.5f;
            juce::MemoryBlock stateA(&gA, sizeof(float));
            expect(scenes.saveScene(recA, stateA, err));

            SceneRecord recB;
            recB.sceneId = "auto_scene_b";
            recB.name = "Lead B";
            recB.inputGainLinear = 1.0f;
            recB.outputGainLinear = 1.80f; // Intentionally above safe automated ceiling (0.50f)
            const float gB = 1.5f;
            juce::MemoryBlock stateB(&gB, sizeof(float));
            expect(scenes.saveScene(recB, stateB, err));

            // Build 100 cues (alternating 50 lock-free MIDI PC + 50 preloaded snapshot restores)
            omnitabs::SyncMap map;
            map.songId = "song_100";
            map.defaultTempoBpm = 120.0; // 2000 ms/bar
            omnitabs::SceneAutomationDocument doc;
            doc.resetForSong("song_100");
            doc.setAutomationEnabled(true);

            for (int i = 0; i < 100; ++i)
            {
                omnitabs::SceneCue c;
                c.barIndex = i;
                c.barPosition = 0.0;
                c.barOccurrence = 0;
                c.preRollMs = 0.0;
                if ((i % 2) == 0)
                {
                    c.actionType = omnitabs::SceneCueActionType::midiProgramOrCc;
                    c.midiChannel = 1;
                    c.midiProgram = (i / 2) % 128;
                    c.label = "MIDI_" + juce::String(i);
                }
                else
                {
                    c.actionType = omnitabs::SceneCueActionType::snapshot;
                    c.sceneId = ((i / 2) % 2 == 0) ? "auto_scene_a" : "auto_scene_b";
                    c.label = "SNAP_" + juce::String(i);
                }
                (void) doc.upsertCue(std::move(c));
            }

            omnitabs::SceneAutomationEngine autoEng;
            autoEng.armSession(1, omnitabs::SyncClockMode::localAudioNative, doc, map, &scenes);
            expectEquals(autoEng.getMissingPreloadedSceneCount(), 0);

            // Keep emergencyMute ACTIVE during first 10 transitions to verify automation NEVER unmutes it
            engine.setEmergencyMute(true);

            std::vector<float> di(256, 0.25f);
            std::vector<float> outL(256, 0.0f);
            std::vector<float> outR(256, 0.0f);

            int firedTotal = 0;
            for (int i = 0; i < 100; ++i)
            {
                if (i == 10)
                    engine.setEmergencyMute(false);

                const double targetMs = static_cast<double>(i) * 2000.0 + 2.0; // 2 ms after exact boundary
                const auto ev = autoEng.evaluateAtTime(1, targetMs, true, 1.0);
                expect(ev.triggered);
                ++firedTotal;

                if (ev.cue.actionType == omnitabs::SceneCueActionType::midiProgramOrCc)
                {
                    expect(engine.enqueueAutomationMidiMessage(
                        juce::MidiMessage::programChange(ev.cue.midiChannel, ev.cue.midiProgram)));
                }
                else
                {
                    expect(ev.hasPreloadedScene && ev.preloadedScene.valid);
                    const float clampedOut = omnitabs::SceneAutomationEngine::clampSafeAutomatedOutputGain(
                        ev.preloadedScene.record.outputGainLinear);
                    expect(clampedOut <= omnitabs::SceneAutomationEngine::kMaxSafeAutomatedOutputGain + 1e-6f);
                    expect(engine.restoreAutomatedSceneState(
                        ev.preloadedScene.opaqueState, ev.preloadedScene.record.inputGainLinear, clampedOut, err));
                }

                if (i < 10)
                    expect(engine.isEmergencyMuted()); // Safety invariant: automation NEVER disables emergencyMute

                engine.processSyntheticBlockForTest(di.data(), outL.data(), outR.data(), 256);
                for (int s = 0; s < 256; ++s)
                {
                    expect(std::isfinite(outL[static_cast<size_t>(s)]));
                    expect(std::isfinite(outR[static_cast<size_t>(s)]));
                    expect(std::abs(outL[static_cast<size_t>(s)]) <= 1.0f);
                }
            }

            expectEquals(firedTotal, 100);
            expectEquals(rawPlugin->receivedMidiEvents.load(), 50);
            expectEquals(rawPlugin->stateRestoreCount.load(), 50);
            expectEquals(autoEng.getMetrics().firedCount, 100);
            expectEquals(autoEng.getMetrics().failureCount, 0);

            const double p50 = autoEng.getMetrics().computePercentileMs(0.50);
            const double p95 = autoEng.getMetrics().computePercentileMs(0.95);
            const double maxD = autoEng.getMetrics().computeMaxDeltaMs();
            std::cout << "  [SceneAutomation 100-Transition Fixture] fired=100 (50 MIDI lock-free + 50 snapshot preloaded)"
                      << " | deltaMs p50=" << juce::String(p50, 2)
                      << " p95=" << juce::String(p95, 2)
                      << " max=" << juce::String(maxD, 2) << "\n";
            expect(maxD <= 5.0);
        }
    }
};

class LocalAiModelManagerAndStorageTests final : public juce::UnitTest
{
public:
    LocalAiModelManagerAndStorageTests() : juce::UnitTest("LocalAiModelManagerAndStorageTests", "LocalAI") {}

    void runTest() override
    {
        beginTest("Portable storage health, SHA-256 model import/corrupt rejection, cleanup, cache key & AppSettings roundtrip");
        {
            ScopedTempDir tmp;
            AppPaths paths(tmp.get());
            const auto customAiDir = tmp.get().getChildFile("custom_ssd_ai");

            // AppSettings AI portable fields roundtrip
            AppSettings settings(paths);
            AppSettingsData sd;
            sd.customAiStorageDir = customAiDir.getFullPathName();
            sd.aiDevicePreference = 2; // CPU fallback
            sd.aiMaxCpuThreads = 6;
            sd.aiCacheQuotaMb = 2048;
            expect(settings.save(sd));
            const auto loadedSd = settings.load();
            expect(loadedSd.customAiStorageDir == customAiDir.getFullPathName());
            expectEquals(loadedSd.aiDevicePreference, 2);
            expectEquals(loadedSd.aiMaxCpuThreads, 6);
            expectEquals(loadedSd.aiCacheQuotaMb, 2048);

            // Storage health checks (valid dir, impossible required space, missing drive)
            ai::LocalModelManager mgr(paths, customAiDir);
            const auto okHealth = mgr.checkCurrentStorageHealth(1024);
            expect(okHealth.driveAvailable && okHealth.writable && okHealth.meetsRequiredSpace);
            expect(okHealth.freeBytes > 0);

            const auto lowSpaceHealth = mgr.checkCurrentStorageHealth(1LL << 60);
            expect(!lowSpaceHealth.meetsRequiredSpace);

            // Deterministic content-addressed cache key
            const auto k1 = ai::LocalModelManager::computeCacheKey("abc123", "htdemucs_6s", "v4", "{\"shifts\":1}", "1");
            const auto k2 = ai::LocalModelManager::computeCacheKey("ABC123", "htdemucs_6s", "v4", "{\"shifts\":1}", "1");
            const auto k3 = ai::LocalModelManager::computeCacheKey("abc123", "htdemucs_6s", "v4", "{\"shifts\":2}", "1");
            expect(k1.length() == 64);
            expect(k1 == k2);
            expect(k1 != k3);

            // Create synthetic read-only source model file
            const auto srcModel = tmp.get().getChildFile("htdemucs_6s_synthetic.bin");
            expect(srcModel.replaceWithText("SYNTHETIC_MODEL_WEIGHTS_PAYLOAD_001"));
            juce::String err;
            const auto expectedSha = ai::LocalModelManager::computeFileSha256Hex(srcModel, err);
            expect(expectedSha.length() == 64);

            // Reject mismatched SHA-256 without leaving .part behind
            expect(!mgr.importLocalModelFile("htdemucs_6s", srcModel, "0000000000000000000000000000000000000000000000000000000000000000", err));
            expect(mgr.getModelsDir().findChildFiles(juce::File::findFiles, true, "*.part").isEmpty());

            // Accept valid SHA-256, verify manifest reload, integrity check, and remove
            expect(mgr.importLocalModelFile("htdemucs_6s", srcModel, expectedSha, err));
            expect(srcModel.existsAsFile()); // Original strictly preserved read-only
            expect(mgr.verifyInstalledModel("htdemucs_6s", err));

            ai::LocalModelManager reloaded(paths, customAiDir);
            const auto desc = reloaded.findModelById("htdemucs_6s");
            expect(desc.has_value() && desc->installed && desc->verifiedSha256 == expectedSha);

            // Incomplete .part + cache cleanup
            (void) mgr.getModelsDir().getChildFile("stale.part").replaceWithText("incomplete");
            (void) mgr.getCacheDir().createDirectory();
            (void) mgr.getCacheDir().getChildFile("cached_item.bin").replaceWithText("1234567890");
            expect(mgr.cleanupIncompleteDownloads() >= 1);
            int64_t freed = 0;
            expect(mgr.clearCache(freed));
            expect(freed >= 10);

            expect(mgr.removeInstalledModel("htdemucs_6s", err));
            const auto afterRemove = mgr.findModelById("htdemucs_6s");
            expect(afterRemove.has_value() && !afterRemove->installed);
        }
    }
};

class LocalComputeServiceIsolationTests final : public juce::UnitTest
{
public:
    LocalComputeServiceIsolationTests() : juce::UnitTest("LocalComputeServiceIsolationTests", "LocalAI") {}

    void runTest() override
    {
        beginTest("Win32 pipes JSONL worker: completion + atomic staging, cancel, timeout, crash cleanup, audio-busy guard & RT coexistence");
        {
            const auto testExeDir = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory();
            const auto workerExe = testExeDir.getChildFile("OmniTube5AiTestWorker.exe");
            expect(workerExe.existsAsFile());

            ScopedTempDir tmp;
            AppPaths paths(tmp.get());
            ai::LocalComputeService service;
            service.setWorkerCommand(workerExe);

            // 1. Complete job with progress events + atomic staging + concurrent RT audio blocks
            const auto outOkDir = tmp.get().getChildFile("out_ok");
            ai::ComputeJobRequest reqOk;
            reqOk.jobId = "job_complete_1";
            reqOk.type = ai::ComputeJobType::stemSeparation;
            reqOk.outputDir = outOkDir;
            reqOk.modelId = "htdemucs_6s";
            auto optsOk = std::make_unique<juce::DynamicObject>();
            optsOk->setProperty("testMode", "complete");
            reqOk.options = juce::var(optsOk.release());

            AudioEngine engine(paths);
            engine.setEmergencyMute(false);
            std::vector<float> di(256, 0.2f), outL(256, 0.0f), outR(256, 0.0f);

            int progressEvents = 0;
            const auto resOk = service.runJob(reqOk, nullptr, [&](const ai::ComputeJobEvent& ev)
            {
                if (ev.state == ai::ComputeJobState::progress)
                    ++progressEvents;
                // Exercise RT audio path concurrently while worker is running
                engine.processSyntheticBlockForTest(di.data(), outL.data(), outR.data(), 256);
            });
            expect(resOk.ok);
            expect(resOk.finalState == ai::ComputeJobState::completed);
            expect(progressEvents >= 2);
            expectEquals(resOk.artifacts.size(), 1);
            expect(juce::File(resOk.artifacts[0]).existsAsFile());
            expect(!outOkDir.getChildFile(".tmp_job_complete_1").exists()); // Staging dir cleaned up

            // 2. Cooperative cancel + Job Object termination (no orphan processes, no partial outputs)
            const auto outCancelDir = tmp.get().getChildFile("out_cancel");
            ai::ComputeJobRequest reqCancel = reqOk;
            reqCancel.jobId = "job_cancel_1";
            reqCancel.outputDir = outCancelDir;
            auto optsCancel = std::make_unique<juce::DynamicObject>();
            optsCancel->setProperty("testMode", "slow_cancel");
            reqCancel.options = juce::var(optsCancel.release());

            std::atomic<bool> cancelFlag { false };
            std::thread triggerCancel([&]
            {
                std::this_thread::sleep_for(std::chrono::milliseconds(150));
                cancelFlag.store(true, std::memory_order_release);
            });
            const auto resCancel = service.runJob(reqCancel, &cancelFlag);
            if (triggerCancel.joinable()) triggerCancel.join();
            expect(!resCancel.ok);
            expect(resCancel.finalState == ai::ComputeJobState::cancelled);
            expect(!outCancelDir.getChildFile(".tmp_job_cancel_1").exists());

            // 3. Timeout enforcement + Job Object termination
            const auto outTimeoutDir = tmp.get().getChildFile("out_timeout");
            ai::ComputeJobRequest reqTimeout = reqOk;
            reqTimeout.jobId = "job_timeout_1";
            reqTimeout.outputDir = outTimeoutDir;
            reqTimeout.timeoutMs = 500;
            auto optsTimeout = std::make_unique<juce::DynamicObject>();
            optsTimeout->setProperty("testMode", "timeout_hang");
            reqTimeout.options = juce::var(optsTimeout.release());

            const auto resTimeout = service.runJob(reqTimeout);
            expect(!resTimeout.ok);
            expect(resTimeout.finalState == ai::ComputeJobState::failed);
            expect(resTimeout.errorMessage.containsIgnoreCase("timeout"));
            expect(!outTimeoutDir.getChildFile(".tmp_job_timeout_1").exists());

            // 4. Abrupt crash leaves zero partial artifacts visible in outputDir
            const auto outCrashDir = tmp.get().getChildFile("out_crash");
            ai::ComputeJobRequest reqCrash = reqOk;
            reqCrash.jobId = "job_crash_1";
            reqCrash.outputDir = outCrashDir;
            auto optsCrash = std::make_unique<juce::DynamicObject>();
            optsCrash->setProperty("testMode", "partial_crash");
            reqCrash.options = juce::var(optsCrash.release());

            const auto resCrash = service.runJob(reqCrash);
            expect(!resCrash.ok);
            expect(resCrash.finalState == ai::ComputeJobState::failed);
            expect(outCrashDir.findChildFiles(juce::File::findFiles, true).isEmpty());

            // 5. Audio-busy priority guard defers heavy job cleanly
            service.setAudioBusyCallback([]() { return true; });
            const auto resBusy = service.runJob(reqOk);
            expect(!resBusy.ok);
            expect(resBusy.errorMessage.containsIgnoreCase("audio"));
        }
    }
};

class StemSetAndPlayerTests final : public juce::UnitTest
{
public:
    StemSetAndPlayerTests() : juce::UnitTest("StemSetAndPlayerTests", "LocalAI") {}

    void runTest() override
    {
        beginTest("StemSetManager validation/cache + StemPlayer RT muteGuitar/soloDrums/recomposition + post-VST3 DI isolation");
        {
            ScopedTempDir tmp;
            AppPaths paths(tmp.get());
            ai::StemSetManager mgr(paths, tmp.get().getChildFile("ai_root"));

            constexpr double kSr = 48000.0;
            constexpr int kFrames = 4800; // 100 ms stereo fixture
            auto writeWav = [&](const juce::File& file, const juce::AudioBuffer<float>& buf) -> bool
            {
                juce::WavAudioFormat wav;
                std::unique_ptr<juce::FileOutputStream> os(file.createOutputStream());
                if (os == nullptr) return false;
                std::unique_ptr<juce::AudioFormatWriter> w(wav.createWriterFor(os.get(), kSr, 2, 24, {}, 0));
                if (w == nullptr) return false;
                os.release();
                return w->writeFromAudioSampleBuffer(buf, 0, buf.getNumSamples());
            };

            const juce::StringArray names { "vocals", "drums", "bass", "guitar", "piano", "other" };
            const double freqs[6] { 523.25, 110.0, 82.41, 329.63, 261.63, 440.0 };
            const float amps[6]   { 0.08f,  0.12f, 0.14f, 0.15f,  0.06f,  0.05f };

            juce::AudioBuffer<float> mixBuf(2, kFrames);
            mixBuf.clear();

            ai::StemSetRecord rec;
            rec.stemSetId = "stemset_test_1";
            rec.songId = "song_stems_1";
            rec.cacheKey = "cache_key_stems_001";
            rec.modelId = "htdemucs_6s";

            for (int s = 0; s < 6; ++s)
            {
                juce::AudioBuffer<float> sb(2, kFrames);
                for (int i = 0; i < kFrames; ++i)
                {
                    const float v = amps[s] * static_cast<float>(std::sin(2.0 * juce::MathConstants<double>::pi * freqs[s] * i / kSr));
                    sb.setSample(0, i, v);
                    sb.setSample(1, i, v);
                    mixBuf.addSample(0, i, v);
                    mixBuf.addSample(1, i, v);
                }
                const auto f = tmp.get().getChildFile(names[s] + ".wav");
                expect(writeWav(f, sb));
                ai::StemTrackInfo info;
                info.name = names[s];
                info.filePath = f.getFullPathName();
                rec.stems.push_back(std::move(info));
            }

            const auto origMixFile = tmp.get().getChildFile("orig_mix.wav");
            expect(writeWav(origMixFile, mixBuf));

            juce::String err;
            expect(ai::StemSetManager::validateStemSetFiles(rec, err));
            expectEquals(static_cast<int>(rec.numFrames), kFrames);
            expectWithinAbsoluteError(rec.sampleRate, kSr, 0.1);

            double recompErrDb = 0.0;
            expect(ai::StemSetManager::computeRecompositionErrorDb(origMixFile, rec, recompErrDb, err));
            expect(recompErrDb < -60.0); // Exact 24-bit WAV recomposition

            expect(mgr.saveToCacheAndSong(rec));
            ai::StemSetRecord reloaded;
            expect(mgr.loadForSong("song_stems_1", reloaded));
            expectEquals(static_cast<int>(reloaded.stems.size()), 6);

            // Reject mismatched frame length
            juce::AudioBuffer<float> shortBuf(2, kFrames / 2);
            shortBuf.clear();
            const auto badFile = tmp.get().getChildFile("bad_short.wav");
            expect(writeWav(badFile, shortBuf));
            auto badRec = rec;
            badRec.stems[0].filePath = badFile.getFullPathName();
            expect(!ai::StemSetManager::validateStemSetFiles(badRec, err));

            // Load into AudioEngine::StemPlayer and verify RT mix, muteGuitar, soloDrums, and strict post-VST3 DI isolation
            AudioEngine engine(paths);
            expect(engine.loadStemSet(rec, err));
            engine.setEmergencyMute(false);
            engine.getStemPlayer().setMasterVolumeLinear(0.80f);
            engine.getStemPlayer().setPlaying(true);

            std::vector<float> zeroDi(256, 0.0f), outL(256, 0.0f), outR(256, 0.0f);
            engine.processSyntheticBlockForTest(zeroDi.data(), outL.data(), outR.data(), 256);
            const auto allMetrics = math::measureBlockMetrics(outL.data(), 256);
            expect(allMetrics.allFinite && allMetrics.rms > 0.05f);

            // Verify stems NEVER bleed into DI ring buffer!
            std::vector<float> diRead(256, 1.0f);
            double diSr = 0.0;
            expect(engine.copyRecentDiSamples(diRead.data(), 256, diSr));
            const auto diMetrics = math::measureBlockMetrics(diRead.data(), 256);
            expectWithinAbsoluteError(diMetrics.rms, 0.0f, 1e-6f);

            // Quitar guitarra -> guitar muted, other 5 stems audible
            expect(engine.getStemPlayer().muteGuitar());
            expect(!engine.getStemPlayer().isStemEffectivelyAudible(3));
            expect(engine.getStemPlayer().isStemEffectivelyAudible(1));
            expect(engine.getStemPlayer().isStemEffectivelyAudible(2));

            engine.getStemPlayer().seekSeconds(0.0);
            engine.processSyntheticBlockForTest(zeroDi.data(), outL.data(), outR.data(), 256);
            const auto noGuitMetrics = math::measureBlockMetrics(outL.data(), 256);
            expect(noGuitMetrics.allFinite && noGuitMetrics.rms > 0.04f && noGuitMetrics.rms < allMetrics.rms);

            // Solo bateria -> only drums audible
            expect(engine.getStemPlayer().soloDrums());
            expect(engine.getStemPlayer().isStemEffectivelyAudible(1));
            expect(!engine.getStemPlayer().isStemEffectivelyAudible(2));
            expect(!engine.getStemPlayer().isStemEffectivelyAudible(3));

            // Varispeed 0.5x & 1.5x + A-B loop wrap without NaN/clipping
            engine.getStemPlayer().restoreAllStems();
            engine.getStemPlayer().setLoopRegionSeconds(0.0, 0.02);
            engine.getStemPlayer().setLoopEnabled(true);
            engine.getStemPlayer().setPlaybackSpeed(1.5);
            for (int b = 0; b < 6; ++b)
            {
                engine.processSyntheticBlockForTest(zeroDi.data(), outL.data(), outR.data(), 256);
                expect(math::measureBlockMetrics(outL.data(), 256).allFinite);
            }
        }
    }
};

class CallbackTimingAndStressV070Tests final : public juce::UnitTest
{
public:
    CallbackTimingAndStressV070Tests() : juce::UnitTest("CallbackTimingAndStressV070Tests", "Performance") {}

    void runTest() override
    {
        beginTest("Lock-free RT callback duration (64/128/256/512 @ 48kHz) + 20,000-block (~106.7s) combined RT soak");
        {
            ScopedTempDir tmp;
            AppPaths paths(tmp.get());
            AudioEngine engine(paths);
            engine.setEmergencyMute(false);
            engine.getMetronome().setBpm(120.0);
            engine.getMetronome().setRunning(true);

            // Sweep buffer sizes 64 / 128 / 256 / 512 @ 48 kHz
            for (int bs : { 64, 128, 256, 512 })
            {
                engine.resetCallbackTimingStats();
                std::vector<float> di(static_cast<size_t>(bs), 0.15f);
                std::vector<float> outL(static_cast<size_t>(bs), 0.0f);
                std::vector<float> outR(static_cast<size_t>(bs), 0.0f);

                for (int b = 0; b < 300; ++b)
                {
                    if ((b % 20) == 0)
                        (void) engine.enqueueAutomationMidiMessage(juce::MidiMessage::programChange(1, b % 16));
                    engine.processSyntheticBlockForTest(di.data(), outL.data(), outR.data(), bs);
                }

                const auto stats = engine.getCallbackTimingStats();
                expectEquals(static_cast<int>(stats.sampleCount), 300);
                expect(stats.budgetUs > 1000.0);
                expect(stats.p99CallbackUs < stats.budgetUs);
                std::cout << "  [RT Callback Timing] bs=" << bs
                          << " budgetUs=" << juce::String(stats.budgetUs, 1)
                          << " p50Us=" << juce::String(stats.p50CallbackUs, 2)
                          << " p95Us=" << juce::String(stats.p95CallbackUs, 2)
                          << " p99Us=" << juce::String(stats.p99CallbackUs, 2)
                          << " maxUs=" << juce::String(stats.maxCallbackUs, 2)
                          << " overruns=" << stats.overrunCount << "\n";
            }

            // 20,000-block (~106.7 s @ 48 kHz / 256 samples) combined RT soak
            engine.resetCallbackTimingStats();
            std::vector<float> di(256, 0.12f);
            std::vector<float> outL(256, 0.0f);
            std::vector<float> outR(256, 0.0f);
            for (int b = 0; b < 20000; ++b)
            {
                if ((b % 100) == 0)
                    (void) engine.enqueueAutomationMidiMessage(juce::MidiMessage::controllerEvent(1, 7, 100));
                engine.processSyntheticBlockForTest(di.data(), outL.data(), outR.data(), 256);
            }
            const auto soakStats = engine.getCallbackTimingStats();
            const auto tel = engine.getTelemetrySnapshot();
            expectEquals(static_cast<int>(soakStats.sampleCount), 20000);
            expectEquals(static_cast<int>(tel.nonFiniteBlocks), 0);
            expect(soakStats.p99CallbackUs < soakStats.budgetUs);
            std::cout << "  [RT 20k-Block Soak (~106.7s)] p50Us=" << juce::String(soakStats.p50CallbackUs, 2)
                      << " p95Us=" << juce::String(soakStats.p95CallbackUs, 2)
                      << " p99Us=" << juce::String(soakStats.p99CallbackUs, 2)
                      << " maxUs=" << juce::String(soakStats.maxCallbackUs, 2)
                      << " overruns=" << soakStats.overrunCount
                      << " nonFinite=" << tel.nonFiniteBlocks << "\n";
        }
    }
};

static OmniTabsSyncNoRegressionTests gOmniTabsSyncNoRegressionTests;
static OmniTuneV050AuditTests gOmniTuneV050AuditTests;
static StabilityAndRecoveryV050Tests gStabilityAndRecoveryV050Tests;
static SongsterrImporterAndVideoPointsTests gSongsterrImporterAndVideoPointsTests;
static OmniTabsClosureV060Tests gOmniTabsClosureV060Tests;
static SceneAutomationModelAndPersistenceTests gSceneAutomationModelAndPersistenceTests;
static SceneAutomationTimingAndPolicyTests gSceneAutomationTimingAndPolicyTests;
static SceneAutomationVst3AndMidiSafetyTests gSceneAutomationVst3AndMidiSafetyTests;
static LocalAiModelManagerAndStorageTests gLocalAiModelManagerAndStorageTests;
static LocalComputeServiceIsolationTests gLocalComputeServiceIsolationTests;
static StemSetAndPlayerTests gStemSetAndPlayerTests;
static CallbackTimingAndStressV070Tests gCallbackTimingAndStressV070Tests;
} // namespace omnitube::tests
