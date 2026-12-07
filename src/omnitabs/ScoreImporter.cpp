#include "omnitabs/ScoreImporter.h"

#include <juce_cryptography/juce_cryptography.h>
#include <algorithm>
#include <cmath>

namespace omnitube::omnitabs
{
namespace
{
juce::String normalizeExt(const juce::String& raw)
{
    auto ext = raw.trim().toLowerCase();
    if (ext.startsWithChar('.'))
        ext = ext.substring(1);
    return ext;
}

bool containsDisallowedXmlConstructs(const juce::String& xmlText)
{
    const auto upper = xmlText.toUpperCase();
    if (upper.contains("<!ENTITY"))
        return true;
    // Allow standard MusicXML DOCTYPE public declaration without internal subset '[',
    // block any DOCTYPE containing internal entity declarations '[' or SYSTEM file/http URLs.
    const int doctypePos = upper.indexOf("<!DOCTYPE");
    if (doctypePos >= 0)
    {
        const int closePos = upper.indexOfChar(doctypePos, '>');
        const auto slice = closePos > doctypePos ? upper.substring(doctypePos, closePos) : upper.substring(doctypePos);
        if (slice.containsChar('[') || slice.contains("FILE://") || slice.contains("SYSTEM \"FILE:"))
            return true;
    }
    return false;
}

bool isZipPathSafe(const juce::String& entryName)
{
    if (entryName.isEmpty())
        return false;
    if (entryName.startsWithChar('/') || entryName.startsWithChar('\\'))
        return false;
    if (entryName.contains(":"))
        return false;
    auto normalized = entryName.replaceCharacter('\\', '/');
    auto tokens = juce::StringArray::fromTokens(normalized, "/", "");
    for (const auto& t : tokens)
    {
        if (t == "..")
            return false;
    }
    return true;
}

void parseMusicXmlMetadata(const juce::String& xmlText, ScoreMetadata& outMeta)
{
    std::unique_ptr<juce::XmlElement> doc(juce::XmlDocument::parse(xmlText));
    if (doc == nullptr)
        return;

    if (auto* work = doc->getChildByName("work"))
    {
        if (auto* wt = work->getChildByName("work-title"))
            outMeta.title = wt->getAllSubText().trim();
    }
    if (outMeta.title.isEmpty())
    {
        if (auto* mt = doc->getChildByName("movement-title"))
            outMeta.title = mt->getAllSubText().trim();
    }

    if (auto* ident = doc->getChildByName("identification"))
    {
        for (auto* child : ident->getChildWithTagNameIterator("creator"))
        {
            const auto type = child->getStringAttribute("type").toLowerCase();
            const auto val = child->getAllSubText().trim();
            if (val.isNotEmpty() && (type == "composer" || type == "artist" || outMeta.artist.isEmpty()))
                outMeta.artist = val;
        }
    }

    if (auto* partList = doc->getChildByName("part-list"))
    {
        for (auto* sp : partList->getChildWithTagNameIterator("score-part"))
        {
            if (auto* pn = sp->getChildByName("part-name"))
            {
                const auto name = pn->getAllSubText().trim();
                if (name.isNotEmpty())
                    outMeta.trackNames.push_back(name);
            }
        }
    }

    int maxBars = 0;
    for (auto* part : doc->getChildWithTagNameIterator("part"))
    {
        int bars = 0;
        for (auto* m : part->getChildWithTagNameIterator("measure"))
        {
            ++bars;
            if (bars == 1)
            {
                for (auto* dir : m->getChildWithTagNameIterator("direction"))
                {
                    if (auto* sound = dir->getChildByName("sound"))
                    {
                        const double t = sound->getDoubleAttribute("tempo", 0.0);
                        if (t >= 20.0 && t <= 400.0)
                            outMeta.initialTempoBpm = t;
                    }
                }
            }
        }
        maxBars = std::max(maxBars, bars);
    }
    outMeta.barCount = maxBars;
}

void parseGpifMetadata(const juce::String& gpifXml, ScoreMetadata& outMeta)
{
    std::unique_ptr<juce::XmlElement> doc(juce::XmlDocument::parse(gpifXml));
    if (doc == nullptr)
        return;

    if (auto* score = doc->getChildByName("Score"))
    {
        if (auto* t = score->getChildByName("Title"))
            outMeta.title = t->getAllSubText().trim();
        if (auto* a = score->getChildByName("Artist"))
            outMeta.artist = a->getAllSubText().trim();
        if (auto* al = score->getChildByName("Album"))
            outMeta.album = al->getAllSubText().trim();
    }

    if (auto* tracks = doc->getChildByName("Tracks"))
    {
        for (auto* tr : tracks->getChildWithTagNameIterator("Track"))
        {
            if (auto* n = tr->getChildByName("Name"))
            {
                const auto name = n->getAllSubText().trim();
                if (name.isNotEmpty())
                    outMeta.trackNames.push_back(name);
            }
        }
    }

    if (auto* masterBars = doc->getChildByName("MasterBars"))
    {
        int count = 0;
        for (auto* mb : masterBars->getChildWithTagNameIterator("MasterBar"))
        {
            (void)mb;
            ++count;
        }
        outMeta.barCount = count;
    }
}

juce::String sanitizeFileSlug(const juce::String& raw)
{
    juce::String out;
    for (int i = 0; i < raw.length(); ++i)
    {
        const auto ch = raw[i];
        if ((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') ||
            (ch >= '0' && ch <= '9') || ch == '-' || ch == '_')
        {
            out += ch;
        }
        else if (ch == ' ')
        {
            out += '_';
        }
    }
    if (out.length() > 48)
        out = out.substring(0, 48);
    if (out.isEmpty())
        out = "score";
    return out;
}
} // namespace

bool ScoreImporter::isSupportedExtension(const juce::String& extensionWithOrWithoutDot)
{
    const auto ext = normalizeExt(extensionWithOrWithoutDot);
    return ext == "gp" || ext == "gpx" || ext == "gp5" || ext == "gp4" || ext == "gp3"
        || ext == "musicxml" || ext == "xml" || ext == "mxl";
}

juce::StringArray ScoreImporter::getSupportedExtensions()
{
    return { "gp", "gpx", "gp5", "gp4", "gp3", "musicxml", "xml", "mxl" };
}

juce::String ScoreImporter::computeFileSha256Hex(const juce::File& file)
{
    if (!file.existsAsFile())
        return {};

    juce::FileInputStream stream(file);
    if (!stream.openedOk())
        return {};

    return juce::SHA256(stream).toHexString().toLowerCase();
}

bool ScoreImporter::validateScoreFile(const juce::File& sourceFile,
                                      ScoreMetadata& outMetadata,
                                      juce::String& outError)
{
    outMetadata = {};
    outError.clear();

    if (!sourceFile.existsAsFile())
    {
        outError = juce::String::fromUTF8("El archivo de partitura no existe.");
        return false;
    }

    const auto ext = normalizeExt(sourceFile.getFileExtension());
    if (!isSupportedExtension(ext))
    {
        outError = juce::String::fromUTF8("Extensión no soportada (.") + ext
                   + juce::String::fromUTF8("). Formatos válidos: .gp, .gpx, .gp5, .gp4, .gp3, .musicxml, .xml, .mxl.");
        return false;
    }

    const int64_t fileSize = sourceFile.getSize();
    if (fileSize <= 0)
    {
        outError = juce::String::fromUTF8("El archivo de partitura está vacío.");
        return false;
    }
    if (fileSize > kMaxScoreFileBytes)
    {
        outError = juce::String::fromUTF8("El archivo supera el límite de seguridad de 32 MB.");
        return false;
    }

    outMetadata.format = ext;
    outMetadata.fileSizeBytes = fileSize;
    outMetadata.sha256Hex = computeFileSha256Hex(sourceFile);
    outMetadata.title = sourceFile.getFileNameWithoutExtension().trim();

    if (ext == "musicxml" || ext == "xml")
    {
        const auto text = sourceFile.loadFileAsString();
        if (containsDisallowedXmlConstructs(text))
        {
            outError = juce::String::fromUTF8("Archivo XML rechazado por contener declaraciones de entidad (XXE) no permitidas.");
            return false;
        }
        std::unique_ptr<juce::XmlElement> parsed(juce::XmlDocument::parse(text));
        if (parsed == nullptr)
        {
            outError = juce::String::fromUTF8("Archivo MusicXML/XML corrupto o mal formado.");
            return false;
        }
        parseMusicXmlMetadata(text, outMetadata);
    }
    else if (ext == "gp" || ext == "mxl")
    {
        juce::ZipFile zip(sourceFile);
        const int numEntries = zip.getNumEntries();
        if (numEntries <= 0)
        {
            outError = juce::String::fromUTF8("Archivo comprimido (.gp/.mxl) inválido o vacío.");
            return false;
        }
        if (numEntries > kMaxZipEntries)
        {
            outError = juce::String::fromUTF8("Archivo ZIP rechazado por exceder el máximo de entradas permitidas.");
            return false;
        }

        int64_t totalUncompressed = 0;
        for (int i = 0; i < numEntries; ++i)
        {
            const auto* entry = zip.getEntry(i);
            if (entry == nullptr)
                continue;

            if (!isZipPathSafe(entry->filename))
            {
                outError = juce::String::fromUTF8("Archivo ZIP rechazado por ruta insegura (path traversal).");
                return false;
            }

            if (entry->uncompressedSize < 0 || entry->uncompressedSize > kMaxZipUncompressedBytes)
            {
                outError = juce::String::fromUTF8("Archivo ZIP rechazado por tamaño descomprimido excesivo (protección ZIP-bomb).");
                return false;
            }

            totalUncompressed += entry->uncompressedSize;
            if (totalUncompressed > kMaxZipUncompressedBytes)
            {
                outError = juce::String::fromUTF8("Archivo ZIP rechazado por superar el límite descomprimido de 64 MB.");
                return false;
            }

            const auto lowerName = entry->filename.toLowerCase();
            if (ext == "gp" && lowerName.endsWith("score.gpif"))
            {
                std::unique_ptr<juce::InputStream> s(zip.createStreamForEntry(i));
                if (s != nullptr)
                {
                    const auto gpifText = s->readEntireStreamAsString();
                    if (containsDisallowedXmlConstructs(gpifText))
                    {
                        outError = juce::String::fromUTF8("Archivo .gp rechazado por declaraciones XXE en score.gpif.");
                        return false;
                    }
                    parseGpifMetadata(gpifText, outMetadata);
                }
            }
            else if (ext == "mxl" && (lowerName.endsWith(".xml") || lowerName.endsWith(".musicxml"))
                     && !lowerName.contains("meta-inf/"))
            {
                std::unique_ptr<juce::InputStream> s(zip.createStreamForEntry(i));
                if (s != nullptr)
                {
                    const auto mxlText = s->readEntireStreamAsString();
                    if (containsDisallowedXmlConstructs(mxlText))
                    {
                        outError = juce::String::fromUTF8("Archivo .mxl rechazado por declaraciones XXE.");
                        return false;
                    }
                    parseMusicXmlMetadata(mxlText, outMetadata);
                }
            }
        }
    }
    else
    {
        // Binary GP3 / GP4 / GP5 / GPX header sanity check
        juce::FileInputStream stream(sourceFile);
        if (!stream.openedOk())
        {
            outError = juce::String::fromUTF8("No se pudo abrir el archivo de partitura en modo lectura.");
            return false;
        }
        char header[32] {};
        const int readBytes = stream.read(header, static_cast<int>(sizeof(header)));
        if (readBytes < 4)
        {
            outError = juce::String::fromUTF8("Archivo Guitar Pro truncado o demasiado pequeño.");
            return false;
        }
        if (ext == "gpx")
        {
            // GPX starts with "BCFS" or "BCFZ"
            const juce::String magic(header, 4);
            if (magic != "BCFS" && magic != "BCFZ")
            {
                outError = juce::String::fromUTF8("Cabecera .gpx no reconocida (se esperaba BCFS/BCFZ).");
                return false;
            }
        }
        else
        {
            // GP3/GP4/GP5 starts with length-prefixed "FICHIER GUITAR PRO"
            const juce::String headerStr(header, static_cast<size_t>(readBytes));
            if (!headerStr.containsIgnoreCase("FICHIER GUITAR PRO"))
            {
                outError = juce::String::fromUTF8("Cabecera Guitar Pro (.gp3/.gp4/.gp5) no reconocida.");
                return false;
            }
        }
    }

    if (outMetadata.title.isEmpty())
        outMetadata.title = sourceFile.getFileNameWithoutExtension().trim();

    return true;
}

ScoreImportResult ScoreImporter::importScoreFile(const juce::File& sourceFile,
                                                 const juce::File& managedScoresDir)
{
    ScoreImportResult result;
    result.originalSourcePath = sourceFile.getFullPathName();

    if (!validateScoreFile(sourceFile, result.metadata, result.errorMessage))
        return result;

    if (!managedScoresDir.isDirectory() && !managedScoresDir.createDirectory())
    {
        result.errorMessage = juce::String::fromUTF8("No se pudo crear el directorio gestionado de partituras.");
        return result;
    }

    const auto hashPrefix = result.metadata.sha256Hex.substring(0, 12);
    const auto slug = sanitizeFileSlug(result.metadata.title);
    const auto destName = slug + "_" + hashPrefix + "." + result.metadata.format;
    const auto destFile = managedScoresDir.getChildFile(destName);

    // Copy to temp file then atomic rename, leaving source strictly untouched
    const auto tempFile = managedScoresDir.getChildFile(destName + ".tmp");
    if (!sourceFile.copyFileTo(tempFile))
    {
        result.errorMessage = juce::String::fromUTF8("Error al copiar la partitura al almacén interno de OmniTabs.");
        return result;
    }

    if (!tempFile.moveFileTo(destFile))
    {
        tempFile.deleteFile();
        result.errorMessage = juce::String::fromUTF8("Error al confirmar la copia atómica de la partitura.");
        return result;
    }

    result.managedScoreFile = destFile;
    result.ok = true;
    return result;
}

} // namespace omnitube::omnitabs
