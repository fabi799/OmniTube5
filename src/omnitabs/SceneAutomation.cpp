#include "omnitabs/SceneAutomation.h"

#include <algorithm>
#include <cmath>

namespace omnitube::omnitabs
{
namespace
{
juce::String sanitizeIdForFilename(const juce::String& raw)
{
    juce::String out;
    for (int i = 0; i < raw.length() && out.length() < 64; ++i)
    {
        const auto c = raw[i];
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
            (c >= '0' && c <= '9') || c == '-' || c == '_')
            out += c;
        else if (c == ' ')
            out += '_';
    }
    return out.isEmpty() ? "song" : out.toLowerCase();
}

double computeFallbackBarDurationMs(const SyncMap& syncMap) noexcept
{
    const double bpm = (syncMap.defaultTempoBpm >= 20.0 && syncMap.defaultTempoBpm <= 400.0)
                           ? syncMap.defaultTempoBpm
                           : 120.0;
    const int beats = std::clamp(syncMap.beatsPerBar, 1, 16);
    return (60000.0 / bpm) * static_cast<double>(beats);
}

// Resolves a cue's derived media time (ms) from SyncMap, respecting barOccurrence repeats when present.
double resolveCueMediaTimeMs(const SceneCue& cue, const SyncMap& syncMap, int totalBarsHint) noexcept
{
    const double coord = cue.scoreBarCoordinate();
    const auto& pts = syncMap.getPoints();

    if (!pts.empty())
    {
        // Check if SyncMap has explicit points for this exact barOccurrence
        std::vector<const SyncPoint*> occPts;
        for (const auto& p : pts)
        {
            if (p.barOccurrence == cue.barOccurrence)
                occPts.push_back(&p);
        }

        if (occPts.size() >= 2)
        {
            const auto* first = occPts.front();
            const auto* last = occPts.back();
            if (coord <= first->scoreBarCoordinate())
            {
                const double barMs = computeFallbackBarDurationMs(syncMap);
                const double deltaBars = coord - first->scoreBarCoordinate();
                return std::max(0.0, first->mediaTimeMs + deltaBars * barMs + syncMap.leadInOffsetMs);
            }
            if (coord >= last->scoreBarCoordinate())
            {
                const double barMs = computeFallbackBarDurationMs(syncMap);
                const double deltaBars = coord - last->scoreBarCoordinate();
                return std::max(0.0, last->mediaTimeMs + deltaBars * barMs + syncMap.leadInOffsetMs);
            }
            for (size_t i = 0; i + 1 < occPts.size(); ++i)
            {
                const double c0 = occPts[i]->scoreBarCoordinate();
                const double c1 = occPts[i + 1]->scoreBarCoordinate();
                if (coord >= c0 && coord <= c1 && (c1 - c0) > 1e-9)
                {
                    const double t = (coord - c0) / (c1 - c0);
                    const double ms = occPts[i]->mediaTimeMs + t * (occPts[i + 1]->mediaTimeMs - occPts[i]->mediaTimeMs);
                    return std::max(0.0, ms + syncMap.leadInOffsetMs);
                }
            }
        }
        else if (occPts.size() == 1)
        {
            const double barMs = computeFallbackBarDurationMs(syncMap);
            const double deltaBars = coord - occPts[0]->scoreBarCoordinate();
            return std::max(0.0, occPts[0]->mediaTimeMs + deltaBars * barMs + syncMap.leadInOffsetMs);
        }
    }

    // Standard SyncMap piecewise-linear mapping for occurrence 0, or offset by repeat span for occurrence > 0
    const double baseMs = syncMap.barCoordinateToMediaMs(coord);
    if (cue.barOccurrence <= 0)
        return std::max(0.0, baseMs);

    const int spanBars = std::max(1, totalBarsHint > 0 ? totalBarsHint : (cue.barIndex + 1));
    const double repeatOffsetMs = static_cast<double>(cue.barOccurrence) * static_cast<double>(spanBars)
                                  * computeFallbackBarDurationMs(syncMap);
    return std::max(0.0, baseMs + repeatOffsetMs);
}
} // namespace

// ============================================================================
// SceneAutomationDocument
// ============================================================================

juce::String SceneAutomationDocument::generateCueId()
{
    return "cue_" + juce::Uuid().toString().removeCharacters("-").substring(0, 12);
}

