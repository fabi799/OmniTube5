#pragma once

#include "core/AppPaths.h"

#include <juce_core/juce_core.h>

namespace omnitube
{
struct SceneSnapshotMetadata
{
    int schemaVersion = 1;
    juce::String sceneId;
    juce::String sceneName;
    juce::String pluginId;
    juce::String pluginManufacturer;
    juce::String pluginVersion;
    juce::String originalPresetHint;
    juce::String sha256Hex;
    juce::String updatedUtc;
};

enum class StartupMode
{
    normal,
    safeModePendingAttempt,
    safeModeCorruptState,
    safeModeAbruptShutdown
};

struct StartupDecision
{
    StartupMode mode = StartupMode::normal;
    bool blockPluginAutoLoad = false;
    bool hasLastKnownGood = false;
    bool hasPreviousValidated = false;
    juce::String suspectSceneId;
    juce::String suspectStage;
    juce::String diagnosticSummary;
};

// Persistent recovery journal & state machine (PROJECT_SPEC.md §32.1).
// IMPORTANT: All methods perform disk I/O and MUST ONLY be called on the Message Thread
// or a dedicated non-audio worker thread — NEVER inside the real-time audio callback.
class RecoveryJournal
{
public:
    explicit RecoveryJournal(const AppPaths& paths);

    [[nodiscard]] StartupDecision evaluateStartupState() const;

    // Session lifecycle sentinels for detecting abrupt crashes outside plugin load
    [[nodiscard]] bool beginSession();
    [[nodiscard]] bool endSessionCleanly();

    // Candidate load/restore lifecycle
    [[nodiscard]] bool beginCandidateAttempt(const juce::String& sceneId,
                                             const juce::String& pluginName,
                                             const juce::String& pluginVersion,
                                             const juce::String& stage);
    [[nodiscard]] bool updateAttemptStage(const juce::String& stage);

    // Persists candidate opaque state + metadata atomically (does NOT overwrite last-known-good)
    [[nodiscard]] bool saveCandidatePayload(const SceneSnapshotMetadata& metadata,
                                            const juce::MemoryBlock& opaqueState,
                                            juce::String& outError);

    // Promotes candidate -> last-known-good ONLY after host verified prepareToPlay +
    // at least one finite audio block + stabilization outside the audio callback.
    [[nodiscard]] bool markCandidateValidated(const juce::String& sceneId,
                                              int blocksProcessed,
                                              bool finiteOutputVerified,
                                              juce::String& outError);

    // Clears pending marker after recording failure without overwriting last-known-good
    [[nodiscard]] bool recordAttemptFailure(const juce::String& reason);

    // Clears pending attempt marker when user explicitly acknowledges Safe Mode (skip / retry once)
    [[nodiscard]] bool clearPendingAttemptMarker();

    [[nodiscard]] bool loadLastKnownGoodPayload(juce::MemoryBlock& outOpaqueState,
                                                SceneSnapshotMetadata& outMetadata,
                                                juce::String& outError) const;

    [[nodiscard]] bool rollbackToPreviousValidated(juce::String& outError);

    [[nodiscard]] static bool writeAtomicFile(const juce::File& targetFile,
                                              const void* data,
                                              size_t numBytes);
    [[nodiscard]] static bool writeAtomicTextFile(const juce::File& targetFile,
                                                  const juce::String& utf8Text);
    [[nodiscard]] static juce::String computeSha256Hex(const juce::MemoryBlock& data);

private:
    [[nodiscard]] juce::File getPendingAttemptFile() const;
    [[nodiscard]] juce::File getSessionActiveFile() const;
    [[nodiscard]] juce::File getLastErrorFile() const;
    [[nodiscard]] juce::File getSlotMetaFile(const juce::String& slotName) const;
    [[nodiscard]] juce::File getSlotDataFile(const juce::String& slotName) const;

    [[nodiscard]] bool readSlot(const juce::String& slotName,
                                juce::MemoryBlock& outOpaqueState,
                                SceneSnapshotMetadata& outMetadata,
                                juce::String& outError) const;

    [[nodiscard]] static juce::String metadataToJson(const SceneSnapshotMetadata& meta);
    [[nodiscard]] static bool jsonToMetadata(const juce::String& jsonText,
                                             SceneSnapshotMetadata& outMeta);

    AppPaths appPaths;
};
} // namespace omnitube
