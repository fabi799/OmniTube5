#include "ai/StemSetManager.h"
#include "core/RecoveryJournal.h"

#include <algorithm>
#include <cmath>

namespace omnitube::ai
{
namespace
{
juce::String sanitizeKey(const juce::String& raw)
{
    juce::String out;
    for (int i = 0; i < raw.length() && out.length() < 64; ++i)
    {
        const auto c = raw[i];
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
            (c >= '0' && c <= '9') || c == '-' || c == '_')
            out += c;
    }
    return out.isEmpty() ? "stemset" : out.toLowerCase();
}
} // namespace

StemSetManager::StemSetManager(const AppPaths& paths, const juce::File& customAiRootDir)
    : appPaths(paths), customAiRoot(customAiRootDir)
{
}

void StemSetManager::setCustomAiRootDir(const juce::File& customDir)
{
    customAiRoot = customDir;
}

juce::File StemSetManager::getStemCacheDir(const juce::String& cacheKey) const
{
    const auto base = (customAiRoot != juce::File() && customAiRoot.getFullPathName().trim().isNotEmpty())
                          ? customAiRoot
                          : appPaths.getDefaultAiRootDir();
    return base.getChildFile("cache").getChildFile("stems").getChildFile(sanitizeKey(cacheKey));
}

juce::File StemSetManager::getSongStemSetFile(const juce::String& songId) const
{
    return appPaths.getOmniTabsDir().getChildFile("stems").getChildFile(sanitizeKey(songId) + ".stemset.json");
}

juce::String StemSetManager::stemDisplayLabel(const juce::String& stemName)
{
    const auto lower = stemName.trim().toLowerCase();
    if (lower == "guitar") return "Guitarra (IA)";
    if (lower == "bass")   return "Bajo (IA)";
    if (lower == "drums")  return juce::String::fromUTF8("Batería (IA)");
    if (lower == "vocals") return "Voz (IA)";
    if (lower == "piano")  return "Piano (IA)";
    if (lower == "other")  return "Otros (IA)";
    return stemName + " (IA)";
}

