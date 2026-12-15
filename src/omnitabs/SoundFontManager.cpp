#include "omnitabs/SoundFontManager.h"
#include "omnitabs/ScoreImporter.h"

#include <algorithm>
#include <cstring>

namespace omnitube::omnitabs
{
namespace
{
uint32_t readU32LE(const uint8_t* p) noexcept
{
    return static_cast<uint32_t>(p[0])
         | (static_cast<uint32_t>(p[1]) << 8)
         | (static_cast<uint32_t>(p[2]) << 16)
         | (static_cast<uint32_t>(p[3]) << 24);
}
} // namespace

SoundFontManager::SoundFontManager(const AppPaths& paths, const juce::File& assetsDir)
    : appPaths(paths),
      bundledAssetsDir(assetsDir)
{
    loadConfig();
    refreshCatalog();
}

void SoundFontManager::setBundledAssetsDir(const juce::File& dir)
{
    bundledAssetsDir = dir;
    refreshCatalog();
}

juce::File SoundFontManager::getUserSoundFontsDir() const
{
    return appPaths.getOmniTabsDir().getChildFile("soundfonts");
}

juce::File SoundFontManager::getConfigFile() const
{
    return appPaths.getOmniTabsDir().getChildFile("soundfonts.json");
}

bool SoundFontManager::inspectSoundFontHeader(const juce::File& file,
                                              int& outPresetCount,
                                              int& outSampleCount,
                                              juce::String& outError)
{
    outPresetCount = 0;
    outSampleCount = 0;
    outError.clear();

    if (!file.existsAsFile())
    {
        outError = juce::String::fromUTF8("El archivo SoundFont no existe.");
        return false;
    }

    const auto ext = file.getFileExtension().toLowerCase();
    if (ext != ".sf2" && ext != ".sf3")
    {
        outError = juce::String::fromUTF8("Formato no soportado. Usa archivos .sf2 o .sf3.");
        return false;
    }

    const int64_t fileSize = file.getSize();
    if (fileSize < 24)
    {
        outError = juce::String::fromUTF8("Archivo SoundFont demasiado pequeño o truncado.");
        return false;
    }
    if (fileSize > kMaxSoundFontBytes)
    {
        outError = juce::String::fromUTF8("El archivo SoundFont supera el límite de seguridad de 512 MB.");
        return false;
    }

    juce::FileInputStream stream(file);
    if (!stream.openedOk())
    {
        outError = juce::String::fromUTF8("No se pudo abrir el SoundFont en modo lectura.");
        return false;
    }

    uint8_t header[12] {};
    if (stream.read(header, 12) != 12)
    {
        outError = juce::String::fromUTF8("No se pudo leer la cabecera RIFF.");
        return false;
    }

    if (std::memcmp(header, "RIFF", 4) != 0 || std::memcmp(header + 8, "sfbk", 4) != 0)
    {
        outError = juce::String::fromUTF8("Cabecera SoundFont inválida (se esperaba RIFF/sfbk).");
        return false;
    }

    // Walk top-level RIFF chunks safely to find LIST/pdta -> phdr & shdr
    int64_t pos = 12;
    while (pos + 8 <= fileSize)
    {
        stream.setPosition(pos);
        uint8_t chunkHdr[8] {};
        if (stream.read(chunkHdr, 8) != 8)
            break;

        const uint32_t chunkSize = readU32LE(chunkHdr + 4);
        const int64_t paddedSize = static_cast<int64_t>(chunkSize) + (chunkSize & 1u);
        const int64_t nextPos = pos + 8 + paddedSize;

        if (std::memcmp(chunkHdr, "LIST", 4) == 0 && chunkSize >= 4)
        {
            uint8_t listType[4] {};
            if (stream.read(listType, 4) == 4 && std::memcmp(listType, "pdta", 4) == 0)
            {
                int64_t subPos = pos + 12;
                const int64_t listEnd = std::min(fileSize, nextPos);
                while (subPos + 8 <= listEnd)
                {
                    stream.setPosition(subPos);
                    uint8_t subHdr[8] {};
                    if (stream.read(subHdr, 8) != 8)
                        break;
                    const uint32_t subSize = readU32LE(subHdr + 4);
                    if (std::memcmp(subHdr, "phdr", 4) == 0)
                        outPresetCount = std::max(0, static_cast<int>(subSize / 38u) - 1);
                    else if (std::memcmp(subHdr, "shdr", 4) == 0)
                        outSampleCount = std::max(0, static_cast<int>(subSize / 46u) - 1);

                    subPos += 8 + static_cast<int64_t>(subSize) + (subSize & 1u);
                }
            }
        }

        if (nextPos <= pos || nextPos > fileSize)
            break;
        pos = nextPos;
    }

    return true;
}

void SoundFontManager::refreshCatalog()
{
    catalog.clear();

    const auto sfDir = bundledAssetsDir.getChildFile("vendor").getChildFile("soundfont");

    auto addBuiltInIfPresent = [&](const juce::String& id,
                                   const juce::String& name,
                                   const juce::String& tier,
                                   const juce::String& format,
                                   const juce::String& license,
                                   const juce::String& origin,
                                   const juce::String& filename,
                                   int defaultPresets,
                                   int defaultSamples)
    {
        const auto file = sfDir.getChildFile(filename);
        if (!file.existsAsFile())
            return;

        SoundFontDescriptor d;
        d.id = id;
        d.displayName = name;
        d.tier = tier;
        d.format = format;
        d.license = license;
        d.origin = origin;
        d.file = file;
        d.builtIn = true;
        d.available = true;
        d.sizeBytes = file.getSize();
        d.presetCount = defaultPresets;
        d.sampleCount = defaultSamples;

        int p = 0, s = 0;
        juce::String err;
        if (inspectSoundFontHeader(d.file, p, s, err) && p > 0)
        {
            d.presetCount = p;
            d.sampleCount = s;
        }
        catalog.push_back(std::move(d));
    };

    addBuiltInIfPresent("fluidr3_gm",
                        "FluidR3 GM Stereo HQ (Realista)",
                        "Calidad HQ",
                        "sf2",
                        "MIT",
                        "Frank Wen / pianobooster/fluid-soundfont v3.1",
                        "FluidR3_GM.sf2",
                        189,
                        2360);

    addBuiltInIfPresent("ms_basic",
                        "MS Basic (MuseScore 4 GM)",
                        "Calidad",
                        "sf3",
                        "MIT",
                        "musescore/MuseScore (share/sound/MS Basic.sf3)",
                        "MS_Basic.sf3",
                        309,
                        2194);

    addBuiltInIfPresent("fluidr3mono",
                        "FluidR3Mono GM",
                        "Equilibrado",
                        "sf3",
                        "MIT",
                        "Frank Wen / Michael Cowgill / MuseScore",
                        "FluidR3Mono_GM.sf3",
                        197,
                        1186);

    addBuiltInIfPresent("sonivox",
                        "Sonivox GM (Ligero Offline)",
                        "Ligero",
                        "sf2",
                        "Apache-2.0",
                        "@coderline/alphatab 1.9.0",
                        "sonivox.sf2",
                        132,
                        182);

    // Scan user-imported SF2/SF3 banks
    const auto userDir = getUserSoundFontsDir();
    if (userDir.isDirectory())
    {
        for (const auto& entry : juce::RangedDirectoryIterator(userDir, false, "*.sf2;*.sf3", juce::File::findFiles))
        {
            const auto f = entry.getFile();
            int p = 0, s = 0;
            juce::String err;
            if (!inspectSoundFontHeader(f, p, s, err))
                continue;

            SoundFontDescriptor d;
            d.id = "user_" + f.getFileNameWithoutExtension();
            d.displayName = f.getFileNameWithoutExtension() + " (Local)";
            d.tier = "Usuario";
            d.format = f.getFileExtension().substring(1).toLowerCase();
            d.license = juce::String::fromUTF8("Importado por el usuario (verificar licencia local)");
            d.origin = f.getFullPathName();
            d.file = f;
            d.sizeBytes = f.getSize();
            d.presetCount = p;
            d.sampleCount = s;
            d.builtIn = false;
            d.available = true;
            catalog.push_back(std::move(d));
        }
    }

    // Ensure activeId points to an available bank (prefer fluidr3_gm -> ms_basic -> fluidr3mono -> sonivox)
    auto isAvail = [&](const juce::String& id)
    {
        for (const auto& d : catalog)
            if (d.id == id && d.available)
                return true;
        return false;
    };

    if (activeId.isEmpty() || !isAvail(activeId))
    {
        if (isAvail("fluidr3_gm")) activeId = "fluidr3_gm";
        else if (isAvail("ms_basic")) activeId = "ms_basic";
        else if (isAvail("fluidr3mono")) activeId = "fluidr3mono";
        else if (isAvail("sonivox")) activeId = "sonivox";
        else if (!catalog.empty()) activeId = catalog.front().id;
    }
}

SoundFontDescriptor SoundFontManager::getActiveSoundFont() const
{
    for (const auto& d : catalog)
        if (d.id == activeId && d.available)
            return d;

    for (const auto& d : catalog)
        if (d.id == "fluidr3_gm" && d.available)
            return d;

    for (const auto& d : catalog)
        if (d.id == "sonivox" && d.available)
            return d;

    return catalog.empty() ? SoundFontDescriptor{} : catalog.front();
}

bool SoundFontManager::setActiveSoundFontById(const juce::String& id)
{
    for (const auto& d : catalog)
    {
        if (d.id == id && d.available)
        {
            previousValidId = activeId;
            activeId = id;
            return saveConfig();
        }
    }
    return false;
}

bool SoundFontManager::fallbackToSafeOfflineBank()
{
    if (previousValidId.isNotEmpty() && previousValidId != activeId)
    {
        if (setActiveSoundFontById(previousValidId))
            return true;
    }
    if (setActiveSoundFontById("fluidr3_gm"))
        return true;
    if (setActiveSoundFontById("ms_basic"))
        return true;
    if (setActiveSoundFontById("fluidr3mono"))
        return true;
    return setActiveSoundFontById("sonivox");
}

SoundFontImportResult SoundFontManager::importLocalSoundFont(const juce::File& sourceFile)
{
    SoundFontImportResult res;
    int presets = 0, samples = 0;
    if (!inspectSoundFontHeader(sourceFile, presets, samples, res.errorMessage))
        return res;

    const auto userDir = getUserSoundFontsDir();
    if (!userDir.isDirectory() && !userDir.createDirectory())
    {
        res.errorMessage = juce::String::fromUTF8("No se pudo crear el directorio local de SoundFonts.");
        return res;
    }

    const auto sha = ScoreImporter::computeFileSha256Hex(sourceFile);
    const auto ext = sourceFile.getFileExtension().toLowerCase();
    juce::String slug;
    const auto base = sourceFile.getFileNameWithoutExtension();
    for (int i = 0; i < base.length() && slug.length() < 40; ++i)
    {
        const auto c = base[i];
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_')
            slug += c;
        else if (c == ' ')
            slug += '_';
    }
    if (slug.isEmpty())
        slug = "soundfont";

    const auto destName = slug + "_" + sha.substring(0, 8) + ext;
    const auto destFile = userDir.getChildFile(destName);
    const auto tmpFile = userDir.getChildFile(destName + ".tmp");

    if (!sourceFile.copyFileTo(tmpFile))
    {
        res.errorMessage = juce::String::fromUTF8("Error copiando el archivo SoundFont al almacén local.");
        return res;
    }
    if (!tmpFile.moveFileTo(destFile))
    {
        tmpFile.deleteFile();
        res.errorMessage = juce::String::fromUTF8("Error confirmando el archivo SoundFont importado.");
        return res;
    }

    refreshCatalog();
    const auto importedId = "user_" + destFile.getFileNameWithoutExtension();
    setActiveSoundFontById(importedId);

    for (const auto& d : catalog)
    {
        if (d.id == importedId)
        {
            res.descriptor = d;
            res.descriptor.sha256Hex = sha;
            res.ok = true;
            return res;
        }
    }

    res.errorMessage = juce::String::fromUTF8("SoundFont importado pero no indexado en el catálogo.");
    return res;
}

bool SoundFontManager::removeUserSoundFont(const juce::String& id)
{
    for (const auto& d : catalog)
    {
        if (d.id == id && !d.builtIn && d.file.existsAsFile())
        {
            const auto userDirPath = getUserSoundFontsDir().getFullPathName();
            if (d.file.getFullPathName().startsWithIgnoreCase(userDirPath))
            {
                d.file.deleteFile();
                if (activeId == id)
                    activeId.clear();
                refreshCatalog();
                return saveConfig();
            }
        }
    }
    return false;
}

void SoundFontManager::loadConfig()
{
    const auto f = getConfigFile();
    if (!f.existsAsFile())
        return;

    juce::var parsed;
    if (juce::JSON::parse(f.loadFileAsString(), parsed).failed())
        return;

    if (auto* obj = parsed.getDynamicObject())
        activeId = obj->getProperty("activeSoundFontId").toString().trim();
}

bool SoundFontManager::saveConfig() const
{
    if (!appPaths.ensureUserDirectoriesExist())
        return false;

    auto obj = std::make_unique<juce::DynamicObject>();
    obj->setProperty("schemaVersion", kSchemaVersion);
    obj->setProperty("activeSoundFontId", activeId);

    const auto target = getConfigFile();
    const auto tmp = target.getParentDirectory().getChildFile(target.getFileName() + ".tmp");
    if (!tmp.replaceWithText(juce::JSON::toString(juce::var(obj.release()), false)))
        return false;
    if (!tmp.moveFileTo(target))
    {
        tmp.deleteFile();
        return false;
    }
    return true;
}

} // namespace omnitube::omnitabs
