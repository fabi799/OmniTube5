#include "practice/BackingTrackPlayer.h"
#include "core/RecoveryJournal.h"

#include <algorithm>
#include <cmath>

namespace omnitube::practice
{
namespace
{
constexpr double kMaxTrackDurationSeconds = 20.0 * 60.0; // 20 min safety cap for in-RAM decode
constexpr int kWaveformBins = 256;
} // namespace

BackingTrackPlayer::BackingTrackPlayer()
{
    formatManager.registerBasicFormats();
}

bool BackingTrackPlayer::loadAudioFile(const juce::File& file, juce::String& outError)
{
    unload();

    if (!file.existsAsFile())
    {
        outError = juce::String::fromUTF8("El archivo de audio no existe: ") + file.getFullPathName();
        return false;
    }

    std::unique_ptr<juce::AudioFormatReader> reader(formatManager.createReaderFor(file));
    if (reader == nullptr)
    {
        outError = juce::String::fromUTF8("Formato de audio no soportado o archivo ilegible: ") + file.getFileName();
        return false;
    }

    if (reader->sampleRate <= 0.0 || reader->lengthInSamples <= 0)
    {
        outError = juce::String::fromUTF8("El archivo de audio está vacío o tiene una frecuencia inválida.");
        return false;
    }

    const double durationSec = static_cast<double>(reader->lengthInSamples) / reader->sampleRate;
    if (durationSec > kMaxTrackDurationSeconds)
    {
        outError = juce::String::fromUTF8("La pista supera el límite seguro de 20 minutos para decodificación en memoria.");
        return false;
    }

    const int numSamples = static_cast<int>(reader->lengthInSamples);
    const int srcCh = static_cast<int>(reader->numChannels);
    juce::AudioBuffer<float> decoded(2, numSamples);
    decoded.clear();

    if (srcCh >= 2)
    {
        if (!reader->read(&decoded, 0, numSamples, 0, true, true))
        {
            outError = juce::String::fromUTF8("Error al decodificar los datos estéreo de la pista.");
            return false;
        }
    }
    else
    {
        juce::AudioBuffer<float> mono(1, numSamples);
        if (!reader->read(&mono, 0, numSamples, 0, true, false))
        {
            outError = juce::String::fromUTF8("Error al decodificar los datos mono de la pista.");
            return false;
        }
        decoded.copyFrom(0, 0, mono, 0, 0, numSamples);
        decoded.copyFrom(1, 0, mono, 0, 0, numSamples);
    }

    // Build 256-bin peak envelope off-RT for UI waveform display
    waveformPeaks.assign(kWaveformBins, 0.0f);
    const float* ptrL = decoded.getReadPointer(0);
    const float* ptrR = decoded.getReadPointer(1);
    float globalMax = 1.0e-6f;

    for (int bin = 0; bin < kWaveformBins; ++bin)
    {
        const int s0 = static_cast<int>((static_cast<std::int64_t>(bin) * numSamples) / kWaveformBins);
        const int s1 = std::max(s0 + 1, static_cast<int>((static_cast<std::int64_t>(bin + 1) * numSamples) / kWaveformBins));
        const int endIdx = std::min(numSamples, s1);
        float peak = 0.0f;
        for (int i = s0; i < endIdx; ++i)
        {
            const float v = std::max(std::abs(ptrL[i]), std::abs(ptrR[i]));
            if (v > peak)
                peak = v;
        }
        waveformPeaks[static_cast<size_t>(bin)] = peak;
        if (peak > globalMax)
            globalMax = peak;
    }

    for (float& p : waveformPeaks)
        p = std::clamp(p / globalMax, 0.0f, 1.0f);

    audioBuffer = std::move(decoded);
    loadedFile = file;
    sourceSampleRate = reader->sampleRate;
    totalSourceSamples = numSamples;
    readPositionSamples = 0.0;

    pendingSeekSamples.store(-1.0, std::memory_order_relaxed);
    telemetryPositionSeconds.store(0.0, std::memory_order_relaxed);
    loopEnabled.store(false, std::memory_order_relaxed);
    loopStartSeconds.store(0.0, std::memory_order_relaxed);
    loopEndSeconds.store(durationSec, std::memory_order_relaxed);
    playing.store(false, std::memory_order_relaxed);
    trackLoaded.store(true, std::memory_order_release);

    outError.clear();
    return true;
}

void BackingTrackPlayer::unload()
{
    playing.store(false, std::memory_order_release);
    trackLoaded.store(false, std::memory_order_release);
    audioBuffer.setSize(0, 0);
    waveformPeaks.clear();
    loadedFile = juce::File();
    totalSourceSamples = 0;
    sourceSampleRate = 48000.0;
    readPositionSamples = 0.0;
    pendingSeekSamples.store(-1.0, std::memory_order_relaxed);
    telemetryPositionSeconds.store(0.0, std::memory_order_relaxed);
    loopEnabled.store(false, std::memory_order_relaxed);
    loopStartSeconds.store(0.0, std::memory_order_relaxed);
    loopEndSeconds.store(0.0, std::memory_order_relaxed);
}

void BackingTrackPlayer::setPlaying(bool shouldPlay) noexcept
{
    if (!trackLoaded.load(std::memory_order_acquire))
    {
        playing.store(false, std::memory_order_relaxed);
        return;
    }
    playing.store(shouldPlay, std::memory_order_release);
}

bool BackingTrackPlayer::isPlaying() const noexcept
{
    return playing.load(std::memory_order_relaxed);
}

void BackingTrackPlayer::stopAndRewind() noexcept
{
    playing.store(false, std::memory_order_release);
    seekSeconds(loopEnabled.load(std::memory_order_relaxed)
                    ? loopStartSeconds.load(std::memory_order_relaxed)
                    : 0.0);
}

void BackingTrackPlayer::seekSeconds(double seconds) noexcept
{
    if (!trackLoaded.load(std::memory_order_acquire) || totalSourceSamples <= 0)
        return;

    const double clampedSec = std::clamp(seconds, 0.0, getDurationSeconds());
    const double targetSample = clampedSec * sourceSampleRate;
    pendingSeekSamples.store(targetSample, std::memory_order_release);
    telemetryPositionSeconds.store(clampedSec, std::memory_order_relaxed);
}

void BackingTrackPlayer::setLoopEnabled(bool enabled) noexcept
{
    loopEnabled.store(enabled, std::memory_order_relaxed);
}

void BackingTrackPlayer::setLoopRegionSeconds(double startSeconds, double endSeconds) noexcept
{
    const double dur = getDurationSeconds();
    double a = std::clamp(startSeconds, 0.0, dur);
    double b = std::clamp(endSeconds, 0.0, dur);
    if (b < a)
        std::swap(a, b);
    if (b - a < 0.05 && dur >= 0.05)
        b = std::min(dur, a + 0.05);

    loopStartSeconds.store(a, std::memory_order_relaxed);
    loopEndSeconds.store(b, std::memory_order_relaxed);
}

void BackingTrackPlayer::setPlaybackSpeed(double speed) noexcept
{
    playbackSpeed.store(std::clamp(speed, 0.50, 1.50), std::memory_order_relaxed);
}

void BackingTrackPlayer::setVolumeLinear(float gain) noexcept
{
    volumeLinear.store(std::clamp(gain, 0.0f, 1.0f), std::memory_order_relaxed);
}

double BackingTrackPlayer::getDurationSeconds() const noexcept
{
    if (!trackLoaded.load(std::memory_order_acquire) || sourceSampleRate <= 0.0 || totalSourceSamples <= 0)
        return 0.0;
    return static_cast<double>(totalSourceSamples) / sourceSampleRate;
}

BackingTrackTelemetry BackingTrackPlayer::getTelemetry() const noexcept
{
    BackingTrackTelemetry t;
    t.loaded = trackLoaded.load(std::memory_order_acquire);
    t.playing = playing.load(std::memory_order_relaxed);
    t.positionSeconds = telemetryPositionSeconds.load(std::memory_order_relaxed);
    t.durationSeconds = getDurationSeconds();
    t.playbackSpeed = playbackSpeed.load(std::memory_order_relaxed);
    t.loopEnabled = loopEnabled.load(std::memory_order_relaxed);
    t.loopStartSeconds = loopStartSeconds.load(std::memory_order_relaxed);
    t.loopEndSeconds = loopEndSeconds.load(std::memory_order_relaxed);
    t.volumeLinear = volumeLinear.load(std::memory_order_relaxed);
    return t;
}

void BackingTrackPlayer::renderBlockAdd(float* outLeft,
                                        float* outRight,
                                        int numSamples,
                                        double outputSampleRate) noexcept
{
    if (numSamples <= 0 || !trackLoaded.load(std::memory_order_acquire) || totalSourceSamples <= 1)
        return;

    const double seekReq = pendingSeekSamples.exchange(-1.0, std::memory_order_acq_rel);
    if (seekReq >= 0.0)
        readPositionSamples = std::clamp(seekReq, 0.0, static_cast<double>(totalSourceSamples - 1));

    if (!playing.load(std::memory_order_acquire))
    {
        telemetryPositionSeconds.store(readPositionSamples / sourceSampleRate, std::memory_order_relaxed);
        return;
    }

    const double outSr = (outputSampleRate > 0.0) ? outputSampleRate : 48000.0;
    const double speed = playbackSpeed.load(std::memory_order_relaxed);
    const double step = (sourceSampleRate / outSr) * speed;
    const float vol = volumeLinear.load(std::memory_order_relaxed) * 0.85f;

    const bool loopOn = loopEnabled.load(std::memory_order_relaxed);
    const double loopStartSample = std::clamp(loopStartSeconds.load(std::memory_order_relaxed) * sourceSampleRate,
                                              0.0,
                                              static_cast<double>(totalSourceSamples - 1));
    const double loopEndSample = std::clamp(loopEndSeconds.load(std::memory_order_relaxed) * sourceSampleRate,
                                            0.0,
                                            static_cast<double>(totalSourceSamples));
    const bool validLoop = loopOn && (loopEndSample > loopStartSample + 16.0);

    const float* srcL = audioBuffer.getReadPointer(0);
    const float* srcR = audioBuffer.getReadPointer(1);

    for (int i = 0; i < numSamples; ++i)
    {
        if (validLoop && readPositionSamples >= loopEndSample)
        {
            const double loopLen = loopEndSample - loopStartSample;
            readPositionSamples = loopStartSample + std::fmod(readPositionSamples - loopStartSample, loopLen);
        }

        if (readPositionSamples >= static_cast<double>(totalSourceSamples - 1))
        {
            if (validLoop)
            {
                readPositionSamples = loopStartSample;
            }
            else
            {
                readPositionSamples = 0.0;
                playing.store(false, std::memory_order_release);
                break;
            }
        }

        const int idx0 = static_cast<int>(readPositionSamples);
        const int idx1 = std::min(totalSourceSamples - 1, idx0 + 1);
        const float frac = static_cast<float>(readPositionSamples - static_cast<double>(idx0));

        const float sL = (srcL[idx0] + (srcL[idx1] - srcL[idx0]) * frac) * vol;
        const float sR = (srcR[idx0] + (srcR[idx1] - srcR[idx0]) * frac) * vol;

        if (outLeft != nullptr)
            outLeft[i] = std::clamp(outLeft[i] + sL, -1.0f, 1.0f);
        if (outRight != nullptr)
            outRight[i] = std::clamp(outRight[i] + sR, -1.0f, 1.0f);

        readPositionSamples += step;
    }

    telemetryPositionSeconds.store(readPositionSamples / sourceSampleRate, std::memory_order_relaxed);
}

// ============================================================================
// BackingTrackLibrary
// ============================================================================
BackingTrackLibrary::BackingTrackLibrary(const AppPaths& paths)
    : appPaths(paths)
{
}

juce::File BackingTrackLibrary::getLibraryFile() const
{
    return appPaths.getPracticeDir().getChildFile("backing_tracks.json");
}

std::vector<BackingTrackMetadata> BackingTrackLibrary::listTracks() const
{
    std::vector<BackingTrackMetadata> result;
    const auto file = getLibraryFile();
    if (!file.existsAsFile())
        return result;

    juce::var parsed;
    if (juce::JSON::parse(file.loadFileAsString(), parsed).failed() || !parsed.isObject())
        return result;

    auto* root = parsed.getDynamicObject();
    if (root == nullptr)
        return result;

    const auto arrVar = root->getProperty("tracks");
    if (!arrVar.isArray())
        return result;

    for (const auto& item : *arrVar.getArray())
    {
        auto* obj = item.getDynamicObject();
        if (obj == nullptr)
            continue;

        BackingTrackMetadata m;
        m.trackId = obj->getProperty("trackId").toString();
        m.title = obj->getProperty("title").toString();
        m.filePath = obj->getProperty("filePath").toString();
        m.associatedSceneId = obj->getProperty("associatedSceneId").toString();
        m.tuning = obj->getProperty("tuning").toString();
        m.bpm = static_cast<double>(obj->getProperty("bpm"));
        if (m.bpm <= 0.0)
            m.bpm = 120.0;
        m.musicalKey = obj->getProperty("musicalKey").toString();
        m.playbackSpeed = static_cast<double>(obj->getProperty("playbackSpeed"));
        if (m.playbackSpeed <= 0.0)
            m.playbackSpeed = 1.0;
        m.loopEnabled = static_cast<bool>(obj->getProperty("loopEnabled"));
        m.loopStartSeconds = static_cast<double>(obj->getProperty("loopStartSeconds"));
        m.loopEndSeconds = static_cast<double>(obj->getProperty("loopEndSeconds"));
        m.notes = obj->getProperty("notes").toString();

        const auto markersVar = obj->getProperty("markers");
        if (markersVar.isArray())
        {
            for (const auto& mv : *markersVar.getArray())
            {
                if (auto* mo = mv.getDynamicObject())
                {
                    TrackMarker mk;
                    mk.timeSeconds = static_cast<double>(mo->getProperty("timeSeconds"));
                    mk.label = mo->getProperty("label").toString();
                    m.markers.push_back(mk);
                }
            }
        }

        if (m.trackId.isNotEmpty() && m.filePath.isNotEmpty())
            result.push_back(std::move(m));
    }

    return result;
}

bool BackingTrackLibrary::upsertTrack(const BackingTrackMetadata& track) const
{
    auto tracks = listTracks();
    BackingTrackMetadata copy = track;
    if (copy.trackId.isEmpty())
        copy.trackId = juce::Uuid().toString();

    bool replaced = false;
    for (auto& existing : tracks)
    {
        if (existing.trackId == copy.trackId || existing.filePath.equalsIgnoreCase(copy.filePath))
        {
            copy.trackId = existing.trackId;
            existing = copy;
            replaced = true;
            break;
        }
    }
    if (!replaced)
        tracks.push_back(copy);

    return saveAll(tracks);
}

bool BackingTrackLibrary::removeTrack(const juce::String& trackId) const
{
    auto tracks = listTracks();
    tracks.erase(std::remove_if(tracks.begin(), tracks.end(),
                                [&](const BackingTrackMetadata& m) { return m.trackId == trackId; }),
                 tracks.end());
    return saveAll(tracks);
}

bool BackingTrackLibrary::saveAll(const std::vector<BackingTrackMetadata>& tracks) const
{
    if (!appPaths.ensureUserDirectoriesExist())
        return false;

    juce::Array<juce::var> arr;
    for (const auto& m : tracks)
    {
        auto obj = std::make_unique<juce::DynamicObject>();
        obj->setProperty("trackId", m.trackId);
        obj->setProperty("title", m.title);
        obj->setProperty("filePath", m.filePath);
        obj->setProperty("associatedSceneId", m.associatedSceneId);
        obj->setProperty("tuning", m.tuning);
        obj->setProperty("bpm", m.bpm);
        obj->setProperty("musicalKey", m.musicalKey);
        obj->setProperty("playbackSpeed", m.playbackSpeed);
        obj->setProperty("loopEnabled", m.loopEnabled);
        obj->setProperty("loopStartSeconds", m.loopStartSeconds);
        obj->setProperty("loopEndSeconds", m.loopEndSeconds);
        obj->setProperty("notes", m.notes);

        juce::Array<juce::var> mkArr;
        for (const auto& mk : m.markers)
        {
            auto mo = std::make_unique<juce::DynamicObject>();
            mo->setProperty("timeSeconds", mk.timeSeconds);
            mo->setProperty("label", mk.label);
            mkArr.add(juce::var(mo.release()));
        }
        obj->setProperty("markers", mkArr);
        arr.add(juce::var(obj.release()));
    }

    auto root = std::make_unique<juce::DynamicObject>();
    root->setProperty("schemaVersion", 1);
    root->setProperty("tracks", arr);
    return RecoveryJournal::writeAtomicTextFile(getLibraryFile(), juce::JSON::toString(juce::var(root.release()), false));
}
} // namespace omnitube::practice