bool StemSetManager::validateStemSetFiles(StemSetRecord& inOutRecord, juce::String& outError)
{
    if (inOutRecord.stems.empty())
    {
        outError = "StemSet vacio (0 pistas).";
        return false;
    }

    juce::AudioFormatManager fm;
    fm.registerBasicFormats();

    double expectedSr = 0.0;
    int64_t expectedFrames = -1;
    int expectedChannels = 0;

    for (auto& st : inOutRecord.stems)
    {
        const juce::File f(st.filePath);
        if (!f.existsAsFile() || f.getSize() <= 0)
        {
            outError = "Archivo de stem faltante o vacio: " + st.filePath;
            return false;
        }

        std::unique_ptr<juce::AudioFormatReader> reader(fm.createReaderFor(f));
        if (reader == nullptr)
        {
            outError = "Formato de audio invalido en stem: " + f.getFileName();
            return false;
        }

        st.sampleRate = reader->sampleRate;
        st.numFrames = static_cast<int64_t>(reader->lengthInSamples);
        st.numChannels = static_cast<int>(reader->numChannels);
        if (st.displayName.isEmpty())
            st.displayName = stemDisplayLabel(st.name);

        if (st.sampleRate <= 0.0 || st.numFrames <= 0 || st.numChannels <= 0)
        {
            outError = "Metadatos de audio invalidos en stem: " + f.getFileName();
            return false;
        }

        if (expectedFrames < 0)
        {
            expectedSr = st.sampleRate;
            expectedFrames = st.numFrames;
            expectedChannels = st.numChannels;
        }
        else
        {
            if (std::abs(st.sampleRate - expectedSr) > 1.0)
            {
                outError = "Frecuencia de muestreo inconsistente en stem " + st.name;
                return false;
            }
            if (st.numFrames != expectedFrames)
            {
                outError = "Longitud de frames inconsistente en stem " + st.name
                           + " (" + juce::String(st.numFrames) + " vs " + juce::String(expectedFrames) + ").";
                return false;
            }
        }

        // Stream-validate finite samples & compute RMS/Peak without loading giant files all at once
        constexpr int kChunk = 16384;
        juce::AudioBuffer<float> buf(st.numChannels, kChunk);
        double sumSq = 0.0;
        double peak = 0.0;
        int64_t pos = 0;
        st.allFinite = true;
        while (pos < st.numFrames)
        {
            const int toRead = static_cast<int>(std::min<int64_t>(kChunk, st.numFrames - pos));
            if (!reader->read(&buf, 0, toRead, pos, true, true))
            {
                outError = "Error leyendo muestras del stem " + st.name;
                return false;
            }
            for (int ch = 0; ch < st.numChannels; ++ch)
            {
                const float* ptr = buf.getReadPointer(ch);
                for (int i = 0; i < toRead; ++i)
                {
                    const float v = ptr[i];
                    if (!std::isfinite(v))
                    {
                        st.allFinite = false;
                        outError = "Muestras NaN/Inf detectadas en stem " + st.name;
                        return false;
                    }
                    const double av = std::abs(static_cast<double>(v));
                    if (av > peak) peak = av;
                    sumSq += static_cast<double>(v) * static_cast<double>(v);
                }
            }
            pos += toRead;
        }

        const double denom = std::max(1.0, static_cast<double>(st.numFrames) * static_cast<double>(st.numChannels));
        const double rms = std::sqrt(sumSq / denom);
        st.rmsDb = (rms > 1e-9) ? (20.0 * std::log10(rms)) : -100.0;
        st.peakDb = (peak > 1e-9) ? (20.0 * std::log10(peak)) : -100.0;
    }

    inOutRecord.sampleRate = expectedSr;
    inOutRecord.numFrames = expectedFrames;
    inOutRecord.numChannels = expectedChannels;
    return true;
}

bool StemSetManager::computeRecompositionErrorDb(const juce::File& originalAudio,
                                                 const StemSetRecord& record,
                                                 double& outErrorDb,
                                                 juce::String& outError)
{
    juce::AudioFormatManager fm;
    fm.registerBasicFormats();

    std::unique_ptr<juce::AudioFormatReader> origReader(fm.createReaderFor(originalAudio));
    if (origReader == nullptr)
    {
        outError = "No se pudo abrir audio original para medir recomposicion.";
        return false;
    }

    std::vector<std::unique_ptr<juce::AudioFormatReader>> stemReaders;
    for (const auto& st : record.stems)
    {
        std::unique_ptr<juce::AudioFormatReader> r(fm.createReaderFor(juce::File(st.filePath)));
        if (r == nullptr)
        {
            outError = "No se pudo abrir stem: " + st.filePath;
            return false;
        }
        stemReaders.push_back(std::move(r));
    }

    const int64_t totalFrames = std::min<int64_t>(static_cast<int64_t>(origReader->lengthInSamples), record.numFrames);
    if (totalFrames <= 0)
    {
        outError = "Audio sin frames validos.";
        return false;
    }

    constexpr int kChunk = 8192;
    juce::AudioBuffer<float> origBuf(2, kChunk);
    juce::AudioBuffer<float> sumBuf(2, kChunk);
    juce::AudioBuffer<float> tmpBuf(2, kChunk);

    double diffSq = 0.0;
    double origSq = 0.0;
    int64_t pos = 0;

    while (pos < totalFrames)
    {
        const int n = static_cast<int>(std::min<int64_t>(kChunk, totalFrames - pos));
        origBuf.clear();
        sumBuf.clear();

        if (!origReader->read(&origBuf, 0, n, pos, true, true))
            break;
        if (origReader->numChannels == 1)
            origBuf.copyFrom(1, 0, origBuf, 0, 0, n);

        for (auto& sr : stemReaders)
        {
            tmpBuf.clear();
            if (sr->read(&tmpBuf, 0, n, pos, true, true))
            {
                if (sr->numChannels == 1)
                    tmpBuf.copyFrom(1, 0, tmpBuf, 0, 0, n);
                sumBuf.addFrom(0, 0, tmpBuf, 0, 0, n);
                sumBuf.addFrom(1, 0, tmpBuf, 1, 0, n);
            }
        }

        for (int ch = 0; ch < 2; ++ch)
        {
            const float* o = origBuf.getReadPointer(ch);
            const float* s = sumBuf.getReadPointer(ch);
            for (int i = 0; i < n; ++i)
            {
                const double d = static_cast<double>(s[i]) - static_cast<double>(o[i]);
                diffSq += d * d;
                origSq += static_cast<double>(o[i]) * static_cast<double>(o[i]);
            }
        }
        pos += n;
    }

    const double rmsDiff = std::sqrt(diffSq / std::max(1.0, static_cast<double>(totalFrames * 2))) + 1e-12;
    const double rmsOrig = std::sqrt(origSq / std::max(1.0, static_cast<double>(totalFrames * 2))) + 1e-12;
    outErrorDb = 20.0 * std::log10(rmsDiff / rmsOrig);
    return true;
}