juce::String SceneAutomationDocument::actionTypeToString(SceneCueActionType type)
{
    switch (type)
    {
        case SceneCueActionType::snapshot:        return "snapshot";
        case SceneCueActionType::midiProgramOrCc: return "midi";
        case SceneCueActionType::manualReminder:  return "reminder";
    }
    return "snapshot";
}

SceneCueActionType SceneAutomationDocument::actionTypeFromString(const juce::String& str)
{
    const auto s = str.trim().toLowerCase();
    if (s == "midi" || s == "midiprogramorcc") return SceneCueActionType::midiProgramOrCc;
    if (s == "reminder" || s == "manualreminder") return SceneCueActionType::manualReminder;
    return SceneCueActionType::snapshot;
}

juce::String SceneAutomationDocument::seekPolicyToString(SceneSeekPolicy policy)
{
    return policy == SceneSeekPolicy::keepManual ? "keepManual" : "restoreLastPriorCue";
}

SceneSeekPolicy SceneAutomationDocument::seekPolicyFromString(const juce::String& str)
{
    return str.trim().equalsIgnoreCase("keepManual")
               ? SceneSeekPolicy::keepManual
               : SceneSeekPolicy::restoreLastPriorCue;
}

void SceneAutomationDocument::resetForSong(const juce::String& songId,
                                           const juce::String& scoreRevisionHash,
                                           const juce::String& syncMapKey)
{
    config = SceneAutomationSongConfig {};
    config.songId = songId;
    config.scoreRevisionHash = scoreRevisionHash;
    config.syncMapKey = syncMapKey;
    undoStack.clear();
    redoStack.clear();
}

void SceneAutomationDocument::pushUndoSnapshot()
{
    undoStack.push_back(config);
    if (undoStack.size() > kMaxUndoDepth)
        undoStack.erase(undoStack.begin());
    redoStack.clear();
}

void SceneAutomationDocument::sortCuesDeterministically()
{
    std::stable_sort(config.cues.begin(), config.cues.end(),
                     [](const SceneCue& a, const SceneCue& b)
                     {
                         if (a.barOccurrence != b.barOccurrence)
                             return a.barOccurrence < b.barOccurrence;
                         if (a.barIndex != b.barIndex)
                             return a.barIndex < b.barIndex;
                         if (std::abs(a.barPosition - b.barPosition) > 1e-6)
                             return a.barPosition < b.barPosition;
                         return a.id < b.id;
                     });
}

void SceneAutomationDocument::setAutomationEnabled(bool enabled)
{
    if (config.automationEnabled == enabled)
        return;
    pushUndoSnapshot();
    config.automationEnabled = enabled;
}

void SceneAutomationDocument::setAutoLoadInitialSceneOnOpen(bool enabled)
{
    if (config.autoLoadInitialSceneOnOpen == enabled)
        return;
    pushUndoSnapshot();
    config.autoLoadInitialSceneOnOpen = enabled;
}

void SceneAutomationDocument::setSeekPolicy(SceneSeekPolicy policy)
{
    if (config.seekPolicy == policy)
        return;
    pushUndoSnapshot();
    config.seekPolicy = policy;
}

juce::String SceneAutomationDocument::upsertCue(SceneCue cue)
{
    pushUndoSnapshot();
    if (cue.id.isEmpty())
        cue.id = generateCueId();
    if (cue.songId.isEmpty())
        cue.songId = config.songId;
    if (cue.scoreRevisionHash.isEmpty())
        cue.scoreRevisionHash = config.scoreRevisionHash;
    if (cue.syncMapKey.isEmpty())
        cue.syncMapKey = config.syncMapKey;

    cue.barIndex = std::max(0, cue.barIndex);
    cue.barPosition = std::clamp(std::isfinite(cue.barPosition) ? cue.barPosition : 0.0, 0.0, 0.9999);
    cue.barOccurrence = std::max(0, cue.barOccurrence);
    cue.preRollMs = std::clamp(std::isfinite(cue.preRollMs) ? cue.preRollMs : 30.0, kMinPreRollMs, kMaxPreRollMs);
    cue.midiChannel = std::clamp(cue.midiChannel, 1, 16);
    if (cue.midiProgram >= 0) cue.midiProgram = std::clamp(cue.midiProgram, 0, 127);
    if (cue.midiCcNumber >= 0) cue.midiCcNumber = std::clamp(cue.midiCcNumber, 0, 127);
    cue.midiCcValue = std::clamp(cue.midiCcValue, 0, 127);

    const auto id = cue.id;
    bool updated = false;
    for (auto& existing : config.cues)
    {
        if (existing.id == id)
        {
            existing = std::move(cue);
            updated = true;
            break;
        }
    }
    if (!updated)
        config.cues.push_back(std::move(cue));

    sortCuesDeterministically();
    return id;
}

