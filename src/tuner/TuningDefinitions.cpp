#include "tuner/TuningDefinitions.h"
#include "core/AudioMath.h"

#include <cmath>

namespace omnitube::tuner
{
const std::vector<TuningPreset>& getBuiltInTunings()
{
    static const std::vector<TuningPreset> kTunings {
        // All 14 required tunings from PROJECT_SPEC.md §10.4
        { "e_standard", "E Standard", "Guitarra 6c", {
            { "E2", 40, 0.0 }, { "A2", 45, 0.0 }, { "D3", 50, 0.0 },
            { "G3", 55, 0.0 }, { "B3", 59, 0.0 }, { "E4", 64, 0.0 }
        } },
        { "eb_standard", "Eb Standard", "Guitarra 6c", {
            { "Eb2", 39, 0.0 }, { "Ab2", 44, 0.0 }, { "Db3", 49, 0.0 },
            { "Gb3", 54, 0.0 }, { "Bb3", 58, 0.0 }, { "Eb4", 63, 0.0 }
        } },
        { "d_standard", "D Standard", "Guitarra 6c", {
            { "D2", 38, 0.0 }, { "G2", 43, 0.0 }, { "C3", 48, 0.0 },
            { "F3", 53, 0.0 }, { "A3", 57, 0.0 }, { "D4", 62, 0.0 }
        } },
        { "c_standard", "C Standard", "Guitarra 6c", {
            { "C2", 36, 0.0 }, { "F2", 41, 0.0 }, { "Bb2", 46, 0.0 },
            { "Eb3", 51, 0.0 }, { "G3", 55, 0.0 }, { "C4", 60, 0.0 }
        } },
        { "drop_d", "Drop D", "Guitarra 6c", {
            { "D2", 38, 0.0 }, { "A2", 45, 0.0 }, { "D3", 50, 0.0 },
            { "G3", 55, 0.0 }, { "B3", 59, 0.0 }, { "E4", 64, 0.0 }
        } },
        { "drop_csharp", "Drop C#", "Guitarra 6c", {
            { "C#2", 37, 0.0 }, { "G#2", 44, 0.0 }, { "C#3", 49, 0.0 },
            { "F#3", 54, 0.0 }, { "A#3", 58, 0.0 }, { "D#4", 63, 0.0 }
        } },
        { "drop_c", "Drop C", "Guitarra 6c", {
            { "C2", 36, 0.0 }, { "G2", 43, 0.0 }, { "C3", 48, 0.0 },
            { "F3", 53, 0.0 }, { "A3", 57, 0.0 }, { "D4", 62, 0.0 }
        } },
        { "drop_b", "Drop B", "Guitarra 6c", {
            { "B1", 35, 0.0 }, { "F#2", 42, 0.0 }, { "B2", 47, 0.0 },
            { "E3", 52, 0.0 }, { "G#3", 56, 0.0 }, { "C#4", 61, 0.0 }
        } },
        { "drop_a", "Drop A", "Guitarra 6c", {
            { "A1", 33, 0.0 }, { "E2", 40, 0.0 }, { "A2", 45, 0.0 },
            { "D3", 50, 0.0 }, { "F#3", 54, 0.0 }, { "B3", 59, 0.0 }
        } },
        { "open_d", "Open D", "Guitarra 6c", {
            { "D2", 38, 0.0 }, { "A2", 45, 0.0 }, { "D3", 50, 0.0 },
            { "F#3", 54, 0.0 }, { "A3", 57, 0.0 }, { "D4", 62, 0.0 }
        } },
        { "open_g", "Open G", "Guitarra 6c", {
            { "D2", 38, 0.0 }, { "G2", 43, 0.0 }, { "D3", 50, 0.0 },
            { "G3", 55, 0.0 }, { "B3", 59, 0.0 }, { "D4", 62, 0.0 }
        } },
        { "open_e", "Open E", "Guitarra 6c", {
            { "E2", 40, 0.0 }, { "B2", 47, 0.0 }, { "E3", 52, 0.0 },
            { "G#3", 56, 0.0 }, { "B3", 59, 0.0 }, { "E4", 64, 0.0 }
        } },
        { "open_a", "Open A", "Guitarra 6c", {
            { "E2", 40, 0.0 }, { "A2", 45, 0.0 }, { "E3", 52, 0.0 },
            { "A3", 57, 0.0 }, { "C#4", 61, 0.0 }, { "E4", 64, 0.0 }
        } },
        { "dadgad", "DADGAD", "Guitarra 6c", {
            { "D2", 38, 0.0 }, { "A2", 45, 0.0 }, { "D3", 50, 0.0 },
            { "G3", 55, 0.0 }, { "A3", 57, 0.0 }, { "D4", 62, 0.0 }
        } },
        // Extended range & bass (§10: 6, 7, 8 strings + bass)
        { "7_b_standard", "7-String B Standard", "Guitarra 7c", {
            { "B1", 35, 0.0 }, { "E2", 40, 0.0 }, { "A2", 45, 0.0 }, { "D3", 50, 0.0 },
            { "G3", 55, 0.0 }, { "B3", 59, 0.0 }, { "E4", 64, 0.0 }
        } },
        { "8_fsharp_standard", "8-String F# Standard", "Guitarra 8c", {
            { "F#1", 30, 0.0 }, { "B1", 35, 0.0 }, { "E2", 40, 0.0 }, { "A2", 45, 0.0 },
            { "D3", 50, 0.0 }, { "G3", 55, 0.0 }, { "B3", 59, 0.0 }, { "E4", 64, 0.0 }
        } },
        { "bass_4_standard", "Bass 4-String E Standard", "Bajo 4c", {
            { "E1", 28, 0.0 }, { "A1", 33, 0.0 }, { "D2", 38, 0.0 }, { "G2", 43, 0.0 }
        } },
        { "bass_5_standard", "Bass 5-String B Standard", "Bajo 5c", {
            { "B0", 23, 0.0 }, { "E1", 28, 0.0 }, { "A1", 33, 0.0 }, { "D2", 38, 0.0 }, { "G2", 43, 0.0 }
        } }
    };

    return kTunings;
}

TuningPreset findTuningByNameOrDefault(const juce::String& name)
{
    const auto& all = getBuiltInTunings();
    for (const auto& t : all)
    {
        if (t.name.equalsIgnoreCase(name) || t.id.equalsIgnoreCase(name))
            return t;
    }
    return all.front();
}

double computeStringTargetHz(const StringTarget& target, double a4Hz) noexcept
{
    const double baseHz = math::midiNoteToFrequency(target.midiNote, a4Hz);
    if (baseHz <= 0.0)
        return 0.0;
    if (target.offsetCents == 0.0)
        return baseHz;
    return baseHz * std::pow(2.0, target.offsetCents / 1200.0);
}
} // namespace omnitube::tuner
