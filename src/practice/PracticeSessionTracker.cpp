#include "practice/PracticeSessionTracker.h"
#include "core/RecoveryJournal.h"

#include <algorithm>

namespace omnitube::practice
{
PracticeSessionTracker::PracticeSessionTracker(const AppPaths& paths)
    : appPaths(paths)
{
}

juce::File PracticeSessionTracker::getSessionsFile() const
{
    return appPaths.getPracticeDir().getChildFile("sessions.json");
}

void PracticeSessionTracker::startSession(const juce::String& guitarName,
                                          const juce::String& exerciseOrScene,
                                          double bpm,
                                          const juce::String& goal)
{
    active = true;
    startMonoSeconds = juce::Time::getMillisecondCounterHiRes() * 0.001;

    currentSession = PracticeSessionRecord {};
    currentSession.sessionId = juce::Uuid().toString();
    currentSession.startedUtc = juce::Time::getCurrentTime().toISO8601(true);
    currentSession.guitarName = guitarName;
    currentSession.exerciseOrScene = exerciseOrScene;
    currentSession.bpm = bpm;
    currentSession.goal = goal;
}

double PracticeSessionTracker::getElapsedSeconds() const noexcept
{
    if (!active)
        return 0.0;

    const double nowSec = juce::Time::getMillisecondCounterHiRes() * 0.001;
    return std::max(0.0, nowSec - startMonoSeconds);
}

bool PracticeSessionTracker::stopAndSaveSession(const juce::String& notes,
                                                int recordingsCount,
                                                PracticeSessionRecord& outRecord)
{
    if (!active)
        return false;

    currentSession.endedUtc = juce::Time::getCurrentTime().toISO8601(true);
    currentSession.durationSeconds = getElapsedSeconds();
    currentSession.notes = notes;
    currentSession.recordingsCount = std::max(0, recordingsCount);
    active = false;

    auto all = listSessions();
    all.insert(all.begin(), currentSession);
    if (!saveAll(all))
        return false;

    outRecord = currentSession;
    return true;
}

std::vector<PracticeSessionRecord> PracticeSessionTracker::listSessions() const
{
    std::vector<PracticeSessionRecord> result;
    const auto file = getSessionsFile();
    if (!file.existsAsFile())
        return result;

    juce::var parsed;
    if (juce::JSON::parse(file.loadFileAsString(), parsed).failed() || !parsed.isObject())
        return result;

    auto* root = parsed.getDynamicObject();
    if (root == nullptr)
        return result;

    const auto arrVar = root->getProperty("sessions");
    if (!arrVar.isArray())
        return result;

    for (const auto& item : *arrVar.getArray())
    {
        auto* obj = item.getDynamicObject();
        if (obj == nullptr)
            continue;

        PracticeSessionRecord r;
        r.sessionId = obj->getProperty("sessionId").toString();
        r.startedUtc = obj->getProperty("startedUtc").toString();
        r.endedUtc = obj->getProperty("endedUtc").toString();
        r.durationSeconds = static_cast<double>(obj->getProperty("durationSeconds"));
        r.guitarName = obj->getProperty("guitarName").toString();
        r.exerciseOrScene = obj->getProperty("exerciseOrScene").toString();
        r.bpm = static_cast<double>(obj->getProperty("bpm"));
        r.recordingsCount = static_cast<int>(obj->getProperty("recordingsCount"));
        r.goal = obj->getProperty("goal").toString();
        r.notes = obj->getProperty("notes").toString();
        if (r.sessionId.isNotEmpty())
            result.push_back(std::move(r));
    }

    return result;
}

double PracticeSessionTracker::getTotalPracticeSeconds() const
{
    double total = 0.0;
    for (const auto& s : listSessions())
        total += std::max(0.0, s.durationSeconds);
    return total;
}

bool PracticeSessionTracker::saveAll(const std::vector<PracticeSessionRecord>& sessions) const
{
    if (!appPaths.ensureUserDirectoriesExist())
        return false;

    juce::Array<juce::var> arr;
    for (const auto& s : sessions)
    {
        auto obj = std::make_unique<juce::DynamicObject>();
        obj->setProperty("sessionId", s.sessionId);
        obj->setProperty("startedUtc", s.startedUtc);
        obj->setProperty("endedUtc", s.endedUtc);
        obj->setProperty("durationSeconds", s.durationSeconds);
        obj->setProperty("guitarName", s.guitarName);
        obj->setProperty("exerciseOrScene", s.exerciseOrScene);
        obj->setProperty("bpm", s.bpm);
        obj->setProperty("recordingsCount", s.recordingsCount);
        obj->setProperty("goal", s.goal);
        obj->setProperty("notes", s.notes);
        arr.add(juce::var(obj.release()));
    }

    auto root = std::make_unique<juce::DynamicObject>();
    root->setProperty("schemaVersion", 1);
    root->setProperty("sessions", arr);
    return RecoveryJournal::writeAtomicTextFile(getSessionsFile(), juce::JSON::toString(juce::var(root.release()), false));
}
} // namespace omnitube::practice
