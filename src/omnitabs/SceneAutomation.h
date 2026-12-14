#pragma once

#include "core/AppPaths.h"
#include "omnitabs/SyncMap.h"
#include "omnitabs/TransportCoordinator.h"
#include "scenes/SceneManager.h"

#include <juce_core/juce_core.h>

#include <cstdint>
#include <optional>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace omnitube::omnitabs
{

enum class SceneCueActionType
{
    snapshot = 0,       // Off-RT opaque VST3 state restore via SceneManager + RecoveryJournal
    midiProgramOrCc = 1, // Lock-free RT MIDI PC/CC injection (zero callback pause)
    manualReminder = 2  // Non-intrusive visual banner reminder (zero plugin mutation)
};

enum class SceneSeekPolicy
{
    restoreLastPriorCue = 0, // Restore at most the single latest cue <= seek target (never cascade skipped cues)
    keepManual = 1           // Keep current scene on seek until next forward cue
};

enum class SceneOverrideMode
{
    none = 0,
    untilNextCue = 1,
    lockedUntilReenabled = 2
};

struct SceneCue
{
    juce::String id;
    juce::String songId;
    juce::String scoreRevisionHash;
    juce::String syncMapKey;

    int barIndex = 0;         // 0-based master bar index
    double barPosition = 0.0; // [0.0, 1.0) fractional beat position inside bar
    int barOccurrence = 0;    // 0-based repeat / ending occurrence
    double derivedTimeMs = 0.0; // Derived timestamp from SyncMap (never sole source of truth)

    juce::String sceneId;
    juce::String sceneNameHint;
    SceneCueActionType actionType = SceneCueActionType::snapshot;

    // Used only when actionType == midiProgramOrCc (explicit user config, never invented IDs)
    int midiChannel = 1;    // 1..16
    int midiProgram = -1;   // -1 = disabled, 0..127 = Program Change
    int midiCcNumber = -1;  // -1 = disabled, 0..127 = Control Change
    int midiCcValue = 0;    // 0..127

    double preRollMs = 30.0; // Clamped to [0.0, 500.0]
    bool enabled = true;
    juce::String label;

    [[nodiscard]] double scoreBarCoordinate() const noexcept
    {
        return static_cast<double>(barIndex) + barPosition;
    }

    [[nodiscard]] double effectiveTriggerTimeMs() const noexcept
    {
        return derivedTimeMs > preRollMs ? (derivedTimeMs - preRollMs) : 0.0;
    }
};

struct SceneAutomationSongConfig
{
    static constexpr int kCurrentSchemaVersion = 1;

    int schemaVersion = kCurrentSchemaVersion;
    juce::String songId;
    juce::String scoreRevisionHash;
    juce::String syncMapKey;

    bool automationEnabled = false;          // Strictly opt-in per song
    bool autoLoadInitialSceneOnOpen = false; // Explicit preference (default false)
    SceneSeekPolicy seekPolicy = SceneSeekPolicy::restoreLastPriorCue;
    std::vector<SceneCue> cues;
};

class SceneAutomationDocument
{
public:
    static constexpr size_t kMaxUndoDepth = 64;
    static constexpr double kMinPreRollMs = 0.0;
    static constexpr double kMaxPreRollMs = 500.0;

    SceneAutomationDocument() = default;

    [[nodiscard]] const SceneAutomationSongConfig& getConfig() const noexcept { return config; }
    [[nodiscard]] SceneAutomationSongConfig& getMutableConfig() noexcept { return config; }

    void resetForSong(const juce::String& songId,
                      const juce::String& scoreRevisionHash = {},
                      const juce::String& syncMapKey = {});

    void setAutomationEnabled(bool enabled);
    void setAutoLoadInitialSceneOnOpen(bool enabled);
    void setSeekPolicy(SceneSeekPolicy policy);

    juce::String upsertCue(SceneCue cue);
    bool removeCueById(const juce::String& cueId);
    juce::String duplicateCueById(const juce::String& cueId, int barOffset = 1);
    bool moveCue(const juce::String& cueId, int newBarIndex, double newBarPosition, int newBarOccurrence);

    void recomputeDerivedTimes(const SyncMap& syncMap, int totalBarsHint = 0);

    [[nodiscard]] bool hasRevisionMismatch(const juce::String& currentScoreSha256) const noexcept;
    [[nodiscard]] bool hasSyncMapMismatch(const juce::String& currentMediaSourceKey) const noexcept;

    [[nodiscard]] bool canUndo() const noexcept { return !undoStack.empty(); }
    [[nodiscard]] bool canRedo() const noexcept { return !redoStack.empty(); }
    bool undo();
    bool redo();

    [[nodiscard]] juce::var toVar() const;
    [[nodiscard]] static bool fromVar(const juce::var& v, SceneAutomationDocument& outDoc, juce::String* outError = nullptr);

    [[nodiscard]] static juce::File getAutomationFile(const AppPaths& paths, const juce::String& songId);
    static bool saveForSong(const AppPaths& paths, const SceneAutomationDocument& doc);
    static bool loadForSong(const AppPaths& paths, const juce::String& songId, SceneAutomationDocument& outDoc);

    [[nodiscard]] static juce::String generateCueId();
    [[nodiscard]] static juce::String actionTypeToString(SceneCueActionType type);
    [[nodiscard]] static SceneCueActionType actionTypeFromString(const juce::String& str);
    [[nodiscard]] static juce::String seekPolicyToString(SceneSeekPolicy policy);
    [[nodiscard]] static SceneSeekPolicy seekPolicyFromString(const juce::String& str);

private:
    void pushUndoSnapshot();
    void sortCuesDeterministically();

    SceneAutomationSongConfig config;
    std::vector<SceneAutomationSongConfig> undoStack;
    std::vector<SceneAutomationSongConfig> redoStack;
};

struct PreloadedScenePayload
{
    bool valid = false;
    SceneRecord record;
    juce::MemoryBlock opaqueState;
    juce::String errorMessage;
};

struct SceneAutomationMetrics
{
    int firedCount = 0;
    int skippedOnSeekCount = 0;
    int lateSkippedCount = 0;
    int duplicatePreventedCount = 0;
    int failureCount = 0;
    double lastDeltaMs = 0.0;
    std::vector<double> absDeltasMs;

    [[nodiscard]] double computePercentileMs(double p01) const;
    [[nodiscard]] double computeMaxDeltaMs() const noexcept;
    void reset();
};

struct SceneCueEvaluationResult
{
    bool triggered = false;
    SceneCue cue;
    bool hasPreloadedScene = false;
    PreloadedScenePayload preloadedScene;
    std::optional<SceneCue> nextUpcomingCue;
    bool seekRearmed = false;
    bool overrideSuppressed = false;
    bool circuitBreakerTripped = false;
    juce::String statusNotice;
};

class SceneAutomationEngine
{
public:
    static constexpr double kMaxLateToleranceMs = 400.0;
    static constexpr double kBackwardSeekThresholdMs = 50.0;
    static constexpr double kForwardSeekJumpThresholdMs = 750.0;
    static constexpr int kMaxConsecutiveFailures = 2;
    static constexpr float kMaxSafeAutomatedOutputGain = 0.50f;

    SceneAutomationEngine() = default;

    void armSession(uint64_t sessionGeneration,
                    SyncClockMode mode,
                    const SceneAutomationDocument& doc,
                    const SyncMap& syncMap,
                    const SceneManager* preloaderScenes = nullptr);

    void disarm();

    void setOverrideMode(SceneOverrideMode mode);
    [[nodiscard]] SceneOverrideMode getOverrideMode() const noexcept { return overrideMode; }
    void notifyManualSceneChange(const juce::String& sceneId);

    // Evaluates canonical OmniTabs transport time. Must be called off the RT audio callback.
    [[nodiscard]] SceneCueEvaluationResult evaluateAtTime(uint64_t generation,
                                                          double mediaTimeMs,
                                                          bool isPlaying,
                                                          double playbackSpeed = 1.0);

    // Records execution outcome so consecutive failures trip the circuit breaker safely (no retry loops).
    bool recordExecutionOutcome(bool ok, const juce::String& errorMessage = {});

    [[nodiscard]] bool isArmed() const noexcept { return armed; }
    [[nodiscard]] bool isAutomationActive() const noexcept { return armed && automationEnabled && !circuitBreakerTripped; }
    [[nodiscard]] bool isCircuitBreakerTripped() const noexcept { return circuitBreakerTripped; }
    [[nodiscard]] int getMissingPreloadedSceneCount() const noexcept { return missingSceneCount; }
    [[nodiscard]] const SceneAutomationMetrics& getMetrics() const noexcept { return metrics; }
    [[nodiscard]] const juce::String& getLastError() const noexcept { return lastError; }
    [[nodiscard]] std::optional<SceneCue> getNextUpcomingCue(double mediaTimeMs) const;

    [[nodiscard]] static float clampSafeAutomatedOutputGain(float requestedGain) noexcept;
    [[nodiscard]] static juce::String getBackendPrecisionSummary(SyncClockMode mode);

private:
    [[nodiscard]] std::string makeFiredKey(const juce::String& cueId, int pass) const;
    void markPriorCuesPassed(double mediaTimeMs);

    bool armed = false;
    bool automationEnabled = false;
    bool circuitBreakerTripped = false;
    uint64_t armedGeneration = 0;
    SyncClockMode clockMode = SyncClockMode::alphaTabSynth;
    SceneSeekPolicy seekPolicy = SceneSeekPolicy::restoreLastPriorCue;
    SceneOverrideMode overrideMode = SceneOverrideMode::none;

    double lastEvaluatedMediaMs = -1.0;
    int currentLoopPass = 0;
    int consecutiveFailures = 0;
    int missingSceneCount = 0;
    juce::String lastError;

    std::vector<SceneCue> armedCues;
    std::unordered_map<std::string, PreloadedScenePayload> preloadedScenes;
    std::unordered_set<std::string> firedCueKeys;
    SceneAutomationMetrics metrics;
};

} // namespace omnitube::omnitabs