juce::var StemSetManager::toVar(const StemSetRecord& r)
{
    auto root = std::make_unique<juce::DynamicObject>();
    root->setProperty("schemaVersion", StemSetRecord::kCurrentSchemaVersion);
    root->setProperty("stemSetId", r.stemSetId);
    root->setProperty("songId", r.songId);
    root->setProperty("sourceAudioPath", r.sourceAudioPath);
    root->setProperty("sourceAudioSha256", r.sourceAudioSha256);
    root->setProperty("cacheKey", r.cacheKey);
    root->setProperty("modelId", r.modelId);
    root->setProperty("modelRevision", r.modelRevision);
    root->setProperty("deviceUsed", r.deviceUsed);
    root->setProperty("elapsedMs", r.elapsedMs);
    root->setProperty("rtf", r.rtf);
    root->setProperty("peakVramMb", r.peakVramMb);
    root->setProperty("sampleRate", r.sampleRate);
    root->setProperty("numFrames", r.numFrames);
    root->setProperty("numChannels", r.numChannels);
    root->setProperty("experimentalNotice", r.experimentalNotice);

    juce::Array<juce::var> arr;
    for (const auto& st : r.stems)
    {
        auto o = std::make_unique<juce::DynamicObject>();
        o->setProperty("name", st.name);
        o->setProperty("displayName", st.displayName);
        o->setProperty("filePath", st.filePath);
        o->setProperty("sampleRate", st.sampleRate);
        o->setProperty("numFrames", st.numFrames);
        o->setProperty("numChannels", st.numChannels);
        o->setProperty("rmsDb", st.rmsDb);
        o->setProperty("peakDb", st.peakDb);
        o->setProperty("allFinite", st.allFinite);
        arr.add(juce::var(o.release()));
    }
    root->setProperty("stems", arr);
    return juce::var(root.release());
}

