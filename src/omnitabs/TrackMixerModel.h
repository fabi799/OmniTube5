#pragma once

#include "core/AppPaths.h"

#include <juce_core/juce_core.h>
#include <vector>

namespace omnitube::omnitabs
{

struct TrackMixState
{
    juce::String stableTrackId;
    int trackIndex = 0;
    juce::String name;
    juce::String instrumentName;
    int gmProgram = 0;
    int primaryChannel = 0;
    int secondaryChannel = 1;
    bool isPercussion = false;

    bool muted = false;
    bool solo = false;
    double volume = 1.0; // alphaTab changeTrackVolume multiplier [0.0 .. 1.5]
    int programOverride = -1; // -1 = original score program
};

struct MixPresetActionResult
{
    bool applied = false;
    int affectedTrackCount = 0;
    juce::String summary;
};

class TrackMixerModel
{
public:
    static constexpr int kSchemaVersion = 1;
    static constexpr double kMinVolume = 0.0;
    static constexpr double kMaxVolume = 1.5;

    TrackMixerModel() = default;

    void setTracks(const std::vector<TrackMixState>& newTracks);
    [[nodiscard]] const std::vector<TrackMixState>& getTracks() const noexcept { return tracks; }
    [[nodiscard]] bool isEmpty() const noexcept { return tracks.empty(); }

    void setMasterSynthVolume(double vol) noexcept;
    [[nodiscard]] double getMasterSynthVolume() const noexcept { return masterSynthVolume; }

    void setTrackMute(int trackIndex, bool muted);
    void setTrackSolo(int trackIndex, bool solo);
    void setTrackVolume(int trackIndex, double volume);
    void setTrackProgramOverride(int trackIndex, int gmProgramOrMinusOne);

    [[nodiscard]] bool isAnySolo() const noexcept;
    // Matches alphaTab 1.9.0 TinySoundFont.ts L206-208 exact precedence:
    // muted if t.muted || (anySolo && !t.solo).
    [[nodiscard]] bool isTrackEffectivelyAudible(int trackIndex) const noexcept;

    void setScoreRevisionHash(const juce::String& sha256Hex) { scoreRevisionHash = sha256Hex.trim(); }
    [[nodiscard]] const juce::String& getScoreRevisionHash() const noexcept { return scoreRevisionHash; }
    [[nodiscard]] bool hadRevisionMismatchOnLastLoad() const noexcept { return lastLoadHadRevisionMismatch; }

    // Quick mix presets (strictly honest: never guesses when instrument/name is ambiguous)
    MixPresetActionResult restoreAll();
    MixPresetActionResult muteAll();
    MixPresetActionResult muteLeadGuitars();
    MixPresetActionResult soloAccompaniment();
    MixPresetActionResult playThisTrack(int trackIndex);
    MixPresetActionResult restorePrePlayMix();
    [[nodiscard]] bool isPlayThisTrackActive() const noexcept { return prePlayActive; }

    // JSON persistence per songId (matches by stableTrackId first, index fallback safely clamped)
    [[nodiscard]] juce::var toVar() const;
    [[nodiscard]] juce::String toAlphaTabBridgeJson() const;
    bool applySavedMixVar(const juce::var& savedVar);

    static bool saveForSong(const AppPaths& paths, const juce::String& songId, const TrackMixerModel& model);
    static bool loadAndApplyForSong(const AppPaths& paths,
                                    const juce::String& songId,
                                    TrackMixerModel& model,
                                    const juce::String& expectedRevisionHash = {});

    [[nodiscard]] static juce::String makeStableTrackId(int index, const juce::String& name);
    [[nodiscard]] static juce::String gmProgramLabel(int program, bool isPercussion);

private:
    static bool isLikelyLeadGuitar(const TrackMixState& t);
    static bool isLikelyAccompaniment(const TrackMixState& t);

    struct PrePlayTrackState
    {
        juce::String stableTrackId;
        bool muted = false;
        bool solo = false;
    };

    std::vector<TrackMixState> tracks;
    double masterSynthVolume = 0.85;
    juce::String scoreRevisionHash;
    bool lastLoadHadRevisionMismatch = false;
    bool prePlayActive = false;
    int prePlayTargetIndex = -1;
    std::vector<PrePlayTrackState> prePlaySnapshot;
};

} // namespace omnitube::omnitabs
