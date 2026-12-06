#include "amplitube/AmpliTubeLocator.h"
#include "amplitube/PresetBackup.h"
#include "amplitube/Vst3PluginHost.h"
#include "audio/AudioEngine.h"
#include "core/AppPaths.h"
#include "core/AppSettings.h"
#include "core/AudioMath.h"
#include "core/RecoveryJournal.h"
#include "scenes/SceneManager.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_core/juce_core.h>
#include <cmath>
#include <cstring>
#include <limits>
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

static AudioMathTests gAudioMathTests;
static RecoveryJournalTests gRecoveryJournalTests;
static AmpliTubeLocatorTests gAmpliTubeLocatorTests;
static PluginHostAudioRoutingTests gPluginHostAudioRoutingTests;
static ScanWorkerSubprocessTests gScanWorkerSubprocessTests;
static SceneManagerTests gSceneManagerTests;
static PresetBackupTests gPresetBackupTests;
static AppSettingsTests gAppSettingsTests;
} // namespace omnitube::tests
