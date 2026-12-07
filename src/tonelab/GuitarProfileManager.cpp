#include "tonelab/GuitarProfileManager.h"
#include "core/RecoveryJournal.h"

#include <algorithm>

namespace omnitube::tonelab
{
GuitarProfileManager::GuitarProfileManager(const AppPaths& paths)
    : appPaths(paths)
{
}

juce::File GuitarProfileManager::getProfilesFile() const
{
    return appPaths.getPracticeDir().getChildFile("guitars.json");
}

GuitarProfile GuitarProfileManager::createKnownInitialSquierProfile()
{
    // Strictly known information only; unknown specs left blank/0 (§17 L874-875)
    GuitarProfile p;
    p.profileId = "squier-affinity-strat-hss-default";
    p.brand = "Squier";
    p.model = "Affinity Stratocaster HSS";
    p.stringCount = 6;
    p.pickups = "HSS";
    p.tuning = "E Standard";
    return p;
}

std::vector<GuitarProfile> GuitarProfileManager::listProfiles() const
{
    const auto file = getProfilesFile();
    if (!file.existsAsFile())
    {
        std::vector<GuitarProfile> seeded { createKnownInitialSquierProfile() };
        (void) saveAll(seeded);
        return seeded;
    }

    std::vector<GuitarProfile> result;
    juce::var parsed;
    if (juce::JSON::parse(file.loadFileAsString(), parsed).failed() || !parsed.isObject())
        return { createKnownInitialSquierProfile() };

    auto* root = parsed.getDynamicObject();
    if (root == nullptr)
        return { createKnownInitialSquierProfile() };

    const auto arrVar = root->getProperty("guitars");
    if (!arrVar.isArray())
        return { createKnownInitialSquierProfile() };

    for (const auto& item : *arrVar.getArray())
    {
        auto* obj = item.getDynamicObject();
        if (obj == nullptr)
            continue;

        GuitarProfile p;
        p.profileId = obj->getProperty("profileId").toString();
        p.brand = obj->getProperty("brand").toString();
        p.model = obj->getProperty("model").toString();
        p.year = obj->getProperty("year").toString();
        p.photoPath = obj->getProperty("photoPath").toString();
        p.serialNumber = obj->getProperty("serialNumber").toString();
        p.stringCount = std::max(1, static_cast<int>(obj->getProperty("stringCount")));
        p.frets = obj->getProperty("frets").toString();
        p.scaleLengthInches = static_cast<double>(obj->getProperty("scaleLengthInches"));
        p.pickups = obj->getProperty("pickups").toString();
        p.bridge = obj->getProperty("bridge").toString();
        p.stringGauge = obj->getProperty("stringGauge").toString();
        p.tuning = obj->getProperty("tuning").toString();
        p.modifications = obj->getProperty("modifications").toString();
        p.notes = obj->getProperty("notes").toString();
        p.actionLowEMm = static_cast<double>(obj->getProperty("actionLowEMm"));
        p.actionHighEMm = static_cast<double>(obj->getProperty("actionHighEMm"));
        p.neckReliefMm = static_cast<double>(obj->getProperty("neckReliefMm"));
        p.pickupNeckMm = static_cast<double>(obj->getProperty("pickupNeckMm"));
        p.pickupBridgeMm = static_cast<double>(obj->getProperty("pickupBridgeMm"));

        const auto histVar = obj->getProperty("maintenanceHistory");
        if (histVar.isArray())
        {
            for (const auto& hv : *histVar.getArray())
            {
                if (auto* ho = hv.getDynamicObject())
                {
                    MaintenanceLogEntry e;
                    e.entryId = ho->getProperty("entryId").toString();
                    e.dateIso = ho->getProperty("dateIso").toString();
                    e.category = ho->getProperty("category").toString();
                    e.description = ho->getProperty("description").toString();
                    e.isManualMeasurement = ho->hasProperty("isManualMeasurement")
                                                ? static_cast<bool>(ho->getProperty("isManualMeasurement"))
                                                : true;
                    e.actionLowEMm = static_cast<double>(ho->getProperty("actionLowEMm"));
                    e.actionHighEMm = static_cast<double>(ho->getProperty("actionHighEMm"));
                    e.neckReliefMm = static_cast<double>(ho->getProperty("neckReliefMm"));
                    e.pickupNeckMm = static_cast<double>(ho->getProperty("pickupNeckMm"));
                    e.pickupBridgeMm = static_cast<double>(ho->getProperty("pickupBridgeMm"));

                    const auto intVar = ho->getProperty("intonationResults");
                    if (intVar.isArray())
                    {
                        for (const auto& iv : *intVar.getArray())
                        {
                            if (auto* io = iv.getDynamicObject())
                            {
                                IntonationMeasurement im;
                                im.stringName = io->getProperty("stringName").toString();
                                im.openHz = static_cast<double>(io->getProperty("openHz"));
                                im.harmonic12Hz = static_cast<double>(io->getProperty("harmonic12Hz"));
                                im.fretted12Hz = static_cast<double>(io->getProperty("fretted12Hz"));
                                im.deviationCents = static_cast<double>(io->getProperty("deviationCents"));
                                im.directionCode = io->getProperty("directionCode").toString();
                                im.recommendation = io->getProperty("recommendation").toString();
                                e.intonationResults.push_back(std::move(im));
                            }
                        }
                    }

                    p.maintenanceHistory.push_back(std::move(e));
                }
            }
        }

        if (p.profileId.isNotEmpty())
            result.push_back(std::move(p));
    }

    if (result.empty())
        result.push_back(createKnownInitialSquierProfile());

    return result;
}

bool GuitarProfileManager::upsertProfile(const GuitarProfile& profile) const
{
    auto profiles = listProfiles();
    GuitarProfile copy = profile;
    if (copy.profileId.isEmpty())
        copy.profileId = juce::Uuid().toString();

    bool replaced = false;
    for (auto& existing : profiles)
    {
        if (existing.profileId == copy.profileId)
        {
            existing = copy;
            replaced = true;
            break;
        }
    }
    if (!replaced)
        profiles.push_back(copy);

    return saveAll(profiles);
}

bool GuitarProfileManager::removeProfile(const juce::String& profileId) const
{
    auto profiles = listProfiles();
    profiles.erase(std::remove_if(profiles.begin(), profiles.end(),
                                  [&](const GuitarProfile& p) { return p.profileId == profileId; }),
                   profiles.end());
    return saveAll(profiles);
}

bool GuitarProfileManager::addMaintenanceEntry(const juce::String& profileId,
                                               const MaintenanceLogEntry& entry) const
{
    auto profiles = listProfiles();
    MaintenanceLogEntry copy = entry;
    if (copy.entryId.isEmpty())
        copy.entryId = juce::Uuid().toString();
    if (copy.dateIso.isEmpty())
        copy.dateIso = juce::Time::getCurrentTime().formatted("%Y-%m-%d %H:%M");

    for (auto& p : profiles)
    {
        if (p.profileId == profileId)
        {
            p.maintenanceHistory.insert(p.maintenanceHistory.begin(), copy);
            return saveAll(profiles);
        }
    }

    return false;
}

bool GuitarProfileManager::saveAll(const std::vector<GuitarProfile>& profiles) const
{
    if (!appPaths.ensureUserDirectoriesExist())
        return false;

    juce::Array<juce::var> arr;
    for (const auto& p : profiles)
    {
        auto obj = std::make_unique<juce::DynamicObject>();
        obj->setProperty("profileId", p.profileId);
        obj->setProperty("brand", p.brand);
        obj->setProperty("model", p.model);
        obj->setProperty("year", p.year);
        obj->setProperty("photoPath", p.photoPath);
        obj->setProperty("serialNumber", p.serialNumber);
        obj->setProperty("stringCount", p.stringCount);
        obj->setProperty("frets", p.frets);
        obj->setProperty("scaleLengthInches", p.scaleLengthInches);
        obj->setProperty("pickups", p.pickups);
        obj->setProperty("bridge", p.bridge);
        obj->setProperty("stringGauge", p.stringGauge);
        obj->setProperty("tuning", p.tuning);
        obj->setProperty("modifications", p.modifications);
        obj->setProperty("notes", p.notes);
        obj->setProperty("actionLowEMm", p.actionLowEMm);
        obj->setProperty("actionHighEMm", p.actionHighEMm);
        obj->setProperty("neckReliefMm", p.neckReliefMm);
        obj->setProperty("pickupNeckMm", p.pickupNeckMm);
        obj->setProperty("pickupBridgeMm", p.pickupBridgeMm);

        juce::Array<juce::var> histArr;
        for (const auto& h : p.maintenanceHistory)
        {
            auto ho = std::make_unique<juce::DynamicObject>();
            ho->setProperty("entryId", h.entryId);
            ho->setProperty("dateIso", h.dateIso);
            ho->setProperty("category", h.category);
            ho->setProperty("description", h.description);
            ho->setProperty("isManualMeasurement", h.isManualMeasurement);
            ho->setProperty("actionLowEMm", h.actionLowEMm);
            ho->setProperty("actionHighEMm", h.actionHighEMm);
            ho->setProperty("neckReliefMm", h.neckReliefMm);
            ho->setProperty("pickupNeckMm", h.pickupNeckMm);
            ho->setProperty("pickupBridgeMm", h.pickupBridgeMm);

            juce::Array<juce::var> intArr;
            for (const auto& im : h.intonationResults)
            {
                auto io = std::make_unique<juce::DynamicObject>();
                io->setProperty("stringName", im.stringName);
                io->setProperty("openHz", im.openHz);
                io->setProperty("harmonic12Hz", im.harmonic12Hz);
                io->setProperty("fretted12Hz", im.fretted12Hz);
                io->setProperty("deviationCents", im.deviationCents);
                io->setProperty("directionCode", im.directionCode);
                io->setProperty("recommendation", im.recommendation);
                intArr.add(juce::var(io.release()));
            }
            ho->setProperty("intonationResults", intArr);
            histArr.add(juce::var(ho.release()));
        }
        obj->setProperty("maintenanceHistory", histArr);
        arr.add(juce::var(obj.release()));
    }

    auto root = std::make_unique<juce::DynamicObject>();
    root->setProperty("schemaVersion", 1);
    root->setProperty("guitars", arr);
    return RecoveryJournal::writeAtomicTextFile(getProfilesFile(), juce::JSON::toString(juce::var(root.release()), false));
}
} // namespace omnitube::tonelab
