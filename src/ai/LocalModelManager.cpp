#include "ai/LocalModelManager.h"
#include "core/RecoveryJournal.h"

#include <juce_cryptography/juce_cryptography.h>

#if JUCE_WINDOWS
 #ifndef WIN32_LEAN_AND_MEAN
  #define WIN32_LEAN_AND_MEAN
 #endif
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #include <windows.h>
#endif

namespace omnitube::ai
{
namespace
{
juce::String sanitizeModelId(const juce::String& raw)
{
    juce::String out;
    for (int i = 0; i < raw.length() && out.length() < 64; ++i)
    {
        const auto c = raw[i];
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
            (c >= '0' && c <= '9') || c == '-' || c == '_')
            out += c;
    }
    return out.isEmpty() ? "model" : out.toLowerCase();
}
} // namespace

LocalModelManager::LocalModelManager(const AppPaths& paths, const juce::File& customAiRootDir)
    : appPaths(paths), customRootDir(customAiRootDir)
{
    refreshCatalog();
}

void LocalModelManager::setCustomAiRootDir(const juce::File& customDir)
{
    customRootDir = customDir;
    refreshCatalog();
}

juce::File LocalModelManager::getAiRootDir() const
{
    if (customRootDir != juce::File() && customRootDir.getFullPathName().trim().isNotEmpty())
        return customRootDir;
    return appPaths.getDefaultAiRootDir();
}

juce::File LocalModelManager::getModelsDir() const { return getAiRootDir().getChildFile("models"); }
juce::File LocalModelManager::getCacheDir() const  { return getAiRootDir().getChildFile("cache"); }
juce::File LocalModelManager::getJobsDir() const   { return getAiRootDir().getChildFile("jobs"); }
juce::File LocalModelManager::getVenvDir() const   { return getAiRootDir().getChildFile("venv"); }
juce::File LocalModelManager::getManifestFile() const { return getAiRootDir().getChildFile("models_manifest.json"); }

StorageHealthReport LocalModelManager::checkStorageHealth(const juce::File& rootDir, int64_t requiredFreeBytes)
{
    StorageHealthReport rep;
    rep.rootDir = rootDir;

    if (rootDir == juce::File() || rootDir.getFullPathName().trim().isEmpty())
    {
        rep.errorMessage = juce::String::fromUTF8("Ruta de almacenamiento IA vacía.");
        rep.meetsRequiredSpace = false;
        return rep;
    }

    // Find deepest existing ancestor so we can test drive presence & free space without creating arbitrary missing drives
    juce::File probeDir = rootDir;
    while (!probeDir.isDirectory())
    {
        const auto parent = probeDir.getParentDirectory();
        if (parent == probeDir || parent == juce::File())
            break;
        probeDir = parent;
    }

    if (!probeDir.isDirectory())
    {
        rep.driveAvailable = false;
        rep.meetsRequiredSpace = false;
        rep.errorMessage = juce::String::fromUTF8("La unidad o carpeta raíz no está disponible: ") + rootDir.getFullPathName();
        return rep;
    }

    rep.driveAvailable = true;
    rep.exists = rootDir.isDirectory();

#if JUCE_WINDOWS
    ULARGE_INTEGER freeAvail {}, totalBytes {}, totalFree {};
    const auto widePath = probeDir.getFullPathName().toWideCharPointer();
    if (GetDiskFreeSpaceExW(widePath, &freeAvail, &totalBytes, &totalFree) != 0)
    {
        rep.freeBytes = static_cast<int64_t>(freeAvail.QuadPart);
        rep.totalBytes = static_cast<int64_t>(totalBytes.QuadPart);
    }
    else
    {
        rep.errorMessage = juce::String::fromUTF8("No se pudo consultar el espacio libre en disco.");
        rep.meetsRequiredSpace = false;
        return rep;
    }
#else
    rep.freeBytes = probeDir.getBytesFreeOnVolume();
    rep.totalBytes = probeDir.getVolumeTotalSize();
#endif

    // Verify write permission on existing target (or deepest existing parent) via ephemeral probe file
    const juce::File writeTargetDir = rep.exists ? rootDir : probeDir;
    const auto probeFile = writeTargetDir.getChildFile(".omnitube_ai_write_probe_"
                                                       + juce::String::toHexString(juce::Random::getSystemRandom().nextInt64()) + ".tmp");
    if (probeFile.replaceWithText("ok"))
    {
        rep.writable = true;
        (void) probeFile.deleteFile();
    }
    else
    {
        rep.writable = false;
        rep.errorMessage = juce::String::fromUTF8("Sin permisos de escritura en: ") + writeTargetDir.getFullPathName();
    }

    if (requiredFreeBytes > 0 && rep.freeBytes < requiredFreeBytes)
    {
        rep.meetsRequiredSpace = false;
        rep.errorMessage = juce::String::fromUTF8("Espacio libre insuficiente (disponible: ")
                           + juce::String(static_cast<double>(rep.freeBytes) / (1024.0 * 1024.0), 1)
                           + " MB, requerido: "
                           + juce::String(static_cast<double>(requiredFreeBytes) / (1024.0 * 1024.0), 1) + " MB).";
    }

    return rep;
}

