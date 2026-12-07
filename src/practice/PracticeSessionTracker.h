#pragma once

#include "core/AppPaths.h"

#include <juce_core/juce_core.h>

#include <vector>

namespace omnitube::practice
{
struct PracticeSessionRecord
{
    juce::String sessionId;
    juce::String startedUtc;
    juce::String endedUtc;
    double durationSeconds = 0.0;
    juce::String guitarName;
    juce::String exerciseOrScene;
    double bpm = 120.0;
    int recordingsCount = 0;
    juce::String goal;
    juce::String notes;
};

// Manual practice session tracker (PROJECT_SPEC.md §18).
// Explicitly requires manual Start/Stop so app-open time is NEVER confused with real practice time.
class PracticeSessionTracker
{
public:
    explicit PracticeSessionTracker(const AppPaths& paths);

    void startSession(const juce::String& guitarName,
                      const juce::String& exerciseOrScene,
                      double bpm,
                      const juce::String& goal);

    [[nodiscard]] bool stopAndSaveSession(const juce::String& notes,
                                          int recordingsCount,
                                          PracticeSessionRecord& outRecord);

    [[nodiscard]] bool isSessionActive() const noexcept { return active; }
    [[nodiscard]] double getElapsedSeconds() const noexcept;

    [[nodiscard]] std::vector<PracticeSessionRecord> listSessions() const;
    [[nodiscard]] double getTotalPracticeSeconds() const;
    [[nodiscard]] juce::File getSessionsFile() const;

private:
    [[nodiscard]] bool saveAll(const std::vector<PracticeSessionRecord>& sessions) const;

    AppPaths appPaths;
    bool active = false;
    double startMonoSeconds = 0.0;
    PracticeSessionRecord currentSession;
};
} // namespace omnitube::practice
