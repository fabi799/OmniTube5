#include "core/AppSettings.h"
#include "core/RecoveryJournal.h"

namespace omnitube
{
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

    juce::var parsed;
    if (juce::JSON::parse(file.loadFileAsString(), parsed).failed() || !parsed.isObject())
        return data;

    auto* obj = parsed.getDynamicObject();
    if (obj == nullptr)
        return data;

    const int schema = static_cast<int>(obj->getProperty("schemaVersion"));
    if (schema != 1)
        return data;

    data.schemaVersion = schema;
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

    return data;
}

bool AppSettings::save(const AppSettingsData& data) const
{
    if (!appPaths.ensureUserDirectoriesExist())
        return false;

    auto obj = std::make_unique<juce::DynamicObject>();
    obj->setProperty("schemaVersion", 1);
    obj->setProperty("customStandaloneDir", data.customStandaloneDir);
    obj->setProperty("customVst3Dir", data.customVst3Dir);
    obj->setProperty("customPresetsDir", data.customPresetsDir);
    obj->setProperty("lastUsedSceneId", data.lastUsedSceneId);
    obj->setProperty("autoLoadLastSceneOnStartup", data.autoLoadLastSceneOnStartup);
    obj->setProperty("guitarInputChannelIndex", std::max(0, data.guitarInputChannelIndex));
    obj->setProperty("defaultGuitarName", data.defaultGuitarName);

    return RecoveryJournal::writeAtomicTextFile(getSettingsFile(), juce::JSON::toString(juce::var(obj.release()), false));
}
} // namespace omnitube
