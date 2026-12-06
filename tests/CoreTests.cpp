#include "amplitube/AmpliTubeLocator.h"
#include "core/AppPaths.h"
#include "core/AudioMath.h"
#include "core/RecoveryJournal.h"

#include <juce_core/juce_core.h>
#include <cmath>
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

static AudioMathTests gAudioMathTests;
static RecoveryJournalTests gRecoveryJournalTests;
static AmpliTubeLocatorTests gAmpliTubeLocatorTests;
} // namespace omnitube::tests