bool SceneAutomationDocument::removeCueById(const juce::String& cueId)
{
    const auto it = std::find_if(config.cues.begin(), config.cues.end(),
                                 [&](const SceneCue& c) { return c.id == cueId; });
    if (it == config.cues.end())
        return false;
    pushUndoSnapshot();
    config.cues.erase(it);
    return true;
}

juce::String SceneAutomationDocument::duplicateCueById(const juce::String& cueId, int barOffset)
{
    const auto it = std::find_if(config.cues.begin(), config.cues.end(),
                                 [&](const SceneCue& c) { return c.id == cueId; });
    if (it == config.cues.end())
        return {};

    SceneCue copy = *it;
    copy.id = generateCueId();
    copy.barIndex = std::max(0, copy.barIndex + barOffset);
    if (copy.label.isNotEmpty())
        copy.label += " (copia)";
    return upsertCue(std::move(copy));
}

bool SceneAutomationDocument::moveCue(const juce::String& cueId,
                                      int newBarIndex,
                                      double newBarPosition,
                                      int newBarOccurrence)
{
    const auto it = std::find_if(config.cues.begin(), config.cues.end(),
                                 [&](const SceneCue& c) { return c.id == cueId; });
    if (it == config.cues.end())
        return false;

    pushUndoSnapshot();
    it->barIndex = std::max(0, newBarIndex);
    it->barPosition = std::clamp(std::isfinite(newBarPosition) ? newBarPosition : 0.0, 0.0, 0.9999);
    it->barOccurrence = std::max(0, newBarOccurrence);
    sortCuesDeterministically();
    return true;
}

void SceneAutomationDocument::recomputeDerivedTimes(const SyncMap& syncMap, int totalBarsHint)
{
    for (auto& c : config.cues)
        c.derivedTimeMs = resolveCueMediaTimeMs(c, syncMap, totalBarsHint);
}

bool SceneAutomationDocument::hasRevisionMismatch(const juce::String& currentScoreSha256) const noexcept
{
    const auto cur = currentScoreSha256.trim();
    const auto saved = config.scoreRevisionHash.trim();
    return cur.isNotEmpty() && saved.isNotEmpty() && !cur.equalsIgnoreCase(saved);
}

bool SceneAutomationDocument::hasSyncMapMismatch(const juce::String& currentMediaSourceKey) const noexcept
{
    const auto cur = currentMediaSourceKey.trim();
    const auto saved = config.syncMapKey.trim();
    return cur.isNotEmpty() && saved.isNotEmpty() && !cur.equalsIgnoreCase(saved);
}

bool SceneAutomationDocument::undo()
{
    if (undoStack.empty())
        return false;
    redoStack.push_back(config);
    config = std::move(undoStack.back());
    undoStack.pop_back();
    return true;
}

bool SceneAutomationDocument::redo()
{
    if (redoStack.empty())
        return false;
    undoStack.push_back(config);
    config = std::move(redoStack.back());
    redoStack.pop_back();
    return true;
}

juce::var SceneAutomationDocument::toVar() const
{
    auto root = std::make_unique<juce::DynamicObject>();
    root->setProperty("schemaVersion", SceneAutomationSongConfig::kCurrentSchemaVersion);
    root->setProperty("songId", config.songId);
    root->setProperty("scoreRevisionHash", config.scoreRevisionHash);
    root->setProperty("syncMapKey", config.syncMapKey);
    root->setProperty("automationEnabled", config.automationEnabled);
    root->setProperty("autoLoadInitialSceneOnOpen", config.autoLoadInitialSceneOnOpen);
    root->setProperty("seekPolicy", seekPolicyToString(config.seekPolicy));

    juce::Array<juce::var> arr;
    for (const auto& c : config.cues)
    {
        auto o = std::make_unique<juce::DynamicObject>();
        o->setProperty("id", c.id);
        o->setProperty("songId", c.songId);
        o->setProperty("scoreRevisionHash", c.scoreRevisionHash);
        o->setProperty("syncMapKey", c.syncMapKey);
        o->setProperty("barIndex", c.barIndex);
        o->setProperty("barPosition", c.barPosition);
        o->setProperty("barOccurrence", c.barOccurrence);
        o->setProperty("derivedTimeMs", c.derivedTimeMs);
        o->setProperty("sceneId", c.sceneId);
        o->setProperty("sceneNameHint", c.sceneNameHint);
        o->setProperty("actionType", actionTypeToString(c.actionType));
        o->setProperty("midiChannel", c.midiChannel);
        o->setProperty("midiProgram", c.midiProgram);
        o->setProperty("midiCcNumber", c.midiCcNumber);
        o->setProperty("midiCcValue", c.midiCcValue);
        o->setProperty("preRollMs", c.preRollMs);
        o->setProperty("enabled", c.enabled);
        o->setProperty("label", c.label);
        arr.add(juce::var(o.release()));
    }
    root->setProperty("cues", arr);
    return juce::var(root.release());
}

