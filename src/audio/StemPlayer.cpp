#include "audio/StemPlayer.h"

#include <algorithm>
#include <cmath>

namespace omnitube::audio
{
StemPlayer::StemPlayer()
{
    formatManager.registerBasicFormats();
    for (int i = 0; i < kMaxStems; ++i)
    {
        stemMuted[static_cast<size_t>(i)].store(false, std::memory_order_relaxed);
        stemSolo[static_cast<size_t>(i)].store(false, std::memory_order_relaxed);
        stemGain[static_cast<size_t>(i)].store(1.0f, std::memory_order_relaxed);
    }
}

bool StemPlayer::loadStemSet(const ai::StemSetRecord& stemSet, juce::String& outError)
{
    unload();

    if (stemSet.stems.empty())
    {
        outError = "StemSet vacio.";
        return false;
    }

    const int count = std::min(kMaxStems, static_cast<int>(stemSet.stems.size()));
    double commonSr = 0.0;
    int commonFrames = 0;

    for (int i = 0; i < count; ++i)
    {
        const auto& info = stemSet.stems[static_cast<size_t>(i)];
        const juce::File f(info.filePath);
        if (!f.existsAsFile())
        {
            unload();
            outError = "Archivo de stem no encontrado: " + info.filePath;
            return false;
        }

        std::unique_ptr<juce::AudioFormatReader> reader(formatManager.createReaderFor(f));
        if (reader == nullptr)
        {
            unload();
            outError = "No se pudo decodificar stem: " + f.getFileName();
            return false;
        }

        const int frames = static_cast<int>(reader->lengthInSamples);
        if (frames <= 0 || reader->sampleRate <= 0.0)
        {
            unload();
            outError = "Stem vacio o invalido: " + f.getFileName();
            return false;
        }

        if (i == 0)
        {
            commonSr = reader->sampleRate;
            commonFrames = frames;
        }
        else if (frames != commonFrames || std::abs(reader->sampleRate - commonSr) > 1.0)
        {
            unload();
            outError = "Alineacion/SR inconsistente en stem " + info.name;
            return false;
        }

        auto& buf = stemBuffers[static_cast<size_t>(i)];
        buf.setSize(2, commonFrames, false, true, false);
        if (!reader->read(&buf, 0, commonFrames, 0, true, true))
        {
            unload();
            outError = "Error leyendo muestras de stem " + info.name;
            return false;
        }
        if (reader->numChannels == 1)
            buf.copyFrom(1, 0, buf, 0, 0, commonFrames);

        stemNames[static_cast<size_t>(i)] = info.name.trim().toLowerCase();
        stemMuted[static_cast<size_t>(i)].store(false, std::memory_order_relaxed);
        stemSolo[static_cast<size_t>(i)].store(false, std::memory_order_relaxed);
        stemGain[static_cast<size_t>(i)].store(1.0f, std::memory_order_relaxed);
    }

    sourceSampleRate = commonSr;
    totalSourceSamples = commonFrames;
    readPositionSamples = 0.0;
    pendingSeekSamples.store(-1.0, std::memory_order_relaxed);
    telemetryPositionSeconds.store(0.0, std::memory_order_relaxed);
    loopStartSeconds.store(0.0, std::memory_order_relaxed);
    loopEndSeconds.store(static_cast<double>(commonFrames) / commonSr, std::memory_order_relaxed);
    activeStemCount.store(count, std::memory_order_release);
    stemsLoaded.store(true, std::memory_order_release);
    return true;
}

void StemPlayer::unload()
{
    playing.store(false, std::memory_order_release);
    stemsLoaded.store(false, std::memory_order_release);
    activeStemCount.store(0, std::memory_order_release);
    for (int i = 0; i < kMaxStems; ++i)
    {
        stemBuffers[static_cast<size_t>(i)].setSize(0, 0);
        stemNames[static_cast<size_t>(i)].clear();
    }
    totalSourceSamples = 0;
    readPositionSamples = 0.0;
    telemetryPositionSeconds.store(0.0, std::memory_order_relaxed);
}

void StemPlayer::setPlaying(bool shouldPlay) noexcept
{
    if (!stemsLoaded.load(std::memory_order_acquire))
    {
        playing.store(false, std::memory_order_release);
        return;
    }
    playing.store(shouldPlay, std::memory_order_release);
}

bool StemPlayer::isPlaying() const noexcept
{
    return stemsLoaded.load(std::memory_order_acquire) && playing.load(std::memory_order_acquire);
}

void StemPlayer::stopAndRewind() noexcept
{
    playing.store(false, std::memory_order_release);
    seekSeconds(0.0);
}

void StemPlayer::seekSeconds(double seconds) noexcept
{
    if (!stemsLoaded.load(std::memory_order_acquire) || sourceSampleRate <= 0.0)
        return;
    const double clamped = std::clamp(seconds, 0.0, getDurationSeconds());
    pendingSeekSamples.store(clamped * sourceSampleRate, std::memory_order_release);
    telemetryPositionSeconds.store(clamped, std::memory_order_relaxed);
}

void StemPlayer::setLoopEnabled(bool enabled) noexcept
{
    loopEnabled.store(enabled, std::memory_order_relaxed);
}

void StemPlayer::setLoopRegionSeconds(double startSec, double endSec) noexcept
{
    const double dur = getDurationSeconds();
    const double s = std::clamp(startSec, 0.0, dur);
    const double e = std::clamp(endSec, s, dur);
    loopStartSeconds.store(s, std::memory_order_relaxed);
    loopEndSeconds.store(e, std::memory_order_relaxed);
}

void StemPlayer::setPlaybackSpeed(double speed) noexcept
{
    if (std::isfinite(speed))
        playbackSpeed.store(std::clamp(speed, 0.50, 1.50), std::memory_order_relaxed);
}

void StemPlayer::setMasterVolumeLinear(float gain) noexcept
{
    if (std::isfinite(gain))
        masterVolumeLinear.store(std::clamp(gain, 0.0f, kMaxMasterVolume), std::memory_order_relaxed);
}

void StemPlayer::setStemMute(int index, bool muted) noexcept
{
    if (index >= 0 && index < kMaxStems)
        stemMuted[static_cast<size_t>(index)].store(muted, std::memory_order_relaxed);
}

void StemPlayer::setStemSolo(int index, bool solo) noexcept
{
    if (index >= 0 && index < kMaxStems)
        stemSolo[static_cast<size_t>(index)].store(solo, std::memory_order_relaxed);
}

void StemPlayer::setStemGain(int index, float gain) noexcept
{
    if (index >= 0 && index < kMaxStems && std::isfinite(gain))
        stemGain[static_cast<size_t>(index)].store(std::clamp(gain, 0.0f, kMaxStemGain), std::memory_order_relaxed);
}

bool StemPlayer::isStemMuted(int index) const noexcept
{
    return (index >= 0 && index < kMaxStems) ? stemMuted[static_cast<size_t>(index)].load(std::memory_order_relaxed) : false;
}

bool StemPlayer::isStemSolo(int index) const noexcept
{
    return (index >= 0 && index < kMaxStems) ? stemSolo[static_cast<size_t>(index)].load(std::memory_order_relaxed) : false;
}

float StemPlayer::getStemGain(int index) const noexcept
{
    return (index >= 0 && index < kMaxStems) ? stemGain[static_cast<size_t>(index)].load(std::memory_order_relaxed) : 0.0f;
}

bool StemPlayer::isAnySolo() const noexcept
{
    const int n = activeStemCount.load(std::memory_order_acquire);
    for (int i = 0; i < n; ++i)
        if (stemSolo[static_cast<size_t>(i)].load(std::memory_order_relaxed))
            return true;
    return false;
}

bool StemPlayer::isStemEffectivelyAudible(int index) const noexcept
{
    const int n = activeStemCount.load(std::memory_order_acquire);
    if (index < 0 || index >= n)
        return false;
    if (stemMuted[static_cast<size_t>(index)].load(std::memory_order_relaxed))
        return false;
    if (isAnySolo() && !stemSolo[static_cast<size_t>(index)].load(std::memory_order_relaxed))
        return false;
    return stemGain[static_cast<size_t>(index)].load(std::memory_order_relaxed) > 1e-4f;
}

int StemPlayer::findStemIndexByName(const juce::String& name) const noexcept
{
    const auto target = name.trim().toLowerCase();
    const int n = activeStemCount.load(std::memory_order_acquire);
    for (int i = 0; i < n; ++i)
        if (stemNames[static_cast<size_t>(i)] == target)
            return i;
    return -1;
}

juce::String StemPlayer::getStemName(int index) const
{
    if (index >= 0 && index < activeStemCount.load(std::memory_order_acquire))
        return stemNames[static_cast<size_t>(index)];
    return {};
}

bool StemPlayer::muteGuitar() noexcept
{
    const int idx = findStemIndexByName("guitar");
    if (idx < 0)
        return false;
    restoreAllStems();
    setStemMute(idx, true);
    return true;
}

bool StemPlayer::soloGuitar() noexcept
{
    const int idx = findStemIndexByName("guitar");
    if (idx < 0)
        return false;
    restoreAllStems();
    setStemSolo(idx, true);
    return true;
}

bool StemPlayer::muteVocals() noexcept
{
    const int idx = findStemIndexByName("vocals");
    if (idx < 0)
        return false;
    setStemMute(idx, true);
    return true;
}

bool StemPlayer::soloDrums() noexcept
{
    const int idx = findStemIndexByName("drums");
    if (idx < 0)
        return false;
    restoreAllStems();
    setStemSolo(idx, true);
    return true;
}

void StemPlayer::restoreAllStems() noexcept
{
    const int n = activeStemCount.load(std::memory_order_acquire);
    for (int i = 0; i < n; ++i)
    {
        stemMuted[static_cast<size_t>(i)].store(false, std::memory_order_relaxed);
        stemSolo[static_cast<size_t>(i)].store(false, std::memory_order_relaxed);
        stemGain[static_cast<size_t>(i)].store(1.0f, std::memory_order_relaxed);
    }
}

double StemPlayer::getDurationSeconds() const noexcept
{
    if (!stemsLoaded.load(std::memory_order_acquire) || sourceSampleRate <= 0.0)
        return 0.0;
    return static_cast<double>(totalSourceSamples) / sourceSampleRate;
}

StemPlayerTelemetry StemPlayer::getTelemetry() const noexcept
{
    StemPlayerTelemetry t;
    t.loaded = stemsLoaded.load(std::memory_order_acquire);
    t.playing = isPlaying();
    t.stemCount = activeStemCount.load(std::memory_order_acquire);
    t.positionSeconds = telemetryPositionSeconds.load(std::memory_order_relaxed);
    t.durationSeconds = getDurationSeconds();
    t.playbackSpeed = playbackSpeed.load(std::memory_order_relaxed);
    t.loopEnabled = loopEnabled.load(std::memory_order_relaxed);
    t.loopStartSeconds = loopStartSeconds.load(std::memory_order_relaxed);
    t.loopEndSeconds = loopEndSeconds.load(std::memory_order_relaxed);
    t.masterVolumeLinear = masterVolumeLinear.load(std::memory_order_relaxed);
    return t;
}

void StemPlayer::renderBlockAdd(float* outLeft, float* outRight, int numSamples, double outputSampleRate) noexcept
{
    if (numSamples <= 0 || outputSampleRate <= 0.0 || !stemsLoaded.load(std::memory_order_acquire))
        return;

    const double pendingSeek = pendingSeekSamples.exchange(-1.0, std::memory_order_acq_rel);
    if (pendingSeek >= 0.0)
        readPositionSamples = std::clamp(pendingSeek, 0.0, static_cast<double>(std::max(0, totalSourceSamples - 1)));

    if (!playing.load(std::memory_order_acquire) || totalSourceSamples <= 1)
    {
        telemetryPositionSeconds.store(readPositionSamples / sourceSampleRate, std::memory_order_relaxed);
        return;
    }

    const int nStems = activeStemCount.load(std::memory_order_acquire);
    if (nStems <= 0)
        return;

    const bool anySolo = isAnySolo();
    std::array<float, kMaxStems> effectiveGain {};
    std::array<const float*, kMaxStems> ptrL {};
    std::array<const float*, kMaxStems> ptrR {};

    for (int s = 0; s < nStems; ++s)
    {
        const size_t idx = static_cast<size_t>(s);
        const bool muted = stemMuted[idx].load(std::memory_order_relaxed)
                        || (anySolo && !stemSolo[idx].load(std::memory_order_relaxed));
        effectiveGain[idx] = muted ? 0.0f : stemGain[idx].load(std::memory_order_relaxed);
        ptrL[idx] = stemBuffers[idx].getReadPointer(0);
        ptrR[idx] = stemBuffers[idx].getReadPointer(1);
    }

    const float masterGain = masterVolumeLinear.load(std::memory_order_relaxed);
    const double speed = playbackSpeed.load(std::memory_order_relaxed);
    const double step = (sourceSampleRate / outputSampleRate) * speed;
    const bool doLoop = loopEnabled.load(std::memory_order_relaxed);
    const double loopStartSamp = loopStartSeconds.load(std::memory_order_relaxed) * sourceSampleRate;
    const double loopEndSamp = loopEndSeconds.load(std::memory_order_relaxed) * sourceSampleRate;
    const bool validLoop = doLoop && (loopEndSamp > loopStartSamp + 64.0);

    for (int i = 0; i < numSamples; ++i)
    {
        if (validLoop && readPositionSamples >= loopEndSamp)
            readPositionSamples = loopStartSamp;

        if (readPositionSamples >= static_cast<double>(totalSourceSamples - 1))
        {
            if (validLoop)
            {
                readPositionSamples = loopStartSamp;
            }
            else
            {
                playing.store(false, std::memory_order_release);
                readPositionSamples = static_cast<double>(totalSourceSamples - 1);
                break;
            }
        }

        const int i0 = static_cast<int>(readPositionSamples);
        const int i1 = std::min(i0 + 1, totalSourceSamples - 1);
        const float frac = static_cast<float>(readPositionSamples - static_cast<double>(i0));

        float sumL = 0.0f;
        float sumR = 0.0f;
        for (int s = 0; s < nStems; ++s)
        {
            const size_t idx = static_cast<size_t>(s);
            const float g = effectiveGain[idx];
            if (g <= 1e-5f)
                continue;
            const float sl = ptrL[idx][i0] + frac * (ptrL[idx][i1] - ptrL[idx][i0]);
            const float sr = ptrR[idx][i0] + frac * (ptrR[idx][i1] - ptrR[idx][i0]);
            sumL += sl * g;
            sumR += sr * g;
        }

        if (outLeft != nullptr)
            outLeft[i] = std::clamp(outLeft[i] + sumL * masterGain, -1.0f, 1.0f);
        if (outRight != nullptr)
            outRight[i] = std::clamp(outRight[i] + sumR * masterGain, -1.0f, 1.0f);

        readPositionSamples += step;
    }

    telemetryPositionSeconds.store(readPositionSamples / sourceSampleRate, std::memory_order_relaxed);
}

} // namespace omnitube::audio
