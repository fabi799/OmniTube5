#pragma once

#include <juce_core/juce_core.h>
#include <cstdint>
#include <vector>

namespace omnitube::omnitabs
{

enum class SyncPointSource
{
    manual = 0,
    assistedAligner,
    imported
};

struct SyncPoint
{
    int barIndex = 0;          // 0-based master bar index
    double barPosition = 0.0;  // 0.0 .. <1.0 fractional position inside bar
    int barOccurrence = 0;     // 0-based repeat occurrence
    double mediaTimeMs = 0.0;  // timestamp in external media (ms), >= 0
    SyncPointSource source = SyncPointSource::manual;
    double confidence = 1.0;   // 0.0..1.0 (1.0 for manual)

    [[nodiscard]] double scoreBarCoordinate() const noexcept
    {
        return static_cast<double>(barIndex) + barPosition;
    }
};

struct SyncMapValidationResult
{
    bool ok = true;
    juce::String errorMessage;
};

class SyncMap
{
public:
    static constexpr int kCurrentSchemaVersion = 1;
    static constexpr size_t kMaxUndoDepth = 64;

    SyncMap() = default;

    int schemaVersion = kCurrentSchemaVersion;
    juce::String songId;
    juce::String mediaSourceKey; // e.g. "local:<sha256>" or "youtube:<videoId>"
    double leadInOffsetMs = 0.0; // global offset applied when mapping to/from external media
    double defaultTempoBpm = 120.0;
    int beatsPerBar = 4;

    [[nodiscard]] const std::vector<SyncPoint>& getPoints() const noexcept { return points; }
    [[nodiscard]] bool isEmpty() const noexcept { return points.empty(); }

    void clear();
    bool upsertPoint(const SyncPoint& point, juce::String* outError = nullptr);
    bool removePointAt(size_t index);
    bool setPoints(const std::vector<SyncPoint>& newPoints, juce::String* outError = nullptr);
    void setLeadInOffsetMs(double offsetMs);

    [[nodiscard]] bool canUndo() const noexcept { return !undoStack.empty(); }
    [[nodiscard]] bool canRedo() const noexcept { return !redoStack.empty(); }
    bool undo();
    bool redo();

    [[nodiscard]] SyncMapValidationResult validate() const;

    // Bidirectional piecewise-linear mapping between score bar coordinate (barIndex + barPosition)
    // and external media time in milliseconds.
    [[nodiscard]] double barCoordinateToMediaMs(double barCoordinate) const noexcept;
    [[nodiscard]] double mediaMsToBarCoordinate(double mediaTimeMs) const noexcept;

    // JSON persistence (schemaVersion = 1)
    [[nodiscard]] juce::var toVar() const;
    [[nodiscard]] juce::String toJsonString() const;
    [[nodiscard]] static bool fromVar(const juce::var& v, SyncMap& outMap, juce::String* outError = nullptr);
    [[nodiscard]] static bool fromJsonString(const juce::String& json, SyncMap& outMap, juce::String* outError = nullptr);

    // Export alphaTab FlatSyncPoint[] JSON array using alphaTab's exact property names
    // (including 'barOccurence' spelling as required by alphaTab 1.9.0 API).
    [[nodiscard]] juce::String toAlphaTabFlatSyncPointsJson() const;

private:
    struct Snapshot
    {
        std::vector<SyncPoint> points;
        double leadInOffsetMs = 0.0;
    };

    void pushUndoSnapshot();
    static bool validatePointList(const std::vector<SyncPoint>& pts, juce::String& outError);

    std::vector<SyncPoint> points;
    std::vector<Snapshot> undoStack;
    std::vector<Snapshot> redoStack;
};

} // namespace omnitube::omnitabs