bool SceneAutomationDocument::fromVar(const juce::var& v, SceneAutomationDocument& outDoc, juce::String* outError)
{
    auto* root = v.getDynamicObject();
    if (root == nullptr)
    {
        if (outError != nullptr) *outError = "JSON de automatización inválido.";
        return false;
    }

    SceneAutomationDocument parsed;
    parsed.config.schemaVersion = root->hasProperty("schemaVersion")
                                      ? static_cast<int>(root->getProperty("schemaVersion"))
                                      : SceneAutomationSongConfig::kCurrentSchemaVersion;
    parsed.config.songId = root->getProperty("songId").toString();
    parsed.config.scoreRevisionHash = root->getProperty("scoreRevisionHash").toString();
    parsed.config.syncMapKey = root->getProperty("syncMapKey").toString();
    parsed.config.automationEnabled = static_cast<bool>(root->getProperty("automationEnabled"));
    parsed.config.autoLoadInitialSceneOnOpen = static_cast<bool>(root->getProperty("autoLoadInitialSceneOnOpen"));
    parsed.config.seekPolicy = seekPolicyFromString(root->getProperty("seekPolicy").toString());

    if (auto* arr = root->getProperty("cues").getArray())
    {
        for (const auto& item : *arr)
        {
            auto* o = item.getDynamicObject();
            if (o == nullptr) continue;

            SceneCue c;
            c.id = o->getProperty("id").toString();
            if (c.id.isEmpty()) c.id = generateCueId();
            c.songId = o->getProperty("songId").toString();
            c.scoreRevisionHash = o->getProperty("scoreRevisionHash").toString();
            c.syncMapKey = o->getProperty("syncMapKey").toString();
            c.barIndex = std::max(0, static_cast<int>(o->getProperty("barIndex")));
            c.barPosition = std::clamp(static_cast<double>(o->getProperty("barPosition")), 0.0, 0.9999);
            c.barOccurrence = std::max(0, static_cast<int>(o->getProperty("barOccurrence")));
            c.derivedTimeMs = std::max(0.0, static_cast<double>(o->getProperty("derivedTimeMs")));
            c.sceneId = o->getProperty("sceneId").toString();
            c.sceneNameHint = o->getProperty("sceneNameHint").toString();
            c.actionType = actionTypeFromString(o->getProperty("actionType").toString());
            c.midiChannel = std::clamp(o->hasProperty("midiChannel") ? static_cast<int>(o->getProperty("midiChannel")) : 1, 1, 16);
            c.midiProgram = o->hasProperty("midiProgram") ? static_cast<int>(o->getProperty("midiProgram")) : -1;
            c.midiCcNumber = o->hasProperty("midiCcNumber") ? static_cast<int>(o->getProperty("midiCcNumber")) : -1;
            c.midiCcValue = std::clamp(o->hasProperty("midiCcValue") ? static_cast<int>(o->getProperty("midiCcValue")) : 0, 0, 127);
            c.preRollMs = std::clamp(o->hasProperty("preRollMs") ? static_cast<double>(o->getProperty("preRollMs")) : 30.0,
                                     kMinPreRollMs, kMaxPreRollMs);
            c.enabled = o->hasProperty("enabled") ? static_cast<bool>(o->getProperty("enabled")) : true;
            c.label = o->getProperty("label").toString();
            parsed.config.cues.push_back(std::move(c));
        }
    }

    parsed.sortCuesDeterministically();
    outDoc = std::move(parsed);
    return true;
}

