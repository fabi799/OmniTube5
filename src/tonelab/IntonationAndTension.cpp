#include "tonelab/IntonationAndTension.h"
#include "core/AudioMath.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <iomanip>
#include <sstream>

namespace omnitube::tonelab
{
namespace
{
constexpr double kPi = 3.14159265358979323846;
constexpr double kGravity = 9.80665;
constexpr double kKgToLbs = 2.20462262185;
constexpr double kPlainSteelDensityKgM3 = 7850.0;
constexpr double kWoundPackingFactor = 0.82; // Standard nickel-wound core+wrap effective density factor

juce::String formatCentsSigned(double cents)
{
    std::ostringstream oss;
    oss << (cents >= 0.0 ? "+" : "") << std::fixed << std::setprecision(1) << cents << " ct";
    return juce::String(oss.str());
}
} // namespace

IntonationMeasurement evaluateIntonation(const juce::String& stringName,
                                         double openHz,
                                         double harmonic12Hz,
                                         double fretted12Hz,
                                         double toleranceCents)
{
    IntonationMeasurement m;
    m.stringName = stringName;
    m.openHz = openHz;
    m.harmonic12Hz = harmonic12Hz;
    m.fretted12Hz = fretted12Hz;

    if (harmonic12Hz <= 10.0 || fretted12Hz <= 10.0)
    {
        m.directionCode = "invalid";
        m.recommendation = juce::String::fromUTF8(
            "Captura primero el armónico del traste 12 y la nota pulsada en el traste 12.");
        return m;
    }

    m.deviationCents = math::frequencyToCents(fretted12Hz, harmonic12Hz);
    const double tol = std::clamp(toleranceCents, 0.5, 5.0);

    if (std::abs(m.deviationCents) <= tol)
    {
        m.directionCode = "ok";
        m.recommendation = juce::String::fromUTF8("Quintaje correcto (")
                         + formatCentsSigned(m.deviationCents)
                         + juce::String::fromUTF8(", dentro de ±")
                         + juce::String(tol, 1) + " ct).";
    }
    else if (m.deviationCents > tol)
    {
        m.directionCode = "lengthen";
        m.recommendation = juce::String::fromUTF8("Nota pulsada aguda (")
                         + formatCentsSigned(m.deviationCents)
                         + juce::String::fromUTF8("): aleja la selleta del mástil para aumentar la longitud vibrante, "
                                                  "vuelve a afinar al aire y repite (ajusta gradualmente sin forzar).");
    }
    else
    {
        m.directionCode = "shorten";
        m.recommendation = juce::String::fromUTF8("Nota pulsada grave (")
                         + formatCentsSigned(m.deviationCents)
                         + juce::String::fromUTF8("): acerca la selleta al mástil para reducir la longitud vibrante, "
                                                  "vuelve a afinar al aire y repite (ajusta gradualmente sin forzar).");
    }

    return m;
}

double computeStringTensionKg(double gaugeInches,
                              bool wound,
                              double scaleLengthInches,
                              double frequencyHz) noexcept
{
    if (gaugeInches <= 0.0 || scaleLengthInches <= 0.0 || frequencyHz <= 0.0)
        return 0.0;

    const double diameterMeters = gaugeInches * 0.0254;
    const double radiusMeters = diameterMeters * 0.5;
    const double areaM2 = kPi * radiusMeters * radiusMeters;
    const double effectiveDensity = kPlainSteelDensityKgM3 * (wound ? kWoundPackingFactor : 1.0);
    const double linearMassKgPerM = areaM2 * effectiveDensity;

    const double scaleMeters = scaleLengthInches * 0.0254;
    const double waveSpeed = 2.0 * scaleMeters * frequencyHz;
    const double tensionNewtons = linearMassKgPerM * waveSpeed * waveSpeed;
    return tensionNewtons / kGravity;
}

SetTensionResult computeStandardSetTension(const juce::String& gaugeSetId,
                                           double scaleLengthInches,
                                           const tuner::TuningPreset& tuning,
                                           double a4Hz)
{
    SetTensionResult res;
    res.scaleLengthInches = std::clamp(scaleLengthInches, 20.0, 36.0);

    // Low-to-high 6-string gauges (inches) and wound flags
    std::array<double, 6> gauges { 0.042, 0.032, 0.024, 0.016, 0.011, 0.009 };
    std::array<bool, 6> wound { true, true, true, false, false, false };

    if (gaugeSetId == "10-46")
    {
        gauges = { 0.046, 0.036, 0.026, 0.017, 0.013, 0.010 };
    }
    else if (gaugeSetId == "11-49")
    {
        gauges = { 0.049, 0.038, 0.028, 0.018, 0.014, 0.011 };
    }

    const size_t count = std::min<size_t>(6, tuning.strings.size());
    for (size_t i = 0; i < count; ++i)
    {
        const auto& st = tuning.strings[i];
        const double freqHz = tuner::computeStringTargetHz(st, a4Hz);
        const double kg = computeStringTensionKg(gauges[i], wound[i], res.scaleLengthInches, freqHz);
        const double lbs = kg * kKgToLbs;

        StringTensionEntry e;
        e.stringName = st.label;
        e.gaugeInches = gauges[i];
        e.wound = wound[i];
        e.frequencyHz = freqHz;
        e.tensionKg = kg;
        e.tensionLbs = lbs;
        res.strings.push_back(e);

        res.totalTensionKg += kg;
        res.totalTensionLbs += lbs;
    }

    return res;
}
} // namespace omnitube::tonelab
