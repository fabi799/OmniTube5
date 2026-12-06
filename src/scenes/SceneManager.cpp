#include "scenes/SceneManager.h"
#include "core/RecoveryJournal.h"

#include <algorithm>

namespace omnitube
{
namespace
{
juce::String nowIsoUtc()
{
    return juce::Time::getCurrentTime().toISO8601(true);
}

bool isSafeSceneId(const juce::String& id)
{
    if (id.isEmpty() || id.length() > 96)
        return false;
    return id.containsOnly("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_");
}
} // namespace

SceneManager::SceneManager(const AppPaths& paths)
    : appPaths(paths)
{
}

juce::StringArray SceneManager::getStandardCategories()
{
    return {
        "Clean",
        "Blues",
        "Crunch",
        "Rock",
        "Metal",
        "Lead",
        "Ambient",
        "Personalizados"
    };
}

juce::String SceneManager::generateSceneId()
{
    const auto stamp = juce::Time::getCurrentTime().formatted("%Y%m%d_%H%M%S");
    const auto rnd = juce::String::toHexString(
        static_cast<juce::uint32>(juce::Random::getSystemRandom().nextInt())).paddedLeft('0', 8);
    return "scene_" + stamp + "_" + rnd;
}

bool SceneManager::isPluginVersionMismatch(const SceneRecord& record,
                                           const juce::String& activePluginVersion)
{
    return record.pluginVersion.isNotEmpty()
        && activePluginVersion.isNotEmpty()
        && record.pluginVersion != activePluginVersion;
}

juce::File SceneManager::getMetaFile(const juce::String& sceneId) const
{
    return appPaths.getScenesDir().getChildFile(sceneId + ".scene.json");
}

juce::File SceneManager::getStateFile(const juce::String& sceneId) const
{
    return appPaths.getScenesDir().getChildFile(sceneId + ".vst3state.bin");
}

juce::var SceneManager::recordToVar(const SceneRecord& r)
{
    auto obj = std::make_unique<juce::DynamicObject>();
    obj->setProperty("schemaVersion", 1);
    obj->setProperty("sceneId", r.sceneId);
    obj->setProperty("name", r.name);
    obj->setProperty("category", r.category);
    obj->setProperty("pluginId", r.pluginId);
    obj->setProperty("pluginManufacturer", r.pluginManufacturer);
    obj->setProperty("pluginVersion", r.pluginVersion);
    obj->setProperty("originalPresetHint", r.originalPresetHint);
    obj->setProperty("tuning", r.tuning);
    obj->setProperty("guitarName", r.guitarName);
    obj->setProperty("inputGainLinear", static_cast<double>(r.inputGainLinear));
    obj->setProperty("outputGainLinear", static_cast<double>(r.outputGainLinear));
    obj->setProperty("bpm", r.bpm);
    obj->setProperty("favorite", r.favorite);

    juce::Array<juce::var> tagsArr;
    for (const auto& t : r.tags)
    {
        if (t.trim().isNotEmpty())
            tagsArr.add(t.trim());
    }
    obj->setProperty("tags", tagsArr);
    obj->setProperty("notes", r.notes);
    obj->setProperty("sha256", r.sha256Hex);
    obj->setProperty("createdUtc", r.createdUtc);
    obj->setProperty("updatedUtc", r.updatedUtc);
    obj->setProperty("lastUsedUtc", r.lastUsedUtc);

    return juce::var(obj.release());
}

bool SceneManager::varToRecord(const juce::var& v, SceneRecord& outRecord)
{
    if (!v.isObject())
        return false;

    auto* obj = v.getDynamicObject();
    if (obj == nullptr)
        return false;

    const int schema = static_cast<int>(obj->getProperty("schemaVersion"));
    if (schema != 1)
        return false;

    SceneRecord r;
    r.schemaVersion = schema;
    r.sceneId = obj->getProperty("sceneId").toString();
    r.name = obj->getProperty("name").toString();
    r.category = obj->getProperty("category").toString();
    if (r.category.isEmpty())
        r.category = "Personalizados";

    r.pluginId = obj->getProperty("pluginId").toString();
    r.pluginManufacturer = obj->getProperty("pluginManufacturer").toString();
    r.pluginVersion = obj->getProperty("pluginVersion").toString();
    r.originalPresetHint = obj->getProperty("originalPresetHint").toString();
    r.tuning = obj->getProperty("tuning").toString();
    if (r.tuning.isEmpty())
        r.tuning = "E Standard";
    r.guitarName = obj->getProperty("guitarName").toString();
    if (r.guitarName.isEmpty())
        r.guitarName = "Squier Affinity Stratocaster HSS";

    if (obj->hasProperty("inputGainLinear"))
        r.inputGainLinear = static_cast<float>(static_cast<double>(obj->getProperty("inputGainLinear")));
    if (obj->hasProperty("outputGainLinear"))
        r.outputGainLinear = static_cast<float>(static_cast<double>(obj->getProperty("outputGainLinear")));
    if (obj->hasProperty("bpm"))
        r.bpm = static_cast<double>(obj->getProperty("bpm"));

    r.favorite = static_cast<bool>(obj->getProperty("favorite"));
    if (auto* tagsArr = obj->getProperty("tags").getArray())
    {
        for (const auto& t : *tagsArr)
            r.tags.add(t.toString());
    }
    r.notes = obj->getProperty("notes").toString();
    r.sha256Hex = obj->getProperty("sha256").toString();
    r.createdUtc = obj->getProperty("createdUtc").toString();
    r.updatedUtc = obj->getProperty("updatedUtc").toString();
    r.lastUsedUtc = obj->getProperty("lastUsedUtc").toString();

    if (!isSafeSceneId(r.sceneId) || r.name.isEmpty() || r.sha256Hex.isEmpty())
        return false;

    outRecord = std::move(r);
    return true;
}

bool SceneManager::saveScene(SceneRecord& inOutRecord,
                             const juce::MemoryBlock& opaqueState,
                             juce::String& outError)
{
    if (!appPaths.ensureUserDirectoriesExist())
    {
        outError = juce::String::fromUTF8("No se pudieron crear las carpetas de datos de OmniTube 5.");
        return false;
    }

    if (inOutRecord.name.trim().isEmpty())
    {
        outError = juce::String::fromUTF8("El nombre de la escena no puede estar vacío.");
        return false;
    }

    if (opaqueState.getSize() == 0)
    {
        outError = juce::String::fromUTF8("El bloque de estado VST3 está vacío.");
        return false;
    }

    if (inOutRecord.sceneId.isEmpty())
        inOutRecord.sceneId = generateSceneId();

    if (!isSafeSceneId(inOutRecord.sceneId))
    {
        outError = juce::String::fromUTF8("El identificador de escena contiene caracteres no permitidos.");
        return false;
    }

    const auto now = nowIsoUtc();
    if (inOutRecord.createdUtc.isEmpty())
        inOutRecord.createdUtc = now;
    inOutRecord.updatedUtc = now;
    inOutRecord.schemaVersion = 1;
    inOutRecord.sha256Hex = RecoveryJournal::computeSha256Hex(opaqueState);

    if (!RecoveryJournal::writeAtomicFile(getStateFile(inOutRecord.sceneId),
                                          opaqueState.getData(),
                                          opaqueState.getSize()))
    {
        outError = juce::String::fromUTF8("Error escribiendo el archivo binario de estado VST3.");
        return false;
    }

    const auto jsonText = juce::JSON::toString(recordToVar(inOutRecord), false);
    if (!RecoveryJournal::writeAtomicTextFile(getMetaFile(inOutRecord.sceneId), jsonText))
    {
        outError = juce::String::fromUTF8("Error escribiendo los metadatos JSON de la escena.");
        return false;
    }

    outError.clear();
    return true;
}

bool SceneManager::loadScene(const juce::String& sceneId,
                             SceneRecord& outRecord,
                             juce::MemoryBlock& outOpaqueState,
                             juce::String& outError) const
{
    if (!isSafeSceneId(sceneId))
    {
        outError = juce::String::fromUTF8("Identificador de escena inválido.");
        return false;
    }

    const auto metaFile = getMetaFile(sceneId);
    const auto stateFile = getStateFile(sceneId);

    if (!metaFile.existsAsFile() || !stateFile.existsAsFile())
    {
        outError = juce::String::fromUTF8("La escena solicitada no existe o está incompleta en disco.");
        return false;
    }

    juce::var parsed;
    if (juce::JSON::parse(metaFile.loadFileAsString(), parsed).failed())
    {
        outError = juce::String::fromUTF8("Error al analizar los metadatos JSON de la escena.");
        return false;
    }

    SceneRecord rec;
    if (!varToRecord(parsed, rec))
    {
        outError = juce::String::fromUTF8("Metadatos de escena incompatibles o incompletos.");
        return false;
    }

    juce::MemoryBlock stateBytes;
    if (!stateFile.loadFileAsData(stateBytes) || stateBytes.getSize() == 0)
    {
        outError = juce::String::fromUTF8("No se pudo leer el bloque binario de estado VST3.");
        return false;
    }

    const auto actualSha = RecoveryJournal::computeSha256Hex(stateBytes);
    if (actualSha != rec.sha256Hex)
    {
        outError = juce::String::fromUTF8("Error de integridad SHA-256 en el estado VST3 de la escena (corrupto o truncado).");
        return false;
    }

    outRecord = std::move(rec);
    outOpaqueState = std::move(stateBytes);
    outError.clear();
    return true;
}

std::vector<SceneRecord> SceneManager::listScenes() const
{
    std::vector<SceneRecord> results;
    const auto dir = appPaths.getScenesDir();
    if (!dir.isDirectory())
        return results;

    for (const auto& item : juce::RangedDirectoryIterator(dir, false, "*.scene.json", juce::File::findFiles))
    {
        juce::var parsed;
        if (juce::JSON::parse(item.getFile().loadFileAsString(), parsed).wasOk())
        {
            SceneRecord rec;
            if (varToRecord(parsed, rec))
                results.push_back(std::move(rec));
        }
    }

    std::sort(results.begin(), results.end(), [](const SceneRecord& a, const SceneRecord& b)
    {
        if (a.favorite != b.favorite)
            return a.favorite > b.favorite;
        if (a.updatedUtc != b.updatedUtc)
            return a.updatedUtc > b.updatedUtc;
        return a.name.compareIgnoreCase(b.name) < 0;
    });

    return results;
}

std::vector<SceneRecord> SceneManager::filterScenes(const std::vector<SceneRecord>& allScenes,
                                                    const juce::String& searchText,
                                                    const juce::String& categoryFilter,
                                                    bool favoritesOnly) const
{
    std::vector<SceneRecord> filtered;
    const auto q = searchText.trim();
    const bool filterCat = categoryFilter.isNotEmpty() && !categoryFilter.equalsIgnoreCase("Todas");

    for (const auto& s : allScenes)
    {
        if (favoritesOnly && !s.favorite)
            continue;
        if (filterCat && !s.category.equalsIgnoreCase(categoryFilter))
            continue;

        if (q.isNotEmpty())
        {
            bool match = s.name.containsIgnoreCase(q)
                      || s.category.containsIgnoreCase(q)
                      || s.originalPresetHint.containsIgnoreCase(q)
                      || s.tuning.containsIgnoreCase(q)
                      || s.guitarName.containsIgnoreCase(q)
                      || s.notes.containsIgnoreCase(q);
            if (!match)
            {
                for (const auto& tag : s.tags)
                {
                    if (tag.containsIgnoreCase(q))
                    {
                        match = true;
                        break;
                    }
                }
            }
            if (!match)
                continue;
        }

        filtered.push_back(s);
    }

    return filtered;
}

bool SceneManager::toggleFavorite(const juce::String& sceneId, juce::String& outError)
{
    SceneRecord rec;
    juce::MemoryBlock state;
    if (!loadScene(sceneId, rec, state, outError))
        return false;

    rec.favorite = !rec.favorite;
    rec.updatedUtc = nowIsoUtc();
    if (!RecoveryJournal::writeAtomicTextFile(getMetaFile(sceneId),
                                              juce::JSON::toString(recordToVar(rec), false)))
    {
        outError = juce::String::fromUTF8("No se pudo actualizar el estado de favorito.");
        return false;
    }

    outError.clear();
    return true;
}

bool SceneManager::touchLastUsed(const juce::String& sceneId)
{
    SceneRecord rec;
    juce::MemoryBlock state;
    juce::String err;
    if (!loadScene(sceneId, rec, state, err))
        return false;

    rec.lastUsedUtc = nowIsoUtc();
    return RecoveryJournal::writeAtomicTextFile(getMetaFile(sceneId),
                                                juce::JSON::toString(recordToVar(rec), false));
}

bool SceneManager::duplicateScene(const juce::String& sourceSceneId,
                                  const juce::String& newName,
                                  juce::String& outNewSceneId,
                                  juce::String& outError)
{
    SceneRecord rec;
    juce::MemoryBlock state;
    if (!loadScene(sourceSceneId, rec, state, outError))
        return false;

    rec.sceneId = generateSceneId();
    rec.name = newName.trim().isNotEmpty() ? newName.trim() : (rec.name + " (Copia)");
    rec.createdUtc = nowIsoUtc();
    rec.updatedUtc = rec.createdUtc;
    rec.lastUsedUtc.clear();

    if (!saveScene(rec, state, outError))
        return false;

    outNewSceneId = rec.sceneId;
    return true;
}

bool SceneManager::deleteScene(const juce::String& sceneId, juce::String& outError)
{
    if (!isSafeSceneId(sceneId))
    {
        outError = juce::String::fromUTF8("Identificador de escena inválido.");
        return false;
    }

    const auto metaFile = getMetaFile(sceneId);
    const auto stateFile = getStateFile(sceneId);

    bool ok = true;
    if (metaFile.existsAsFile())
        ok = metaFile.deleteFile() && ok;
    if (stateFile.existsAsFile())
        ok = stateFile.deleteFile() && ok;

    if (!ok)
    {
        outError = juce::String::fromUTF8("No se pudieron eliminar todos los archivos de la escena.");
        return false;
    }

    outError.clear();
    return true;
}

bool SceneManager::exportSceneBundle(const juce::String& sceneId,
                                     const juce::File& targetBundleFile,
                                     juce::String& outError) const
{
    SceneRecord rec;
    juce::MemoryBlock state;
    if (!loadScene(sceneId, rec, state, outError))
        return false;

    auto bundle = std::make_unique<juce::DynamicObject>();
    bundle->setProperty("bundleSchemaVersion", 1);
    bundle->setProperty("metadata", recordToVar(rec));
    bundle->setProperty("opaqueStateBase64", state.toBase64Encoding());

    if (!RecoveryJournal::writeAtomicTextFile(targetBundleFile,
                                              juce::JSON::toString(juce::var(bundle.release()), false)))
    {
        outError = juce::String::fromUTF8("No se pudo exportar el archivo de escena.");
        return false;
    }

    outError.clear();
    return true;
}

bool SceneManager::importSceneBundle(const juce::File& sourceBundleFile,
                                     juce::String& outImportedSceneId,
                                     juce::String& outError)
{
    if (!sourceBundleFile.existsAsFile())
    {
        outError = juce::String::fromUTF8("El archivo de escena a importar no existe.");
        return false;
    }

    juce::var parsed;
    if (juce::JSON::parse(sourceBundleFile.loadFileAsString(), parsed).failed() || !parsed.isObject())
    {
        outError = juce::String::fromUTF8("El archivo de escena no contiene JSON válido.");
        return false;
    }

    auto* obj = parsed.getDynamicObject();
    if (obj == nullptr || static_cast<int>(obj->getProperty("bundleSchemaVersion")) != 1)
    {
        outError = juce::String::fromUTF8("Versión de paquete de escena incompatible.");
        return false;
    }

    SceneRecord rec;
    if (!varToRecord(obj->getProperty("metadata"), rec))
    {
        outError = juce::String::fromUTF8("Metadatos de escena inválidos dentro del paquete.");
        return false;
    }

    const auto b64 = obj->getProperty("opaqueStateBase64").toString();
    juce::MemoryBlock decoded;
    if (b64.isEmpty() || !decoded.fromBase64Encoding(b64) || decoded.getSize() == 0)
    {
        outError = juce::String::fromUTF8("El bloque Base64 de estado VST3 está corrupto o vacío.");
        return false;
    }

    if (RecoveryJournal::computeSha256Hex(decoded) != rec.sha256Hex)
    {
        outError = juce::String::fromUTF8("El paquete de escena falló la verificación de integridad SHA-256.");
        return false;
    }

    // Assign fresh local sceneId so importing never clobbers an existing scene
    rec.sceneId = generateSceneId();
    rec.createdUtc = nowIsoUtc();
    rec.updatedUtc = rec.createdUtc;
    rec.lastUsedUtc.clear();

    if (!saveScene(rec, decoded, outError))
        return false;

    outImportedSceneId = rec.sceneId;
    return true;
}
} // namespace omnitube