juce::File SceneAutomationDocument::getAutomationFile(const AppPaths& paths, const juce::String& songId)
{
    return paths.getOmniTabsDir().getChildFile("automation").getChildFile(sanitizeIdForFilename(songId) + ".automation.json");
}

bool SceneAutomationDocument::saveForSong(const AppPaths& paths, const SceneAutomationDocument& doc)
{
    const auto& songId = doc.getConfig().songId;
    if (songId.isEmpty() || !paths.ensureUserDirectoriesExist())
        return false;

    const auto target = getAutomationFile(paths, songId);
    const auto parent = target.getParentDirectory();
    if (!parent.isDirectory() && !parent.createDirectory())
        return false;

    const auto tmp = parent.getChildFile(target.getFileName() + ".tmp");
    if (!tmp.replaceWithText(juce::JSON::toString(doc.toVar(), false)))
        return false;
    if (!tmp.moveFileTo(target))
    {
        tmp.deleteFile();
        return false;
    }
    return true;
}

bool SceneAutomationDocument::loadForSong(const AppPaths& paths, const juce::String& songId, SceneAutomationDocument& outDoc)
{
    if (songId.isEmpty())
        return false;
    const auto f = getAutomationFile(paths, songId);
    if (!f.existsAsFile())
        return false;
    juce::var parsed;
    if (juce::JSON::parse(f.loadFileAsString(), parsed).failed())
        return false;
    return fromVar(parsed, outDoc);
}

// ============================================================================
// SceneAutomationMetrics
// ============================================================================

double SceneAutomationMetrics::computePercentileMs(double p01) const
{
    if (absDeltasMs.empty())
        return 0.0;
    auto copy = absDeltasMs;
    std::sort(copy.begin(), copy.end());
    const double clamped = std::clamp(p01, 0.0, 1.0);
    const size_t idx = static_cast<size_t>(std::round(clamped * static_cast<double>(copy.size() - 1)));
    return copy[std::min(idx, copy.size() - 1)];
}

double SceneAutomationMetrics::computeMaxDeltaMs() const noexcept
{
    double m = 0.0;
    for (double d : absDeltasMs)
        m = std::max(m, d);
    return m;
}

void SceneAutomationMetrics::reset()
{
    firedCount = 0;
    skippedOnSeekCount = 0;
    lateSkippedCount = 0;
    duplicatePreventedCount = 0;
    failureCount = 0;
    lastDeltaMs = 0.0;
    absDeltasMs.clear();
}

// ============================================================================
// SceneAutomationEngine
// ============================================================================

float SceneAutomationEngine::clampSafeAutomatedOutputGain(float requestedGain) noexcept
{
    if (!std::isfinite(requestedGain))
        return 0.25f;
    return std::clamp(requestedGain, 0.0f, kMaxSafeAutomatedOutputGain);
}

juce::String SceneAutomationEngine::getBackendPrecisionSummary(SyncClockMode mode)
{
    switch (mode)
    {
        case SyncClockMode::localAudioNative:
            return juce::String::fromUTF8("Audio Local: reloj nativo (MIDI PC/CC sub-bloque; Snapshot VST3 ~25-45 ms fade seguro).");
        case SyncClockMode::alphaTabSynth:
            return juce::String::fromUTF8("Synth alphaTab: reloj WebView2 (precisión ~30-60 ms; Snapshot VST3 fuera del hilo RT).");
        case SyncClockMode::youtubeIframe:
            return juce::String::fromUTF8("YouTube IFrame: precisión limitada (~100-250 ms; recomendado aviso manual o margen amplio).");
    }
    return {};
}

