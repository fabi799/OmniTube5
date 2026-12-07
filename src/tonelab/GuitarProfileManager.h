#pragma once

#include "core/AppPaths.h"
#include "tonelab/IntonationAndTension.h"

#include <juce_core/juce_core.h>

#include <vector>

namespace omnitube::tonelab
{
struct MaintenanceLogEntry
{
    juce::String entryId;
    juce::String dateIso;
    juce::String category; // "Cambio de cuerdas", "Quintaje", "Ajuste", "Electrónica", "Otro"
    juce::String description;
    bool isManualMeasurement = true; // Never confuse manual setup measurements with audio-derived metrics (§11 L659)
    double actionLowEMm = 0.0;
    double actionHighEMm = 0.0;
    double neckReliefMm = 0.0;
    double pickupNeckMm = 0.0;
    double pickupBridgeMm = 0.0;
    std::vector<IntonationMeasurement> intonationResults;
};

struct GuitarProfile
{
    juce::String profileId;
    juce::String brand;
    juce::String model;
    juce::String year;         // Left blank when unknown — never fabricated (§17 L875)
    juce::String photoPath;
    juce::String serialNumber; // Optional, left blank when unknown
    int stringCount = 6;
    juce::String frets;
    double scaleLengthInches = 0.0; // 0.0 when unspecified
    juce::String pickups;
    juce::String bridge;
    juce::String stringGauge;
    juce::String tuning { "E Standard" };
    juce::String modifications;
    juce::String notes;

    // Manual physical setup measurements (mm, 0.0 = not measured)
    double actionLowEMm = 0.0;
    double actionHighEMm = 0.0;
    double neckReliefMm = 0.0;
    double pickupNeckMm = 0.0;
    double pickupBridgeMm = 0.0;

    std::vector<MaintenanceLogEntry> maintenanceHistory;
};

// Manages independent guitar profiles and maintenance history in %LOCALAPPDATA%\OmniTube5\practice\guitars.json (§17).
// Seeds an honest initial profile for "Squier Affinity Stratocaster HSS" using ONLY known facts (§17 L874-875).
class GuitarProfileManager
{
public:
    explicit GuitarProfileManager(const AppPaths& paths);

    [[nodiscard]] std::vector<GuitarProfile> listProfiles() const;
    [[nodiscard]] bool upsertProfile(const GuitarProfile& profile) const;
    [[nodiscard]] bool removeProfile(const juce::String& profileId) const;
    [[nodiscard]] bool addMaintenanceEntry(const juce::String& profileId,
                                           const MaintenanceLogEntry& entry) const;
    [[nodiscard]] juce::File getProfilesFile() const;

    [[nodiscard]] static GuitarProfile createKnownInitialSquierProfile();

private:
    [[nodiscard]] bool saveAll(const std::vector<GuitarProfile>& profiles) const;

    AppPaths appPaths;
};
} // namespace omnitube::tonelab