StorageHealthReport LocalModelManager::checkCurrentStorageHealth(int64_t requiredFreeBytes) const
{
    return checkStorageHealth(getAiRootDir(), requiredFreeBytes);
}

void LocalModelManager::seedDefaultCatalog()
{
    catalog.clear();

    LocalModelDescriptor htdemucs;
    htdemucs.id = "htdemucs_6s";
    htdemucs.displayName = "Demucs v4 HTDemucs 6-Stems (Meta AI)";
    htdemucs.taskType = "stem_separation";
    htdemucs.revision = "v4-htdemucs_6s";
    htdemucs.license = "MIT (Meta AI Research; verificar términos de pesos antes de redistribución)";
    htdemucs.originUrl = "https://github.com/facebookresearch/demucs";
    htdemucs.approxSizeMb = 210;
    htdemucs.supportedStems = { "vocals", "drums", "bass", "guitar", "piano", "other" };
    htdemucs.experimental = true; // Guitar & piano stems explicitly labeled experimental per 03_STEM_SEPARATION_LOCAL_SPEC
    htdemucs.requiresGpu = false; // GPU recommended (RTX 5070), CPU fallback viable
    htdemucs.statusMessage = juce::String::fromUTF8("No instalado (descarga opt-in o importación local).");
    catalog.push_back(std::move(htdemucs));

    LocalModelDescriptor roformer;
    roformer.id = "roformer_guitar_candidate";
    roformer.displayName = "RoFormer / UVR Guitar Candidate (python-audio-separator)";
    roformer.taskType = "stem_separation";
    roformer.revision = "pending-nx03-eval";
    roformer.license = "MIT wrapper (nomadkaraoke/python-audio-separator); verificar licencia individual del peso";
    roformer.originUrl = "https://github.com/nomadkaraoke/python-audio-separator";
    roformer.approxSizeMb = 350;
    roformer.supportedStems = { "guitar", "other_residual" };
    roformer.experimental = true;
    roformer.requiresGpu = true;
    roformer.statusMessage = juce::String::fromUTF8("No instalado (candidato para evaluación comparativa NX-03).");
    catalog.push_back(std::move(roformer));
}

void LocalModelManager::loadManifestOverlay()
{
    const auto mf = getManifestFile();
    if (!mf.existsAsFile())
        return;

    juce::var parsed;
    if (juce::JSON::parse(mf.loadFileAsString(), parsed).failed() || !parsed.isObject())
        return;

    auto* root = parsed.getDynamicObject();
    if (root == nullptr)
        return;
    auto* arr = root->getProperty("models").getArray();
    if (arr == nullptr)
        return;

    for (const auto& item : *arr)
    {
        auto* o = item.getDynamicObject();
        if (o == nullptr) continue;

        const auto id = o->getProperty("id").toString();
        const auto relOrFullPath = o->getProperty("localPath").toString();
        const auto sha = o->getProperty("verifiedSha256").toString();

        for (auto& m : catalog)
        {
            if (m.id != id)
                continue;

            juce::File resolved;
            if (relOrFullPath.isNotEmpty())
            {
                resolved = juce::File::isAbsolutePath(relOrFullPath)
                               ? juce::File(relOrFullPath)
                               : getAiRootDir().getChildFile(relOrFullPath);
            }
            if (resolved.existsAsFile() && resolved.getSize() > 0)
            {
                m.installed = true;
                m.localFile = resolved;
                m.installedBytes = resolved.getSize();
                m.verifiedSha256 = sha;
                m.statusMessage = juce::String::fromUTF8("Instalado localmente (")
                                  + juce::String(static_cast<double>(m.installedBytes) / (1024.0 * 1024.0), 2) + " MB).";
            }
            else
            {
                m.installed = false;
                m.localFile = {};
                m.installedBytes = 0;
                m.statusMessage = juce::String::fromUTF8("Archivo de modelo ausente en disco; reimporta o reinstala.");
            }
        }
    }
}