void SceneAutomationEngine::armSession(uint64_t sessionGeneration,
                                       SyncClockMode mode,
                                       const SceneAutomationDocument& doc,
                                       const SyncMap& syncMap,
                                       const SceneManager* preloaderScenes)
{
    armed = true;
    armedGeneration = sessionGeneration;
    clockMode = mode;
    automationEnabled = doc.getConfig().automationEnabled;
    seekPolicy = doc.getConfig().seekPolicy;
    circuitBreakerTripped = false;
    consecutiveFailures = 0;
    missingSceneCount = 0;
    lastError.clear();
    lastEvaluatedMediaMs = -1.0;
    currentLoopPass = 0;
    firedCueKeys.clear();
    preloadedScenes.clear();

    // Copy cues and recompute derived times against the active SyncMap
    SceneAutomationDocument working = doc;
    working.recomputeDerivedTimes(syncMap);
    armedCues = working.getConfig().cues;

    // Sort by effective trigger time (then barOccurrence, barIndex, barPosition, id)
    std::stable_sort(armedCues.begin(), armedCues.end(),
                     [](const SceneCue& a, const SceneCue& b)
                     {
                         if (std::abs(a.derivedTimeMs - b.derivedTimeMs) > 1e-6)
                             return a.derivedTimeMs < b.derivedTimeMs;
                         if (a.barOccurrence != b.barOccurrence)
                             return a.barOccurrence < b.barOccurrence;
                         return a.id < b.id;
                     });

    // Preload snapshot payloads off-RT into RAM so zero disk I/O happens at transition time
    if (preloaderScenes != nullptr)
    {
        for (const auto& cue : armedCues)
        {
            if (!cue.enabled || cue.actionType != SceneCueActionType::snapshot || cue.sceneId.isEmpty())
                continue;
            const auto key = cue.sceneId.toStdString();
            if (preloadedScenes.find(key) != preloadedScenes.end())
                continue;

            PreloadedScenePayload payload;
            juce::String err;
            if (preloaderScenes->loadScene(cue.sceneId, payload.record, payload.opaqueState, err))
            {
                payload.valid = true;
            }
            else
            {
                payload.valid = false;
                payload.errorMessage = err;
                ++missingSceneCount;
            }
            preloadedScenes.emplace(key, std::move(payload));
        }
    }
}

void SceneAutomationEngine::disarm()
{
    armed = false;
    automationEnabled = false;
    armedCues.clear();
    firedCueKeys.clear();
    preloadedScenes.clear();
    lastEvaluatedMediaMs = -1.0;
}

void SceneAutomationEngine::setOverrideMode(SceneOverrideMode mode)
{
    overrideMode = mode;
}

void SceneAutomationEngine::notifyManualSceneChange(const juce::String& /*sceneId*/)
{
    if (overrideMode == SceneOverrideMode::none)
        overrideMode = SceneOverrideMode::untilNextCue;
}

std::string SceneAutomationEngine::makeFiredKey(const juce::String& cueId, int pass) const
{
    return cueId.toStdString() + "#" + std::to_string(pass);
}

void SceneAutomationEngine::markPriorCuesPassed(double mediaTimeMs)
{
    for (const auto& cue : armedCues)
    {
        if (cue.enabled && cue.effectiveTriggerTimeMs() <= mediaTimeMs)
            firedCueKeys.insert(makeFiredKey(cue.id, currentLoopPass));
    }
}

std::optional<SceneCue> SceneAutomationEngine::getNextUpcomingCue(double mediaTimeMs) const
{
    for (const auto& cue : armedCues)
    {
        if (!cue.enabled)
            continue;
        if (cue.derivedTimeMs > mediaTimeMs + 1.0)
            return cue;
    }
    return std::nullopt;
}

