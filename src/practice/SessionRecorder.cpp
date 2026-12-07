#include "practice/SessionRecorder.h"
#include "core/RecoveryJournal.h"

#include <algorithm>
#include <cstring>

namespace omnitube::practice
{
namespace
{
std::unique_ptr<juce::AudioFormatWriter> createWavWriter(const juce::File& destFile,
                                                         double sampleRate,
                                                         int numChannels,
                                                         RecordingBitDepth bitDepth)
{
    if (destFile.existsAsFile())
        destFile.deleteFile();

    std::unique_ptr<juce::OutputStream> outStream = std::make_unique<juce::FileOutputStream>(destFile);
    auto* fileStream = dynamic_cast<juce::FileOutputStream*>(outStream.get());
    if (fileStream == nullptr || !fileStream->openedOk())
        return nullptr;

    juce::WavAudioFormat wavFormat;
    const auto opts = juce::AudioFormatWriterOptions()
        .withSampleRate(sampleRate)
        .withNumChannels(numChannels)
        .withBitsPerSample(bitDepth == RecordingBitDepth::float32 ? 32 : 24)
        .withSampleFormat(bitDepth == RecordingBitDepth::float32
                              ? juce::AudioFormatWriterOptions::SampleFormat::floatingPoint
                              : juce::AudioFormatWriterOptions::SampleFormat::integral);

    return wavFormat.createWriterFor(outStream, opts);
}
} // namespace

SessionRecorder::SessionRecorder(const AppPaths& paths)
    : juce::Thread("OmniTube5-SessionRecorder"),
      appPaths(paths),
      diRing(static_cast<size_t>(kFifoCapacity), 0.0f),
      wetRingL(static_cast<size_t>(kFifoCapacity), 0.0f),
      wetRingR(static_cast<size_t>(kFifoCapacity), 0.0f),
      drainDi(4096, 0.0f),
      drainWetL(4096, 0.0f),
      drainWetR(4096, 0.0f)
{
}

SessionRecorder::~SessionRecorder()
{
    stopRecordingIfActive();
}

void SessionRecorder::setAppPaths(const AppPaths& paths)
{
    if (!isRecording())
        appPaths = paths;
}

bool SessionRecorder::startRecording(double sampleRate,
                                     RecordingMode mode,
                                     RecordingBitDepth bitDepth,
                                     const juce::String& sceneName,
                                     const juce::String& guitarName,
                                     double bpm,
                                     juce::String& outError)
{
    if (isRecording())
    {
        outError = juce::String::fromUTF8("Ya hay una grabación activa.");
        return false;
    }

    if (!appPaths.ensureUserDirectoriesExist())
    {
        outError = juce::String::fromUTF8("No se pudieron crear las carpetas de grabaciones.");
        return false;
    }

    const double sr = (sampleRate > 0.0) ? sampleRate : 48000.0;
    const auto now = juce::Time::getCurrentTime();
    const juce::String takeId = "take_" + now.formatted("%Y%m%d_%H%M%S")
                              + "_" + juce::Uuid().toString().substring(0, 6);

    activeTakeDir = appPaths.getRecordingsDir().getChildFile(takeId);
    if (!activeTakeDir.createDirectory())
    {
        outError = juce::String::fromUTF8("No se pudo crear la carpeta de la toma: ") + activeTakeDir.getFullPathName();
        return false;
    }

    diWriter.reset();
    wetWriter.reset();

    const bool recDi = (mode == RecordingMode::diAndWet || mode == RecordingMode::diOnly);
    const bool recWet = (mode == RecordingMode::diAndWet || mode == RecordingMode::wetOnly);

    const auto diFile = activeTakeDir.getChildFile("take_DI.wav");
    const auto wetFile = activeTakeDir.getChildFile("take_WET.wav");

    if (recDi)
    {
        diWriter = createWavWriter(diFile, sr, 1, bitDepth);
        if (diWriter == nullptr)
        {
            outError = juce::String::fromUTF8("No se pudo abrir el archivo WAV DI para escritura.");
            return false;
        }
    }

    if (recWet)
    {
        wetWriter = createWavWriter(wetFile, sr, 2, bitDepth);
        if (wetWriter == nullptr)
        {
            diWriter.reset();
            outError = juce::String::fromUTF8("No se pudo abrir el archivo WAV Wet para escritura.");
            return false;
        }
    }

    activeRecord = RecordingTakeRecord {};
    activeRecord.takeId = takeId;
    activeRecord.createdUtc = now.toISO8601(true);
    activeRecord.diFilePath = recDi ? diFile.getFullPathName() : juce::String();
    activeRecord.wetFilePath = recWet ? wetFile.getFullPathName() : juce::String();
    activeRecord.sampleRate = sr;
    activeRecord.bitDepth = (bitDepth == RecordingBitDepth::float32) ? 32 : 24;
    activeRecord.sceneName = sceneName.isNotEmpty() ? sceneName : juce::String("Ninguna");
    activeRecord.guitarName = guitarName;
    activeRecord.bpm = bpm;

    diFifo.reset();
    wetFifo.reset();
    activeMode.store(static_cast<int>(mode), std::memory_order_relaxed);
    activeSampleRate.store(sr, std::memory_order_relaxed);
    framesPushed.store(0, std::memory_order_relaxed);
    droppedFrames.store(0, std::memory_order_relaxed);

    recordingActive.store(true, std::memory_order_release);
    startThread(juce::Thread::Priority::normal);

    outError.clear();
    return true;
}

void SessionRecorder::pushAudioFromRtThread(const float* diMono,
                                            const float* wetLeft,
                                            const float* wetRight,
                                            int numSamples) noexcept
{
    if (numSamples <= 0 || !recordingActive.load(std::memory_order_acquire))
        return;

    const auto mode = static_cast<RecordingMode>(activeMode.load(std::memory_order_relaxed));
    const bool recDi = (mode == RecordingMode::diAndWet || mode == RecordingMode::diOnly);
    const bool recWet = (mode == RecordingMode::diAndWet || mode == RecordingMode::wetOnly);

    bool anyDropped = false;

    if (recDi)
    {
        int start1 = 0, size1 = 0, start2 = 0, size2 = 0;
        diFifo.prepareToWrite(numSamples, start1, size1, start2, size2);
        const int totalCanWrite = size1 + size2;
        if (totalCanWrite < numSamples)
            anyDropped = true;

        if (size1 > 0)
        {
            if (diMono != nullptr)
                std::memcpy(diRing.data() + start1, diMono, static_cast<size_t>(size1) * sizeof(float));
            else
                std::memset(diRing.data() + start1, 0, static_cast<size_t>(size1) * sizeof(float));
        }
        if (size2 > 0)
        {
            if (diMono != nullptr)
                std::memcpy(diRing.data() + start2, diMono + size1, static_cast<size_t>(size2) * sizeof(float));
            else
                std::memset(diRing.data() + start2, 0, static_cast<size_t>(size2) * sizeof(float));
        }
        diFifo.finishedWrite(totalCanWrite);
    }

    if (recWet)
    {
        int start1 = 0, size1 = 0, start2 = 0, size2 = 0;
        wetFifo.prepareToWrite(numSamples, start1, size1, start2, size2);
        const int totalCanWrite = size1 + size2;
        if (totalCanWrite < numSamples)
            anyDropped = true;

        if (size1 > 0)
        {
            if (wetLeft != nullptr)
                std::memcpy(wetRingL.data() + start1, wetLeft, static_cast<size_t>(size1) * sizeof(float));
            else
                std::memset(wetRingL.data() + start1, 0, static_cast<size_t>(size1) * sizeof(float));

            if (wetRight != nullptr)
                std::memcpy(wetRingR.data() + start1, wetRight, static_cast<size_t>(size1) * sizeof(float));
            else if (wetLeft != nullptr)
                std::memcpy(wetRingR.data() + start1, wetLeft, static_cast<size_t>(size1) * sizeof(float));
            else
                std::memset(wetRingR.data() + start1, 0, static_cast<size_t>(size1) * sizeof(float));
        }
        if (size2 > 0)
        {
            if (wetLeft != nullptr)
                std::memcpy(wetRingL.data() + start2, wetLeft + size1, static_cast<size_t>(size2) * sizeof(float));
            else
                std::memset(wetRingL.data() + start2, 0, static_cast<size_t>(size2) * sizeof(float));

            if (wetRight != nullptr)
                std::memcpy(wetRingR.data() + start2, wetRight + size1, static_cast<size_t>(size2) * sizeof(float));
            else if (wetLeft != nullptr)
                std::memcpy(wetRingR.data() + start2, wetLeft + size1, static_cast<size_t>(size2) * sizeof(float));
            else
                std::memset(wetRingR.data() + start2, 0, static_cast<size_t>(size2) * sizeof(float));
        }
        wetFifo.finishedWrite(totalCanWrite);
    }

    framesPushed.fetch_add(static_cast<std::uint64_t>(numSamples), std::memory_order_relaxed);
    if (anyDropped)
        droppedFrames.fetch_add(static_cast<std::uint64_t>(numSamples), std::memory_order_relaxed);

    dataReadyEvent.signal();
}

void SessionRecorder::addMarker(const juce::String& label)
{
    if (!isRecording())
        return;

    const double sr = activeSampleRate.load(std::memory_order_relaxed);
    const double posSec = (sr > 0.0)
        ? (static_cast<double>(framesPushed.load(std::memory_order_relaxed)) / sr)
        : 0.0;

    TrackMarker mk;
    mk.timeSeconds = posSec;
    mk.label = label.isNotEmpty() ? label : ("M" + juce::String(static_cast<int>(activeRecord.markers.size()) + 1));
    activeRecord.markers.push_back(mk);
}

void SessionRecorder::drainFifosToWriters()
{
    if (diWriter != nullptr)
    {
        while (diFifo.getNumReady() > 0)
        {
            const int toRead = std::min(static_cast<int>(drainDi.size()), diFifo.getNumReady());
            int start1 = 0, size1 = 0, start2 = 0, size2 = 0;
            diFifo.prepareToRead(toRead, start1, size1, start2, size2);
            if (size1 > 0)
                std::memcpy(drainDi.data(), diRing.data() + start1, static_cast<size_t>(size1) * sizeof(float));
            if (size2 > 0)
                std::memcpy(drainDi.data() + size1, diRing.data() + start2, static_cast<size_t>(size2) * sizeof(float));
            diFifo.finishedRead(size1 + size2);

            const int total = size1 + size2;
            if (total > 0)
            {
                const float* channels[1] = { drainDi.data() };
                diWriter->writeFromFloatArrays(channels, 1, total);
            }
        }
    }

    if (wetWriter != nullptr)
    {
        while (wetFifo.getNumReady() > 0)
        {
            const int toRead = std::min(static_cast<int>(drainWetL.size()), wetFifo.getNumReady());
            int start1 = 0, size1 = 0, start2 = 0, size2 = 0;
            wetFifo.prepareToRead(toRead, start1, size1, start2, size2);
            if (size1 > 0)
            {
                std::memcpy(drainWetL.data(), wetRingL.data() + start1, static_cast<size_t>(size1) * sizeof(float));
                std::memcpy(drainWetR.data(), wetRingR.data() + start1, static_cast<size_t>(size1) * sizeof(float));
            }
            if (size2 > 0)
            {
                std::memcpy(drainWetL.data() + size1, wetRingL.data() + start2, static_cast<size_t>(size2) * sizeof(float));
                std::memcpy(drainWetR.data() + size1, wetRingR.data() + start2, static_cast<size_t>(size2) * sizeof(float));
            }
            wetFifo.finishedRead(size1 + size2);

            const int total = size1 + size2;
            if (total > 0)
            {
                const float* channels[2] = { drainWetL.data(), drainWetR.data() };
                wetWriter->writeFromFloatArrays(channels, 2, total);
            }
        }
    }
}

void SessionRecorder::run()
{
    while (!threadShouldExit())
    {
        drainFifosToWriters();
        if (!recordingActive.load(std::memory_order_acquire)
            && diFifo.getNumReady() == 0
            && wetFifo.getNumReady() == 0)
        {
            break;
        }
        dataReadyEvent.wait(25);
    }

    // Final flush so zero buffered samples are lost on stop or window close (§14)
    drainFifosToWriters();
    if (diWriter != nullptr)
        diWriter->flush();
    if (wetWriter != nullptr)
        wetWriter->flush();
}

bool SessionRecorder::stopRecording(RecordingTakeRecord& outRecord)
{
    if (!recordingActive.exchange(false, std::memory_order_acq_rel) && !isThreadRunning())
        return false;

    signalThreadShouldExit();
    dataReadyEvent.signal();
    stopThread(5000);

    diWriter.reset();
    wetWriter.reset();

    const double sr = activeSampleRate.load(std::memory_order_relaxed);
    activeRecord.durationSeconds = (sr > 0.0)
        ? (static_cast<double>(framesPushed.load(std::memory_order_relaxed)) / sr)
        : 0.0;

    writeTakeMetadataFile(activeTakeDir, activeRecord);
    outRecord = activeRecord;
    return true;
}

void SessionRecorder::stopRecordingIfActive()
{
    if (isRecording() || isThreadRunning())
    {
        RecordingTakeRecord discarded;
        (void) stopRecording(discarded);
    }
}

RecorderTelemetry SessionRecorder::getTelemetry() const
{
    RecorderTelemetry t;
    t.recording = recordingActive.load(std::memory_order_acquire);
    const double sr = activeSampleRate.load(std::memory_order_relaxed);
    t.recordedSeconds = (t.recording && sr > 0.0)
        ? (static_cast<double>(framesPushed.load(std::memory_order_relaxed)) / sr)
        : 0.0;
    t.droppedFrames = droppedFrames.load(std::memory_order_relaxed);
    t.activeTakeId = t.recording ? activeRecord.takeId : juce::String();
    return t;
}

void SessionRecorder::writeTakeMetadataFile(const juce::File& takeDir, const RecordingTakeRecord& record) const
{
    auto obj = std::make_unique<juce::DynamicObject>();
    obj->setProperty("schemaVersion", 1);
    obj->setProperty("takeId", record.takeId);
    obj->setProperty("createdUtc", record.createdUtc);
    obj->setProperty("diFilePath", record.diFilePath);
    obj->setProperty("wetFilePath", record.wetFilePath);
    obj->setProperty("sampleRate", record.sampleRate);
    obj->setProperty("bitDepth", record.bitDepth);
    obj->setProperty("durationSeconds", record.durationSeconds);
    obj->setProperty("sceneName", record.sceneName);
    obj->setProperty("guitarName", record.guitarName);
    obj->setProperty("bpm", record.bpm);
    obj->setProperty("notes", record.notes);

    juce::Array<juce::var> mkArr;
    for (const auto& mk : record.markers)
    {
        auto mo = std::make_unique<juce::DynamicObject>();
        mo->setProperty("timeSeconds", mk.timeSeconds);
        mo->setProperty("label", mk.label);
        mkArr.add(juce::var(mo.release()));
    }
    obj->setProperty("markers", mkArr);

    (void) RecoveryJournal::writeAtomicTextFile(takeDir.getChildFile("take_meta.json"),
                                                juce::JSON::toString(juce::var(obj.release()), false));
}

std::vector<RecordingTakeRecord> SessionRecorder::listRecordedTakes() const
{
    std::vector<RecordingTakeRecord> takes;
    const auto recDir = appPaths.getRecordingsDir();
    if (!recDir.isDirectory())
        return takes;

    const auto subdirs = recDir.findChildFiles(juce::File::findDirectories, false);
    for (const auto& dir : subdirs)
    {
        const auto metaFile = dir.getChildFile("take_meta.json");
        if (!metaFile.existsAsFile())
            continue;

        juce::var parsed;
        if (juce::JSON::parse(metaFile.loadFileAsString(), parsed).failed() || !parsed.isObject())
            continue;

        auto* obj = parsed.getDynamicObject();
        if (obj == nullptr)
            continue;

        RecordingTakeRecord r;
        r.takeId = obj->getProperty("takeId").toString();
        r.createdUtc = obj->getProperty("createdUtc").toString();
        r.diFilePath = obj->getProperty("diFilePath").toString();
        r.wetFilePath = obj->getProperty("wetFilePath").toString();
        r.sampleRate = static_cast<double>(obj->getProperty("sampleRate"));
        r.bitDepth = static_cast<int>(obj->getProperty("bitDepth"));
        r.durationSeconds = static_cast<double>(obj->getProperty("durationSeconds"));
        r.sceneName = obj->getProperty("sceneName").toString();
        r.guitarName = obj->getProperty("guitarName").toString();
        r.bpm = static_cast<double>(obj->getProperty("bpm"));
        r.notes = obj->getProperty("notes").toString();

        const auto mkVar = obj->getProperty("markers");
        if (mkVar.isArray())
        {
            for (const auto& mv : *mkVar.getArray())
            {
                if (auto* mo = mv.getDynamicObject())
                {
                    TrackMarker mk;
                    mk.timeSeconds = static_cast<double>(mo->getProperty("timeSeconds"));
                    mk.label = mo->getProperty("label").toString();
                    r.markers.push_back(mk);
                }
            }
        }

        if (r.takeId.isNotEmpty())
            takes.push_back(std::move(r));
    }

    std::sort(takes.begin(), takes.end(),
              [](const RecordingTakeRecord& a, const RecordingTakeRecord& b)
              {
                  return a.createdUtc > b.createdUtc;
              });
    return takes;
}

bool SessionRecorder::exportTakeFile(const juce::File& sourceWav,
                                     const juce::File& destWav,
                                     juce::String& outError)
{
    if (!sourceWav.existsAsFile())
    {
        outError = juce::String::fromUTF8("El archivo de grabación origen no existe.");
        return false;
    }

    if (!sourceWav.copyFileTo(destWav))
    {
        outError = juce::String::fromUTF8("No se pudo exportar la grabación a: ") + destWav.getFullPathName();
        return false;
    }

    outError.clear();
    return true;
}
} // namespace omnitube::practice
