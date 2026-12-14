#include "core/AppSettings.h"
#include "core/RecoveryJournal.h"

namespace omnitube
{
namespace
{
juce::String normalizeUpdateChannel(const juce::String& raw)
{
    const auto lower = raw.trim().toLowerCase();
    if (lower == "beta" || lower == "development" || lower == "stable")
        return lower;
    return "stable";
}
} // namespace

AppSettings::AppSettings(const AppPaths& paths)
    : appPaths(paths)
{
}

juce::File AppSettings::getSettingsFile() const
{
    return appPaths.getConfigDir().getChildFile("settings.json");
}

AppSettingsData AppSettings::load() const
{
    AppSettingsData data;
    const auto file = getSettingsFile();
    if (!file.existsAsFile())
        return data;

    const auto rawText = file.loadFileAsString();
    juce::var parsed;
    if (juce::JSON::parse(rawText, parsed).failed() || !parsed.isObject())
        return data;

    auto* obj = parsed.getDynamicObject();
    if (obj == nullptr)
        return data;

    const int schema = static_cast<int>(obj->getProperty("schemaVersion"));
    if (schema != 1 && schema != 2)
        return data;

    // One-time pre-migration backup when upgrading schema v1 -> v2 (§27.9, §27.10)
    if (schema == 1)
    {
        const auto backupFile = appPaths.getConfigDir().getChildFile("settings.schema1.bak.json");
        if (!backupFile.existsAsFile())
            (void) RecoveryJournal::writeAtomicTextFile(backupFile, rawText);
    }

    data.schemaVersion = 2;
    data.customStandaloneDir = obj->getProperty("customStandaloneDir").toString();
    data.customVst3Dir = obj->getProperty("customVst3Dir").toString();
    data.customPresetsDir = obj->getProperty("customPresetsDir").toString();
    data.lastUsedSceneId = obj->getProperty("lastUsedSceneId").toString();
    data.autoLoadLastSceneOnStartup = static_cast<bool>(obj->getProperty("autoLoadLastSceneOnStartup"));
    if (obj->hasProperty("guitarInputChannelIndex"))
        data.guitarInputChannelIndex = std::max(0, static_cast<int>(obj->getProperty("guitarInputChannelIndex")));

    const auto guitar = obj->getProperty("defaultGuitarName").toString();
    if (guitar.isNotEmpty())
        data.defaultGuitarName = guitar;

    if (schema == 2)
    {
        if (obj->hasProperty("lowPowerVisualMode"))
            data.lowPowerVisualMode = static_cast<bool>(obj->getProperty("lowPowerVisualMode"));
        if (obj->hasProperty("compactMode"))
            data.compactMode = static_cast<bool>(obj->getProperty("compactMode"));
        if (obj->hasProperty("updateChannel"))
            data.updateChannel = normalizeUpdateChannel(obj->getProperty("updateChannel").toString());
        if (obj->hasProperty("checkUpdatesOnStartup"))
            data.checkUpdatesOnStartup = static_cast<bool>(obj->getProperty("checkUpdatesOnStartup"));
        if (obj->hasProperty("installUpdatesOnExit"))
            data.installUpdatesOnExit = static_cast<bool>(obj->getProperty("installUpdatesOnExit"));
        if (obj->hasProperty("customUpdateManifestUrl"))
            data.customUpdateManifestUrl = obj->getProperty("customUpdateManifestUrl").toString().trim();

        if (obj->hasProperty("lastActiveModule"))
            data.lastActiveModule = std::clamp(static_cast<int>(obj->getProperty("lastActiveModule")), 0, 8);
        if (obj->hasProperty("windowWidth"))
            data.windowWidth = std::clamp(static_cast<int>(obj->getProperty("windowWidth")), 1024, 3840);
        if (obj->hasProperty("windowHeight"))
            data.windowHeight = std::clamp(static_cast<int>(obj->getProperty("windowHeight")), 660, 2160);
        if (obj->hasProperty("windowX"))
            data.windowX = static_cast<int>(obj->getProperty("windowX"));
        if (obj->hasProperty("windowY"))
            data.windowY = static_cast<int>(obj->getProperty("windowY"));
        if (obj->hasProperty("inspectorVisible"))
            data.inspectorVisible = static_cast<bool>(obj->getProperty("inspectorVisible"));
        if (obj->hasProperty("sidebarCollapsed"))
            data.sidebarCollapsed = static_cast<bool>(obj->getProperty("sidebarCollapsed"));
        if (obj->hasProperty("customAiStorageDir"))
            data.customAiStorageDir = obj->getProperty("customAiStorageDir").toString().trim();
        if (obj->hasProperty("aiDevicePreference"))
            data.aiDevicePreference = std::clamp(static_cast<int>(obj->getProperty("aiDevicePreference")), 0, 2);
        if (obj->hasProperty("aiMaxCpuThreads"))
            data.aiMaxCpuThreads = std::clamp(static_cast<int>(obj->getProperty("aiMaxCpuThreads")), 1, 16);
        if (obj->hasProperty("aiCacheQuotaMb"))
            data.aiCacheQuotaMb = std::clamp(static_cast<int>(obj->getProperty("aiCacheQuotaMb")), 256, 65536);
    }

    return data;
}

bool AppSettings::save(const AppSettingsData& data) const
{
    if (!appPaths.ensureUserDirectoriesExist())
        return false;

    auto obj = std::make_unique<juce::DynamicObject>();
    obj->setProperty("schemaVersion", 2);
    obj->setProperty("customStandaloneDir", data.customStandaloneDir);
    obj->setProperty("customVst3Dir", data.customVst3Dir);
    obj->setProperty("customPresetsDir", data.customPresetsDir);
    obj->setProperty("lastUsedSceneId", data.lastUsedSceneId);
    obj->setProperty("autoLoadLastSceneOnStartup", data.autoLoadLastSceneOnStartup);
    obj->setProperty("guitarInputChannelIndex", std::max(0, data.guitarInputChannelIndex));
    obj->setProperty("defaultGuitarName", data.defaultGuitarName);
    obj->setProperty("lowPowerVisualMode", data.lowPowerVisualMode);
    obj->setProperty("compactMode", data.compactMode);
    obj->setProperty("updateChannel", normalizeUpdateChannel(data.updateChannel));
    obj->setProperty("checkUpdatesOnStartup", data.checkUpdatesOnStartup);
    obj->setProperty("installUpdatesOnExit", data.installUpdatesOnExit);
    obj->setProperty("customUpdateManifestUrl", data.customUpdateManifestUrl.trim());
    obj->setProperty("lastActiveModule", std::clamp(data.lastActiveModule, 0, 7));
    obj->setProperty("windowWidth", std::clamp(data.windowWidth, 1024, 3840));
    obj->setProperty("windowHeight", std::clamp(data.windowHeight, 660, 2160));
    obj->setProperty("windowX", data.windowX);
    obj->setProperty("windowY", data.windowY);
    obj->setProperty("inspectorVisible", data.inspectorVisible);
    obj->setProperty("sidebarCollapsed", data.sidebarCollapsed);
    obj->setProperty("customAiStorageDir", data.customAiStorageDir.trim());
    obj->setProperty("aiDevicePreference", std::clamp(data.aiDevicePreference, 0, 2));
    obj->setProperty("aiMaxCpuThreads", std::clamp(data.aiMaxCpuThreads, 1, 16));
    obj->setProperty("aiCacheQuotaMb", std::clamp(data.aiCacheQuotaMb, 256, 65536));

    return RecoveryJournal::writeAtomicTextFile(getSettingsFile(), juce::JSON::toString(juce::var(obj.release()), false));
}
} // namespace omnitube
