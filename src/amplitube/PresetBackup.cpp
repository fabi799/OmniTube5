#include "amplitube/PresetBackup.h"
#include "amplitube/AmpliTubeLocator.h"
#include "core/RecoveryJournal.h"

#include <juce_cryptography/juce_cryptography.h>

namespace omnitube
{
bool PresetBackup::createBackup(const juce::File& sourcePresetsDir,
                                const juce::File& backupsBaseDir,
                                PresetBackupReport& outReport,
                                juce::String& outError)
{
    outReport = {};

    if (!sourcePresetsDir.isDirectory())
    {
        outError = juce::String::fromUTF8("La carpeta origen de presets no existe: ")
                 + sourcePresetsDir.getFullPathName();
        return false;
    }

    if (!backupsBaseDir.isDirectory() && !backupsBaseDir.createDirectory())
    {
        outError = juce::String::fromUTF8("No se pudo crear el directorio de copias de seguridad: ")
                 + backupsBaseDir.getFullPathName();
        return false;
    }

    const auto stamp = juce::Time::getCurrentTime().formatted("%Y%m%d-%H%M%S");
    auto targetDir = backupsBaseDir.getChildFile("amplitube-presets-" + stamp);
    if (targetDir.exists())
        targetDir = backupsBaseDir.getChildFile(
            "amplitube-presets-" + stamp + "-"
            + juce::String::toHexString(juce::Random::getSystemRandom().nextInt() & 0xffff));

    if (!targetDir.createDirectory())
    {
        outError = juce::String::fromUTF8("No se pudo crear la carpeta de respaldo: ")
                 + targetDir.getFullPathName();
        return false;
    }

    const auto entries = AmpliTubeLocator::scanPresetsReadOnly(sourcePresetsDir);

    juce::Array<juce::var> copiedFilesArray;
    juce::Array<juce::var> skippedCloudArray;

    for (const auto& entry : entries)
    {
        const auto relPath = entry.relativeFolder.isNotEmpty()
            ? (entry.relativeFolder + juce::File::getSeparatorString() + entry.fullPath.getFileName())
            : entry.fullPath.getFileName();

        if (entry.isCloudPlaceholder)
        {
            ++outReport.skippedCloudCount;
            skippedCloudArray.add(relPath);
            continue;
        }

        const auto destFile = targetDir.getChildFile("files").getChildFile(relPath);
        const auto destParent = destFile.getParentDirectory();
        if (!destParent.isDirectory() && !destParent.createDirectory())
        {
            ++outReport.failedFileCount;
            continue;
        }

        juce::MemoryBlock rawBytes;
        if (!entry.fullPath.loadFileAsData(rawBytes))
        {
            ++outReport.failedFileCount;
            continue;
        }

        if (!RecoveryJournal::writeAtomicFile(destFile, rawBytes.getData(), rawBytes.getSize()))
        {
            ++outReport.failedFileCount;
            continue;
        }

        const auto sha256Hex = juce::SHA256(rawBytes).toHexString();
        auto fileObj = std::make_unique<juce::DynamicObject>();
        fileObj->setProperty("relativePath", relPath);
        fileObj->setProperty("sizeBytes", static_cast<juce::int64>(rawBytes.getSize()));
        fileObj->setProperty("sha256", sha256Hex);
        fileObj->setProperty("lastModifiedUtc", entry.lastModified.toISO8601(true));
        copiedFilesArray.add(juce::var(fileObj.release()));
        ++outReport.copiedFileCount;
    }

    auto manifest = std::make_unique<juce::DynamicObject>();
    manifest->setProperty("schemaVersion", 1);
    manifest->setProperty("createdUtc", juce::Time::getCurrentTime().toISO8601(true));
    manifest->setProperty("sourceRoot", sourcePresetsDir.getFullPathName());
    manifest->setProperty("copiedFileCount", outReport.copiedFileCount);
    manifest->setProperty("skippedCloudCount", outReport.skippedCloudCount);
    manifest->setProperty("failedFileCount", outReport.failedFileCount);
    manifest->setProperty("files", copiedFilesArray);
    manifest->setProperty("skippedCloudPlaceholders", skippedCloudArray);

    const auto manifestFile = targetDir.getChildFile("backup_manifest.json");
    if (!RecoveryJournal::writeAtomicTextFile(manifestFile, juce::JSON::toString(juce::var(manifest.release()), false)))
    {
        outError = juce::String::fromUTF8("No se pudo escribir backup_manifest.json.");
        return false;
    }

    outReport.backupDirectory = targetDir;
    outReport.manifestFile = manifestFile;
    outError.clear();
    return outReport.failedFileCount == 0;
}
} // namespace omnitube
