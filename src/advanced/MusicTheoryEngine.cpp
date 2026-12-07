#include "advanced/MusicTheoryEngine.h"
#include "core/RecoveryJournal.h"

#include <algorithm>
#include <set>

namespace omnitube::advanced
{
const std::vector<ScaleDefinition>& getScaleDefinitions()
{
    static const std::vector<ScaleDefinition> kScales {
        { "major",           juce::String::fromUTF8("Mayor (Jónico)"),          { 0, 2, 4, 5, 7, 9, 11 } },
        { "minor",           juce::String::fromUTF8("Menor Natural (Eólico)"),  { 0, 2, 3, 5, 7, 8, 10 } },
        { "pent_major",      juce::String::fromUTF8("Pentatónica Mayor"),       { 0, 2, 4, 7, 9 } },
        { "pent_minor",      juce::String::fromUTF8("Pentatónica Menor"),       { 0, 3, 5, 7, 10 } },
        { "blues",           "Blues",                                           { 0, 3, 5, 6, 7, 10 } },
        { "dorian",          juce::String::fromUTF8("Dórico"),                  { 0, 2, 3, 5, 7, 9, 10 } },
        { "phrygian",        "Frigio",                                          { 0, 1, 3, 5, 7, 8, 10 } },
        { "lydian",          "Lidio",                                           { 0, 2, 4, 6, 7, 9, 11 } },
        { "mixolydian",      "Mixolidio",                                       { 0, 2, 4, 5, 7, 9, 10 } },
        { "locrian",         "Locrio",                                          { 0, 1, 3, 5, 6, 8, 10 } },
        { "harmonic_minor",  juce::String::fromUTF8("Menor Armónica"),          { 0, 2, 3, 5, 7, 8, 11 } },
        { "melodic_minor",   juce::String::fromUTF8("Menor Melódica"),          { 0, 2, 3, 5, 7, 9, 11 } }
    };
    return kScales;
}

const std::vector<ChordDefinition>& getChordDefinitions()
{
    static const std::vector<ChordDefinition> kChords {
        { "maj",   juce::String::fromUTF8("Tríada Mayor"),      { 0, 4, 7 } },
        { "min",   juce::String::fromUTF8("Tríada Menor"),      { 0, 3, 7 } },
        { "dim",   "Disminuida",                                { 0, 3, 6 } },
        { "aug",   "Aumentada",                                 { 0, 4, 8 } },
        { "maj7",  "Mayor 7 (Maj7)",                            { 0, 4, 7, 11 } },
        { "min7",  "Menor 7 (m7)",                              { 0, 3, 7, 10 } },
        { "dom7",  "Dominante 7 (7)",                           { 0, 4, 7, 10 } },
        { "m7b5",  "Semidisminuido (m7b5)",                     { 0, 3, 6, 10 } },
        { "dim7",  "Disminuido 7 (dim7)",                       { 0, 3, 6, 9 } },
        { "sus4",  "Suspendido 4 (sus4)",                       { 0, 5, 7 } }
    };
    return kChords;
}

juce::String getPitchClassName(int pitchClass)
{
    static const char* kNames[12] = { "C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B" };
    return kNames[((pitchClass % 12) + 12) % 12];
}

juce::String getIntervalLabel(int semitonesFromRoot)
{
    static const char* kLabels[12] = { "R", "b2", "2", "b3", "3", "4", "b5", "5", "b6", "6", "b7", "7" };
    return kLabels[((semitonesFromRoot % 12) + 12) % 12];
}

std::vector<FretboardNote> computeFretboardGrid(const tuner::TuningPreset& tuning,
                                                int rootPitchClass,
                                                const std::vector<int>& intervals,
                                                int maxFrets,
                                                int cagedMinFret,
                                                int cagedMaxFret)
{
    const int rootPc = ((rootPitchClass % 12) + 12) % 12;
    const int fretsLimit = std::clamp(maxFrets, 12, 24);
    std::set<int> allowedIntervals;
    for (int iv : intervals)
        allowedIntervals.insert(((iv % 12) + 12) % 12);

    std::vector<FretboardNote> grid;
    grid.reserve(tuning.strings.size() * static_cast<size_t>(fretsLimit + 1));

    for (size_t s = 0; s < tuning.strings.size(); ++s)
    {
        const int openMidi = tuning.strings[s].midiNote;
        for (int fret = 0; fret <= fretsLimit; ++fret)
        {
            const int midi = openMidi + fret;
            const int pc = ((midi % 12) + 12) % 12;
            const int rel = ((pc - rootPc) + 12) % 12;

            FretboardNote n;
            n.stringIndex = static_cast<int>(s);
            n.fret = fret;
            n.midiNote = midi;
            n.noteName = getPitchClassName(pc);
            n.intervalName = getIntervalLabel(rel);
            n.isRoot = (rel == 0);
            const bool inFretWindow = (fret >= cagedMinFret && fret <= cagedMaxFret);
            n.isSelected = inFretWindow && (allowedIntervals.count(rel) > 0);
            grid.push_back(std::move(n));
        }
    }

    return grid;
}

std::vector<ChordVoicing> generateValidChordVoicings(const tuner::TuningPreset& tuning,
                                                     int rootPitchClass,
                                                     const ChordDefinition& chord)
{
    std::vector<ChordVoicing> results;
    const int numStrings = static_cast<int>(tuning.strings.size());
    if (numStrings < 3 || chord.intervals.empty())
        return results;

    const int rootPc = ((rootPitchClass % 12) + 12) % 12;
    std::set<int> chordPcs;
    for (int iv : chord.intervals)
        chordPcs.insert((rootPc + iv) % 12);

    // Search playable 4-fret windows across the neck (frets 0..12)
    for (int winStart = 0; winStart <= 12 && results.size() < 6; winStart += 3)
    {
        const int winEnd = winStart + 3;
        ChordVoicing v;
        v.name = getPitchClassName(rootPc) + " " + chord.name;
        v.frets.assign(static_cast<size_t>(numStrings), -1);

        std::set<int> coveredPcs;
        int minNonOpen = 99;
        int maxNonOpen = 0;
        int lowestMidi = 999;
        int lowestPc = -1;
        int soundedStrings = 0;

        for (int s = 0; s < numStrings; ++s)
        {
            const int openMidi = tuning.strings[static_cast<size_t>(s)].midiNote;
            int bestFret = -1;
            for (int f = winStart; f <= winEnd; ++f)
            {
                const int pc = ((openMidi + f) % 12 + 12) % 12;
                if (chordPcs.count(pc) > 0)
                {
                    if (bestFret < 0 || coveredPcs.count(pc) == 0)
                        bestFret = f;
                }
            }
            // Also allow open string in first position (winStart == 0)
            if (bestFret < 0 && winStart == 0)
            {
                const int pc0 = ((openMidi) % 12 + 12) % 12;
                if (chordPcs.count(pc0) > 0)
                    bestFret = 0;
            }

            if (bestFret >= 0)
            {
                v.frets[static_cast<size_t>(s)] = bestFret;
                const int midi = openMidi + bestFret;
                const int pc = ((midi % 12) + 12) % 12;
                coveredPcs.insert(pc);
                ++soundedStrings;
                if (bestFret > 0)
                {
                    minNonOpen = std::min(minNonOpen, bestFret);
                    maxNonOpen = std::max(maxNonOpen, bestFret);
                }
                if (midi < lowestMidi)
                {
                    lowestMidi = midi;
                    lowestPc = pc;
                }
            }
        }

        const int span = (maxNonOpen > 0 && minNonOpen < 99) ? (maxNonOpen - minNonOpen) : 0;
        const bool allTonesPresent = (coveredPcs.size() >= std::min<size_t>(3, chordPcs.size()));
        if (soundedStrings >= 3 && allTonesPresent && span <= 4)
        {
            v.minFret = (minNonOpen < 99) ? minNonOpen : 0;
            v.maxFret = maxNonOpen;
            v.playable = true;

            const int bassRel = ((lowestPc - rootPc) + 12) % 12;
            if (bassRel == 0)
                v.inversionLabel = "Estado fundamental";
            else if (bassRel == 3 || bassRel == 4)
                v.inversionLabel = "1a inversion (bajo en 3a)";
            else if (bassRel == 6 || bassRel == 7 || bassRel == 8)
                v.inversionLabel = "2a inversion (bajo en 5a)";
            else
                v.inversionLabel = "Inversion (bajo en " + getIntervalLabel(bassRel) + ")";

            results.push_back(std::move(v));
        }
    }

    return results;
}

TheoryFavoritesStore::TheoryFavoritesStore(const AppPaths& paths)
    : appPaths(paths)
{
}

juce::StringArray TheoryFavoritesStore::listFavorites() const
{
    juce::StringArray out;
    const auto file = appPaths.getPracticeDir().getChildFile("theory_favorites.json");
    if (!file.existsAsFile())
        return out;

    juce::var parsed;
    if (juce::JSON::parse(file.loadFileAsString(), parsed).failed() || !parsed.isObject())
        return out;

    if (auto* root = parsed.getDynamicObject())
    {
        const auto arr = root->getProperty("favorites");
        if (arr.isArray())
        {
            for (const auto& v : *arr.getArray())
                out.addIfNotAlreadyThere(v.toString());
        }
    }
    return out;
}

bool TheoryFavoritesStore::isFavorite(const juce::String& key) const
{
    return listFavorites().contains(key);
}

bool TheoryFavoritesStore::toggleFavorite(const juce::String& key) const
{
    if (!appPaths.ensureUserDirectoriesExist())
        return false;

    auto favs = listFavorites();
    if (favs.contains(key))
        favs.removeString(key);
    else
        favs.add(key);

    juce::Array<juce::var> arr;
    for (const auto& s : favs)
        arr.add(s);

    auto root = std::make_unique<juce::DynamicObject>();
    root->setProperty("schemaVersion", 1);
    root->setProperty("favorites", arr);
    return RecoveryJournal::writeAtomicTextFile(appPaths.getPracticeDir().getChildFile("theory_favorites.json"),
                                                juce::JSON::toString(juce::var(root.release()), false));
}
} // namespace omnitube::advanced
