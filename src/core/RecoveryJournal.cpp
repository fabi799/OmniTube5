#include "core/RecoveryJournal.h"

#include <juce_cryptography/juce_cryptography.h>

namespace omnitube
{
namespace
{
juce::String currentIsoUtc()
{
    return juce::Time::getCurrentTime().toISO8601(true);
}
} // namespace

RecoveryJournal::RecoveryJournal(const AppPaths& paths)
    : appPaths(paths)
{
}

juce::File RecoveryJournal::getPendingAttemptFile() const
{
    return appPaths.getJournalDir().getChildFile("pending_attempt.json");
}

juce::File RecoveryJournal::getSessionActiveFile() const
{
    return appPaths.getJournalDir().getChildFile("session_active.lock");
}

juce::File RecoveryJournal::getLastErrorFile() const
{
    return appPaths.getJournalDir().getChildFile("last_error.json");
}

juce::File RecoveryJournal::getSlotMetaFile(const juce::String& slotName) const
{
    return appPaths.getJournalDir().getChildFile(slotName + "_meta.json");
}

juce::File RecoveryJournal::getSlotDataFile(const juce::String& slotName) const
{
    return appPaths.getJournalDir().getChildFile(slotName + "_state.bin");
}

bool RecoveryJournal::writeAtomicFile(const juce::File& targetFile, const void* data, size_t numBytes)
{
    const auto parent = targetFile.getParentDirectory();
    if (!parent.isDirectory() && !parent.createDirectory())
        return false;

    const auto tmpFile = parent.getChildFile(
        targetFile.getFileName() + ".tmp." + juce::String::toHexString(juce::Random::getSystemRandom().nextInt64()));

    {
        juce::FileOutputStream out(tmpFile);
        if (!out.openedOk())
            return false;

        if (numBytes > 0 && !out.write(data, numBytes))
        {
            tmpFile.deleteFile();
            return false;
        }

        out.flush();
    }

    if (!tmpFile.moveFileTo(targetFile))
    {
        tmpFile.deleteFile();
        return false;
    }

    return true;
}

bool RecoveryJournal::writeAtomicTextFile(const juce::File& targetFile, const juce::String& utf8Text)
{
    const auto utf8 = utf8Text.toRawUTF8();
    return writeAtomicFile(targetFile, utf8, std::strlen(utf8));
}

juce::String RecoveryJournal::computeSha256Hex(const juce::MemoryBlock& data)
{
    const juce::SHA256 hash(data);
    return hash.toHexString();
}

juce::String RecoveryJournal::metadataToJson(const SceneSnapshotMetadata& meta)
{
    auto obj = std::make_unique<juce::DynamicObject>();
    obj->setProperty("schemaVersion", meta.schemaVersion);
    obj->setProperty("sceneId", meta.sceneId);
    obj->setProperty("sceneName", meta.sceneName);
    obj->setProperty("pluginId", meta.pluginId);
    obj->setProperty("pluginManufacturer", meta.pluginManufacturer);
    obj->setProperty("pluginVersion", meta.pluginVersion);
    obj->setProperty("originalPresetHint", meta.originalPresetHint);
    obj->setProperty("sha256", meta.sha256Hex);
    obj->setProperty("updatedUtc", meta.updatedUtc.isNotEmpty() ? meta.updatedUtc : currentIsoUtc());
    return juce::JSON::toString(juce::var(obj.release()), false);
}

bool RecoveryJournal::jsonToMetadata(const juce::String& jsonText, SceneSnapshotMetadata& outMeta)
{
    juce::var parsed;
    const auto res = juce::JSON::parse(jsonText, parsed);
    if (res.failed() || !parsed.isObject())
        return false;

    auto* obj = parsed.getDynamicObject();
    if (obj == nullptr)
        return false;

    const int schema = static_cast<int>(obj->getProperty("schemaVersion"));
    if (schema != 1)
        return false;

    outMeta.schemaVersion = schema;
    outMeta.sceneId = obj->getProperty("sceneId").toString();
    outMeta.sceneName = obj->getProperty("sceneName").toString();
    outMeta.pluginId = obj->getProperty("pluginId").toString();
    outMeta.pluginManufacturer = obj->getProperty("pluginManufacturer").toString();
    outMeta.pluginVersion = obj->getProperty("pluginVersion").toString();
    outMeta.originalPresetHint = obj->getProperty("originalPresetHint").toString();
    outMeta.sha256Hex = obj->getProperty("sha256").toString();
    outMeta.updatedUtc = obj->getProperty("updatedUtc").toString();
    return outMeta.sceneId.isNotEmpty() && outMeta.sha256Hex.isNotEmpty();
}

bool RecoveryJournal::readSlot(const juce::String& slotName,
                               juce::MemoryBlock& outOpaqueState,
                               SceneSnapshotMetadata& outMetadata,
                               juce::String& outError) const
{
    const auto metaFile = getSlotMetaFile(slotName);
    const auto dataFile = getSlotDataFile(slotName);

    if (!metaFile.existsAsFile() || !dataFile.existsAsFile())
    {
        outError = "No existe instantánea almacenada en el slot '" + slotName + "'.";
        return false;
    }

    SceneSnapshotMetadata parsedMeta;
    if (!jsonToMetadata(metaFile.loadFileAsString(), parsedMeta))
    {
        outError = "Metadatos JSON inválidos o versión de esquema incompatible en '" + slotName + "'.";
        return false;
    }

    juce::MemoryBlock payload;
    if (!dataFile.loadFileAsData(payload))
    {
        outError = "No se pudo leer el bloque de estado binario en '" + slotName + "'.";
        return false;
    }

    const auto actualHash = computeSha256Hex(payload);
    if (actualHash != parsedMeta.sha256Hex)
    {
        outError = "Error de integridad SHA-256 en '" + slotName + "' (estado truncado o corrupto).";
        return false;
    }

    outOpaqueState = std::move(payload);
    outMetadata = std::move(parsedMeta);
    outError.clear();
    return true;
}

StartupDecision RecoveryJournal::evaluateStartupState() const
{
    StartupDecision decision;

    juce::MemoryBlock probeData;
    SceneSnapshotMetadata probeMeta;
    juce::String lkgError;
    const bool lkgMetaPresent = getSlotMetaFile("last_known_good").existsAsFile()
                             || getSlotDataFile("last_known_good").existsAsFile();
    if (lkgMetaPresent)
        decision.hasLastKnownGood = readSlot("last_known_good", probeData, probeMeta, lkgError);

    juce::String prevError;
    if (getSlotMetaFile("previous_validated").existsAsFile() && getSlotDataFile("previous_validated").existsAsFile())
        decision.hasPreviousValidated = readSlot("previous_validated", probeData, probeMeta, prevError);

    // 1. Highest priority: incomplete plugin load/restore attempt marker (§32.1)
    const auto pendingFile = getPendingAttemptFile();
    if (pendingFile.existsAsFile())
    {
        decision.mode = StartupMode::safeModePendingAttempt;
        decision.blockPluginAutoLoad = true;

        juce::var parsed;
        if (juce::JSON::parse(pendingFile.loadFileAsString(), parsed).wasOk() && parsed.isObject())
        {
            if (auto* obj = parsed.getDynamicObject())
            {
                decision.suspectSceneId = obj->getProperty("sceneId").toString();
                decision.suspectStage = obj->getProperty("stage").toString();
            }
        }

        decision.diagnosticSummary =
            juce::String::fromUTF8("Modo seguro activado: el intento anterior de carga/restauración no se completó (escena: ")
            + (decision.suspectSceneId.isNotEmpty() ? decision.suspectSceneId : juce::String("desconocida"))
            + ", etapa: " + (decision.suspectStage.isNotEmpty() ? decision.suspectStage : juce::String("desconocida"))
            + juce::String::fromUTF8("). Se ha bloqueado la recarga automática del plugin.");
        return decision;
    }

    // 2. Corrupt last-known-good state
    if (lkgMetaPresent && !decision.hasLastKnownGood)
    {
        decision.mode = StartupMode::safeModeCorruptState;
        decision.blockPluginAutoLoad = true;
        decision.diagnosticSummary =
            juce::String::fromUTF8("Modo seguro activado: el estado validado anterior falló la comprobación de integridad (")
            + lkgError + ").";
        return decision;
    }

    // 3. Abrupt shutdown sentinel outside of plugin load
    if (getSessionActiveFile().existsAsFile())
    {
        decision.mode = StartupMode::safeModeAbruptShutdown;
        decision.blockPluginAutoLoad = true;
        decision.diagnosticSummary =
            juce::String::fromUTF8("Modo seguro ofrecido: la sesión anterior se cerró de forma abrupta sin cierre limpio. "
                                   "Iniciado sin cargar plugins y con salida silenciada.");
        return decision;
    }

    decision.mode = StartupMode::normal;
    decision.blockPluginAutoLoad = false;
    decision.diagnosticSummary = "Inicio normal verificado.";
    return decision;
}

bool RecoveryJournal::beginSession()
{
    if (!appPaths.ensureUserDirectoriesExist())
        return false;

    auto obj = std::make_unique<juce::DynamicObject>();
    obj->setProperty("schemaVersion", 1);
    obj->setProperty("startedUtc", currentIsoUtc());
    return writeAtomicTextFile(getSessionActiveFile(), juce::JSON::toString(juce::var(obj.release()), false));
}

bool RecoveryJournal::endSessionCleanly()
{
    const auto sentinel = getSessionActiveFile();
    if (sentinel.existsAsFile())
        return sentinel.deleteFile();
    return true;
}

bool RecoveryJournal::beginCandidateAttempt(const juce::String& sceneId,
                                            const juce::String& pluginName,
                                            const juce::String& pluginVersion,
                                            const juce::String& stage)
{
    if (!appPaths.ensureUserDirectoriesExist())
        return false;

    auto obj = std::make_unique<juce::DynamicObject>();
    obj->setProperty("schemaVersion", 1);
    obj->setProperty("sceneId", sceneId);
    obj->setProperty("pluginName", pluginName);
    obj->setProperty("pluginVersion", pluginVersion);
    obj->setProperty("stage", stage);
    obj->setProperty("startedUtc", currentIsoUtc());
    return writeAtomicTextFile(getPendingAttemptFile(), juce::JSON::toString(juce::var(obj.release()), false));
}

bool RecoveryJournal::updateAttemptStage(const juce::String& stage)
{
    const auto pendingFile = getPendingAttemptFile();
    if (!pendingFile.existsAsFile())
        return false;

    juce::var parsed;
    if (juce::JSON::parse(pendingFile.loadFileAsString(), parsed).failed() || !parsed.isObject())
        return false;

    auto* obj = parsed.getDynamicObject();
    if (obj == nullptr)
        return false;

    obj->setProperty("stage", stage);
    obj->setProperty("updatedUtc", currentIsoUtc());
    return writeAtomicTextFile(pendingFile, juce::JSON::toString(parsed, false));
}

bool RecoveryJournal::saveCandidatePayload(const SceneSnapshotMetadata& metadata,
                                           const juce::MemoryBlock& opaqueState,
                                           juce::String& outError)
{
    if (!appPaths.ensureUserDirectoriesExist())
    {
        outError = "No se pudieron crear los directorios de datos de usuario.";
        return false;
    }

    if (metadata.sceneId.isEmpty())
    {
        outError = "El identificador de escena candidato no puede estar vacío.";
        return false;
    }

    SceneSnapshotMetadata stamped = metadata;
    stamped.schemaVersion = 1;
    stamped.sha256Hex = computeSha256Hex(opaqueState);
    stamped.updatedUtc = currentIsoUtc();

    if (!writeAtomicFile(getSlotDataFile("candidate"), opaqueState.getData(), opaqueState.getSize()))
    {
        outError = "Error al escribir atómicamente el bloque candidato.";
        return false;
    }

    if (!writeAtomicTextFile(getSlotMetaFile("candidate"), metadataToJson(stamped)))
    {
        outError = "Error al escribir atómicamente los metadatos del candidato.";
        return false;
    }

    outError.clear();
    return true;
}

bool RecoveryJournal::markCandidateValidated(const juce::String& sceneId,
                                             int blocksProcessed,
                                             bool finiteOutputVerified,
                                             juce::String& outError)
{
    if (blocksProcessed < 1 || !finiteOutputVerified)
    {
        outError = "El candidato no cumple el criterio de validación (bloques procesados >= 1 y salida finita).";
        return false;
    }

    juce::MemoryBlock candidateData;
    SceneSnapshotMetadata candidateMeta;
    if (!readSlot("candidate", candidateData, candidateMeta, outError))
        return false;

    if (candidateMeta.sceneId != sceneId)
    {
        outError = "El identificador de escena candidato no coincide con el intento validado.";
        return false;
    }

    // Preserve current valid last_known_good into previous_validated before promoting
    juce::MemoryBlock existingLkgData;
    SceneSnapshotMetadata existingLkgMeta;
    juce::String existingErr;
    if (readSlot("last_known_good", existingLkgData, existingLkgMeta, existingErr))
    {
        writeAtomicFile(getSlotDataFile("previous_validated"), existingLkgData.getData(), existingLkgData.getSize());
        writeAtomicTextFile(getSlotMetaFile("previous_validated"), metadataToJson(existingLkgMeta));
    }

    if (!writeAtomicFile(getSlotDataFile("last_known_good"), candidateData.getData(), candidateData.getSize()))
    {
        outError = "Error al promover el bloque de estado a last_known_good.";
        return false;
    }

    if (!writeAtomicTextFile(getSlotMetaFile("last_known_good"), metadataToJson(candidateMeta)))
    {
        outError = "Error al promover los metadatos a last_known_good.";
        return false;
    }

    clearPendingAttemptMarker();
    outError.clear();
    return true;
}

bool RecoveryJournal::recordAttemptFailure(const juce::String& reason)
{
    if (!appPaths.ensureUserDirectoriesExist())
        return false;

    auto obj = std::make_unique<juce::DynamicObject>();
    obj->setProperty("schemaVersion", 1);
    obj->setProperty("reason", reason);
    obj->setProperty("timestampUtc", currentIsoUtc());
    const bool written = writeAtomicTextFile(getLastErrorFile(), juce::JSON::toString(juce::var(obj.release()), false));
    clearPendingAttemptMarker();
    return written;
}

bool RecoveryJournal::clearPendingAttemptMarker()
{
    const auto pendingFile = getPendingAttemptFile();
    if (pendingFile.existsAsFile())
        return pendingFile.deleteFile();
    return true;
}

bool RecoveryJournal::loadLastKnownGoodPayload(juce::MemoryBlock& outOpaqueState,
                                               SceneSnapshotMetadata& outMetadata,
                                               juce::String& outError) const
{
    return readSlot("last_known_good", outOpaqueState, outMetadata, outError);
}

bool RecoveryJournal::rollbackToPreviousValidated(juce::String& outError)
{
    juce::MemoryBlock prevData;
    SceneSnapshotMetadata prevMeta;
    if (!readSlot("previous_validated", prevData, prevMeta, outError))
        return false;

    if (!writeAtomicFile(getSlotDataFile("last_known_good"), prevData.getData(), prevData.getSize()))
    {
        outError = "No se pudo restaurar el bloque binario anterior a last_known_good.";
        return false;
    }

    if (!writeAtomicTextFile(getSlotMetaFile("last_known_good"), metadataToJson(prevMeta)))
    {
        outError = "No se pudieron restaurar los metadatos anteriores a last_known_good.";
        return false;
    }

    clearPendingAttemptMarker();
    outError.clear();
    return true;
}
} // namespace omnitube