bool StemSetManager::fromVar(const juce::var& v, StemSetRecord& outRecord, juce::String* outError)
{
    auto* root = v.getDynamicObject();
    if (root == nullptr)
    {
        if (outError != nullptr) *outError = "JSON de StemSet invalido.";
        return false;
    }

    StemSetRecord r;
    r.schemaVersion = root->hasProperty("schemaVersion")
                          ? static_cast<int>(root->getProperty("schemaVersion"))
                          : StemSetRecord::kCurrentSchemaVersion;
    r.stemSetId = root->getProperty("stemSetId").toString();
    r.songId = root->getProperty("songId").toString();
    r.sourceAudioPath = root->getProperty("sourceAudioPath").toString();
    r.sourceAudioSha256 = root->getProperty("sourceAudioSha256").toString();
    r.cacheKey = root->getProperty("cacheKey").toString();
    r.modelId = root->getProperty("modelId").toString();
    r.modelRevision = root->getProperty("modelRevision").toString();
    r.deviceUsed = root->getProperty("deviceUsed").toString();
    r.elapsedMs = static_cast<double>(root->getProperty("elapsedMs"));
    r.rtf = static_cast<double>(root->getProperty("rtf"));
    r.peakVramMb = static_cast<double>(root->getProperty("peakVramMb"));
    r.sampleRate = static_cast<double>(root->getProperty("sampleRate"));
    r.numFrames = static_cast<int64_t>(root->getProperty("numFrames"));
    r.numChannels = static_cast<int>(root->getProperty("numChannels"));
    const auto notice = root->getProperty("experimentalNotice").toString();
    if (notice.isNotEmpty())
        r.experimentalNotice = notice;

    if (auto* arr = root->getProperty("stems").getArray())
    {
        for (const auto& item : *arr)
        {
            auto* o = item.getDynamicObject();
            if (o == nullptr) continue;
            StemTrackInfo st;
            st.name = o->getProperty("name").toString();
            st.displayName = o->getProperty("displayName").toString();
            st.filePath = o->getProperty("filePath").toString();
            st.sampleRate = static_cast<double>(o->getProperty("sampleRate"));
            st.numFrames = static_cast<int64_t>(o->getProperty("numFrames"));
            st.numChannels = static_cast<int>(o->getProperty("numChannels"));
            st.rmsDb = static_cast<double>(o->getProperty("rmsDb"));
            st.peakDb = static_cast<double>(o->getProperty("peakDb"));
            st.allFinite = o->hasProperty("allFinite") ? static_cast<bool>(o->getProperty("allFinite")) : true;
            r.stems.push_back(std::move(st));
        }
    }

    outRecord = std::move(r);
    return true;
}

bool StemSetManager::saveToCacheAndSong(const StemSetRecord& record) const
{
    const auto json = juce::JSON::toString(toVar(record), false);
    bool ok = true;

    if (record.cacheKey.isNotEmpty())
    {
        const auto cacheDir = getStemCacheDir(record.cacheKey);
        if (!cacheDir.isDirectory())
            (void) cacheDir.createDirectory();
        ok = RecoveryJournal::writeAtomicTextFile(cacheDir.getChildFile("stemset.json"), json) && ok;
    }

    if (record.songId.isNotEmpty())
    {
        const auto songFile = getSongStemSetFile(record.songId);
        const auto parent = songFile.getParentDirectory();
        if (!parent.isDirectory())
            (void) parent.createDirectory();
        ok = RecoveryJournal::writeAtomicTextFile(songFile, json) && ok;
    }

    return ok;
}

bool StemSetManager::loadFromCache(const juce::String& cacheKey, StemSetRecord& outRecord) const
{
    if (cacheKey.isEmpty())
        return false;
    const auto f = getStemCacheDir(cacheKey).getChildFile("stemset.json");
    if (!f.existsAsFile())
        return false;
    juce::var parsed;
    if (juce::JSON::parse(f.loadFileAsString(), parsed).failed())
        return false;
    return fromVar(parsed, outRecord);
}

bool StemSetManager::loadForSong(const juce::String& songId, StemSetRecord& outRecord) const
{
    if (songId.isEmpty())
        return false;
    const auto f = getSongStemSetFile(songId);
    if (!f.existsAsFile())
        return false;
    juce::var parsed;
    if (juce::JSON::parse(f.loadFileAsString(), parsed).failed())
        return false;
    return fromVar(parsed, outRecord);
}

bool StemSetManager::removeForSong(const juce::String& songId) const
{
    if (songId.isEmpty())
        return false;
    const auto f = getSongStemSetFile(songId);
    return !f.existsAsFile() || f.deleteFile();
}

} // namespace omnitube::ai