SceneCueEvaluationResult SceneAutomationEngine::evaluateAtTime(uint64_t generation,
                                                               double mediaTimeMs,
                                                               bool isPlaying,
                                                               double playbackSpeed)
{
    SceneCueEvaluationResult out;
    if (!armed || !automationEnabled || circuitBreakerTripped || !isPlaying)
        return out;
    if (generation != armedGeneration || !std::isfinite(mediaTimeMs) || mediaTimeMs < 0.0)
        return out;

    const double speed = std::clamp(std::isfinite(playbackSpeed) ? playbackSpeed : 1.0, 0.25, 2.0);
    out.nextUpcomingCue = getNextUpcomingCue(mediaTimeMs);

    const bool firstEvaluation = (lastEvaluatedMediaMs < 0.0);
    const bool backwardJump = (!firstEvaluation && (mediaTimeMs + kBackwardSeekThresholdMs < lastEvaluatedMediaMs));
    const bool largeForwardJump = (!firstEvaluation && (mediaTimeMs - lastEvaluatedMediaMs > kForwardSeekJumpThresholdMs * speed));
    const bool isInitialMidSongStart = (firstEvaluation && mediaTimeMs > kForwardSeekJumpThresholdMs);

    if (backwardJump || largeForwardJump || isInitialMidSongStart)
    {
        out.seekRearmed = true;
        ++currentLoopPass;
        firedCueKeys.clear();

        // Find the single most recent enabled cue at or before mediaTimeMs (never fire all skipped cues)
        const SceneCue* latestPrior = nullptr;
        int priorCount = 0;
        for (const auto& cue : armedCues)
        {
            if (!cue.enabled)
                continue;
            if (cue.derivedTimeMs <= mediaTimeMs)
            {
                latestPrior = &cue;
                ++priorCount;
                firedCueKeys.insert(makeFiredKey(cue.id, currentLoopPass));
            }
        }

        if (priorCount > 1)
            metrics.skippedOnSeekCount += (priorCount - 1);

        lastEvaluatedMediaMs = mediaTimeMs;

        if (latestPrior != nullptr && seekPolicy == SceneSeekPolicy::restoreLastPriorCue)
        {
            if (overrideMode == SceneOverrideMode::lockedUntilReenabled)
            {
                out.overrideSuppressed = true;
                out.statusNotice = juce::String::fromUTF8("Escena bloqueada manualmente (seek sin disparo automático).");
                return out;
            }
            if (overrideMode == SceneOverrideMode::untilNextCue)
                overrideMode = SceneOverrideMode::none;

            out.triggered = true;
            out.cue = *latestPrior;
            const auto it = preloadedScenes.find(latestPrior->sceneId.toStdString());
            if (it != preloadedScenes.end())
            {
                out.hasPreloadedScene = true;
                out.preloadedScene = it->second;
            }
            ++metrics.firedCount;
            out.statusNotice = juce::String::fromUTF8("Seek: restaurada última escena previa «")
                               + (latestPrior->label.isNotEmpty() ? latestPrior->label : latestPrior->sceneNameHint) + "».";
        }
        return out;
    }

    lastEvaluatedMediaMs = mediaTimeMs;

    // Collect all enabled cues due now that have not yet fired in this pass
    std::vector<const SceneCue*> dueCues;
    for (const auto& cue : armedCues)
    {
        if (!cue.enabled)
            continue;
        if (mediaTimeMs >= cue.effectiveTriggerTimeMs())
        {
            const auto key = makeFiredKey(cue.id, currentLoopPass);
            if (firedCueKeys.find(key) == firedCueKeys.end())
                dueCues.push_back(&cue);
        }
    }

    if (dueCues.empty())
        return out;

    // If multiple cues became due simultaneously or after a stall, skip stale intermediates and fire the latest
    const SceneCue* chosen = dueCues.back();
    if (dueCues.size() > 1)
    {
        for (size_t i = 0; i + 1 < dueCues.size(); ++i)
        {
            firedCueKeys.insert(makeFiredKey(dueCues[i]->id, currentLoopPass));
            if (mediaTimeMs - dueCues[i]->effectiveTriggerTimeMs() > kMaxLateToleranceMs)
                ++metrics.lateSkippedCount;
            else
                ++metrics.duplicatePreventedCount;
        }
    }

    firedCueKeys.insert(makeFiredKey(chosen->id, currentLoopPass));

    if (overrideMode == SceneOverrideMode::lockedUntilReenabled)
    {
        out.overrideSuppressed = true;
        out.statusNotice = juce::String::fromUTF8("Automatización retenida: escena bloqueada manualmente.");
        return out;
    }

    if (overrideMode == SceneOverrideMode::untilNextCue)
    {
        // Release manual override at this next cue boundary and proceed to fire it
        overrideMode = SceneOverrideMode::none;
    }

    out.triggered = true;
    out.cue = *chosen;
    const auto it = preloadedScenes.find(chosen->sceneId.toStdString());
    if (it != preloadedScenes.end())
    {
        out.hasPreloadedScene = true;
        out.preloadedScene = it->second;
    }

    const double deltaMs = mediaTimeMs - chosen->effectiveTriggerTimeMs();
    metrics.lastDeltaMs = deltaMs;
    metrics.absDeltasMs.push_back(std::abs(deltaMs));
    ++metrics.firedCount;
    out.nextUpcomingCue = getNextUpcomingCue(mediaTimeMs);
    return out;
}

bool SceneAutomationEngine::recordExecutionOutcome(bool ok, const juce::String& errorMessage)
{
    if (ok)
    {
        consecutiveFailures = 0;
        lastError.clear();
        return false;
    }

    ++consecutiveFailures;
    ++metrics.failureCount;
    lastError = errorMessage;

    if (consecutiveFailures >= kMaxConsecutiveFailures)
    {
        circuitBreakerTripped = true;
        automationEnabled = false;
        return true;
    }
    return false;
}

} // namespace omnitube::omnitabs
