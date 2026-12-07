#pragma once

#include "core/AppPaths.h"
#include "tuner/TuningDefinitions.h"

#include <juce_core/juce_core.h>

#include <vector>

namespace omnitube::advanced
{
struct ScaleDefinition
{
    juce::String id;
    juce::String name;
    std::vector<int> intervals; // semitones from root (0..11)
};

struct ChordDefinition
{
    juce::String id;
    juce::String name;
    std::vector<int> intervals; // semitones from root (0..11)
};

struct FretboardNote
{
    int stringIndex = 0; // 0 = lowest string in TuningPreset
    int fret = 0;
    int midiNote = 40;
    juce::String noteName;
    juce::String intervalName;
    bool isRoot = false;
    bool isSelected = false;
};

struct ChordVoicing
{
    juce::String name;
    juce::String inversionLabel;
    std::vector<int> frets; // -1 = muted string, 0 = open, 1..24 = fretted
    int minFret = 0;
    int maxFret = 0;
    bool playable = false;
};

// Real music-theory computation engine (PROJECT_SPEC.md §16):
// Never relies on static images; adapts dynamically to any TuningPreset and string count.
[[nodiscard]] const std::vector<ScaleDefinition>& getScaleDefinitions();
[[nodiscard]] const std::vector<ChordDefinition>& getChordDefinitions();
[[nodiscard]] juce::String getPitchClassName(int pitchClass);
[[nodiscard]] juce::String getIntervalLabel(int semitonesFromRoot);

[[nodiscard]] std::vector<FretboardNote> computeFretboardGrid(const tuner::TuningPreset& tuning,
                                                              int rootPitchClass,
                                                              const std::vector<int>& intervals,
                                                              int maxFrets = 24,
                                                              int cagedMinFret = 0,
                                                              int cagedMaxFret = 24);

[[nodiscard]] std::vector<ChordVoicing> generateValidChordVoicings(const tuner::TuningPreset& tuning,
                                                                   int rootPitchClass,
                                                                   const ChordDefinition& chord);

// Atomic JSON store for favorite scales/chords (§16)
class TheoryFavoritesStore
{
public:
    explicit TheoryFavoritesStore(const AppPaths& paths);

    [[nodiscard]] juce::StringArray listFavorites() const;
    [[nodiscard]] bool toggleFavorite(const juce::String& key) const;
    [[nodiscard]] bool isFavorite(const juce::String& key) const;

private:
    AppPaths appPaths;
};
} // namespace omnitube::advanced