bool LocalModelManager::saveManifest() const
{
    const auto rootDir = getAiRootDir();
    if (!rootDir.isDirectory() && !rootDir.createDirectory())
        return false;

    auto root = std::make_unique<juce::DynamicObject>();
    root->setProperty("schemaVersion", kManifestSchemaVersion);

    juce::Array<juce::var> arr;
    for (const auto& m : catalog)
    {
        auto o = std::make_unique<juce::DynamicObject>();
        o->setProperty("id", m.id);
        o->setProperty("revision", m.revision);
        o->setProperty("installed", m.installed);
        o->setProperty("verifiedSha256", m.verifiedSha256);
        if (m.installed && m.localFile != juce::File())
        {
            // Store relative path inside aiRootDir whenever possible for SSD portability!
            const auto rel = m.localFile.getRelativePathFrom(rootDir);
            o->setProperty("localPath", rel.startsWith("..") ? m.localFile.getFullPathName() : rel);
        }
        else
        {
            o->setProperty("localPath", "");
        }
        arr.add(juce::var(o.release()));
    }
    root->setProperty("models", arr);

    return RecoveryJournal::writeAtomicTextFile(getManifestFile(), juce::JSON::toString(juce::var(root.release()), false));
}

void LocalModelManager::refreshCatalog()
{
    seedDefaultCatalog();
    loadManifestOverlay();
}

std::optional<LocalModelDescriptor> LocalModelManager::findModelById(const juce::String& modelId) const
{
    for (const auto& m : catalog)
        if (m.id == modelId)
            return m;
    return std::nullopt;
}

juce::String LocalModelManager::computeFileSha256Hex(const juce::File& file, juce::String& outError)
{
    if (!file.existsAsFile())
    {
        outError = juce::String::fromUTF8("Archivo no encontrado para calcular SHA-256.");
        return {};
    }
    juce::FileInputStream in(file);
    if (!in.openedOk())
    {
        outError = juce::String::fromUTF8("No se pudo abrir el archivo para calcular SHA-256.");
        return {};
    }
    return juce::SHA256(in).toHexString().toLowerCase();
}

bool LocalModelManager::importLocalModelFile(const juce::String& modelId,
                                             const juce::File& sourceFile,
                                             const juce::String& expectedSha256Hex,
                                             juce::String& outError)
{
    if (!sourceFile.existsAsFile())
    {
        outError = juce::String::fromUTF8("El archivo de modelo origen no existe.");
        return false;
    }

    const int64_t sz = sourceFile.getSize();
    if (sz <= 0 || sz > kMaxModelFileBytes)
    {
        outError = juce::String::fromUTF8("Tamaño de modelo inválido (vacío o superior a 4 GB).");
        return false;
    }

    LocalModelDescriptor* targetDesc = nullptr;
    for (auto& m : catalog)
    {
        if (m.id == modelId)
        {
            targetDesc = &m;
            break;
        }
    }
    if (targetDesc == nullptr)
    {
        outError = juce::String::fromUTF8("Modelo desconocido en el catálogo: ") + modelId;
        return false;
    }

    // Check storage health and free space (require file size + 64 MB margin)
    const auto health = checkCurrentStorageHealth(sz + 64LL * 1024LL * 1024LL);
    if (!health.driveAvailable || !health.writable || !health.meetsRequiredSpace)
    {
        outError = health.errorMessage.isNotEmpty()
                       ? health.errorMessage
                       : juce::String::fromUTF8("Almacenamiento IA no disponible o sin espacio suficiente.");
        return false;
    }

    const auto modelDir = getModelsDir().getChildFile(sanitizeModelId(modelId));
    if (!modelDir.isDirectory() && !modelDir.createDirectory())
    {
        outError = juce::String::fromUTF8("No se pudo crear la carpeta del modelo.");
        return false;
    }

    const auto finalFile = modelDir.getChildFile(sourceFile.getFileName());
    const auto partFile = modelDir.getChildFile(sourceFile.getFileName() + ".part");
    if (partFile.existsAsFile())
        (void) partFile.deleteFile();

    // Strictly read-only copy from sourceFile into .part staging file
    if (!sourceFile.copyFileTo(partFile))
    {
        (void) partFile.deleteFile();
        outError = juce::String::fromUTF8("Error copiando el archivo de modelo al almacenamiento local.");
        return false;
    }

    const auto actualSha = computeFileSha256Hex(partFile, outError);
    if (actualSha.isEmpty())
    {
        (void) partFile.deleteFile();
        return false;
    }

    const auto expectedClean = expectedSha256Hex.trim().toLowerCase();
    if (expectedClean.isNotEmpty() && actualSha != expectedClean)
    {
        (void) partFile.deleteFile();
        outError = juce::String::fromUTF8("Hash SHA-256 no coincide (esperado: ") + expectedClean.substring(0, 12)
                   + "..., calculado: " + actualSha.substring(0, 12) + "...). Archivo rechazado.";
        return false;
    }

    if (!partFile.moveFileTo(finalFile))
    {
        (void) partFile.deleteFile();
        outError = juce::String::fromUTF8("No se pudo finalizar el renombrado atómico del modelo.");
        return false;
    }

    targetDesc->installed = true;
    targetDesc->localFile = finalFile;
    targetDesc->installedBytes = finalFile.getSize();
    targetDesc->verifiedSha256 = actualSha;
    targetDesc->statusMessage = juce::String::fromUTF8("Instalado y verificado (SHA-256 ")
                                + actualSha.substring(0, 12) + "...).";
    return saveManifest();
}

bool LocalModelManager::verifyInstalledModel(const juce::String& modelId, juce::String& outError)
{
    for (auto& m : catalog)
    {
        if (m.id != modelId)
            continue;
        if (!m.installed || !m.localFile.existsAsFile())
        {
            outError = juce::String::fromUTF8("El modelo no está instalado localmente.");
            return false;
        }
        const auto actualSha = computeFileSha256Hex(m.localFile, outError);
        if (actualSha.isEmpty())
            return false;
        if (m.verifiedSha256.isNotEmpty() && !actualSha.equalsIgnoreCase(m.verifiedSha256))
        {
            outError = juce::String::fromUTF8("Integridad SHA-256 comprometida en el modelo instalado.");
            return false;
        }
        return true;
    }
    outError = juce::String::fromUTF8("Modelo no encontrado: ") + modelId;
    return false;
}

bool LocalModelManager::removeInstalledModel(const juce::String& modelId, juce::String& outError)
{
    for (auto& m : catalog)
    {
        if (m.id != modelId)
            continue;
        const auto modelDir = getModelsDir().getChildFile(sanitizeModelId(modelId));
        if (modelDir.isDirectory() && !modelDir.deleteRecursively())
        {
            outError = juce::String::fromUTF8("No se pudo eliminar la carpeta del modelo.");
            return false;
        }
        m.installed = false;
        m.localFile = {};
        m.installedBytes = 0;
        m.verifiedSha256.clear();
        m.statusMessage = juce::String::fromUTF8("Eliminado localmente.");
        return saveManifest();
    }
    outError = juce::String::fromUTF8("Modelo no encontrado: ") + modelId;
    return false;
}

int LocalModelManager::cleanupIncompleteDownloads()
{
    int removed = 0;
    const auto modelsDir = getModelsDir();
    if (modelsDir.isDirectory())
    {
        for (const auto& f : modelsDir.findChildFiles(juce::File::findFiles, true, "*.part"))
        {
            if (f.deleteFile())
                ++removed;
        }
    }
    const auto jobsDir = getJobsDir();
    if (jobsDir.isDirectory())
    {
        for (const auto& d : jobsDir.findChildFiles(juce::File::findDirectories, false, ".tmp_*"))
        {
            if (d.deleteRecursively())
                ++removed;
        }
    }
    return removed;
}

bool LocalModelManager::clearCache(int64_t& outFreedBytes)
{
    outFreedBytes = 0;
    const auto cacheDir = getCacheDir();
    if (!cacheDir.isDirectory())
        return true;

    for (const auto& f : cacheDir.findChildFiles(juce::File::findFiles, true))
        outFreedBytes += f.getSize();

    return cacheDir.deleteRecursively();
}

juce::String LocalModelManager::computeCacheKey(const juce::String& mediaSha256Hex,
                                                const juce::String& modelId,
                                                const juce::String& modelRevision,
                                                const juce::String& optionsCanonicalJson,
                                                const juce::String& algoVersion)
{
    const juce::String composite = mediaSha256Hex.trim().toLowerCase() + "|"
                                   + modelId.trim().toLowerCase() + "|"
                                   + modelRevision.trim() + "|"
                                   + optionsCanonicalJson.trim() + "|"
                                   + algoVersion.trim();
    const auto utf8 = composite.toRawUTF8();
    return juce::SHA256(utf8, std::strlen(utf8)).toHexString().toLowerCase();
}

} // namespace omnitube::ai
