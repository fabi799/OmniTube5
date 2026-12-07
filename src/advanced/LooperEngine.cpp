#include "advanced/LooperEngine.h"

#include <juce_audio_formats/juce_audio_formats.h>

#include <algorithm>
#include <cstring>

namespace omnitube::advanced
{
LooperEngine::LooperEngine()
    : mainL(static_cast<size_t>(kMaxLoopSamples), 0.0f),
      mainR(static_cast<size_t>(kMaxLoopSamples), 0.0f),
      undoL(static_cast<size_t>(kMaxLoopSamples), 0.0f),
      undoR(static_cast<size_t>(kMaxLoopSamples), 0.0f)
{
}

void LooperEngine::triggerRecordOrPlay() noexcept
{
    cmdRecPlay.store(true, std::memory_order_release);
}

void LooperEngine::stop() noexcept
{
    cmdStop.store(true, std::memory_order_release);
}

void LooperEngine::clear() noexcept
{
    cmdClear.store(true, std::memory_order_release);
}

void LooperEngine::undoLastOverdub() noexcept
{
    cmdUndo.store(true, std::memory_order_release);
}

void LooperEngine::setMuted(bool shouldMute) noexcept
{
    muted.store(shouldMute, std::memory_order_relaxed);
}

void LooperEngine::setBarSyncEnabled(bool enabled) noexcept
{
    barSyncEnabled.store(enabled, std::memory_order_relaxed);
}

void LooperEngine::setVolumeLinear(float gain) noexcept
{
    volumeLinear.store(std::clamp(gain, 0.0f, 1.0f), std::memory_order_relaxed);
}

void LooperEngine::processBlock(float* wetLeft,
                                float* wetRight,
                                int numSamples,
                                double sampleRate,
                                const practice::MetronomeTelemetry& metroTel) noexcept
{
    if (numSamples <= 0)
        return;

    const double sr = (sampleRate > 0.0) ? sampleRate : 48000.0;
    const bool syncOn = barSyncEnabled.load(std::memory_order_relaxed);
    const bool isDownbeat = metroTel.running && !metroTel.inCountIn
                         && (metroTel.currentBeatInBar == 0) && (metroTel.currentSubdivision == 0);
    const bool downbeatEdge = isDownbeat && !prevDownbeat;
    prevDownbeat = isDownbeat;

    // 1. Handle Clear / Stop / Undo / RecPlay commands lock-free
    if (cmdClear.exchange(false, std::memory_order_acq_rel))
    {
        rtState = LooperState::empty;
        loopLengthSamples = 0;
        playheadSample = 0;
        hasUndoSnapshot = false;
    }

    if (cmdStop.exchange(false, std::memory_order_acq_rel))
    {
        if (loopLengthSamples > 0)
        {
            rtState = LooperState::stopped;
            playheadSample = 0;
        }
        else
        {
            rtState = LooperState::empty;
        }
    }

    if (cmdUndo.exchange(false, std::memory_order_acq_rel))
    {
        if (hasUndoSnapshot && loopLengthSamples > 0)
        {
            const size_t bytes = static_cast<size_t>(loopLengthSamples) * sizeof(float);
            std::memcpy(mainL.data(), undoL.data(), bytes);
            std::memcpy(mainR.data(), undoR.data(), bytes);
            hasUndoSnapshot = false;
            if (rtState == LooperState::overdubbing)
                rtState = LooperState::playing;
        }
    }

    if (cmdRecPlay.exchange(false, std::memory_order_acq_rel))
    {
        switch (rtState)
        {
            case LooperState::empty:
                loopLengthSamples = 0;
                playheadSample = 0;
                hasUndoSnapshot = false;
                rtState = (syncOn && metroTel.running) ? LooperState::armed : LooperState::recording;
                break;

            case LooperState::armed:
                rtState = LooperState::recording;
                break;

            case LooperState::recording:
                if (loopLengthSamples > 0)
                {
                    playheadSample = 0;
                    rtState = LooperState::playing;
                }
                else
                {
                    rtState = LooperState::empty;
                }
                break;

            case LooperState::playing:
                if (loopLengthSamples > 0)
                {
                    const size_t bytes = static_cast<size_t>(loopLengthSamples) * sizeof(float);
                    std::memcpy(undoL.data(), mainL.data(), bytes);
                    std::memcpy(undoR.data(), mainR.data(), bytes);
                    hasUndoSnapshot = true;
                    rtState = LooperState::overdubbing;
                }
                break;

            case LooperState::overdubbing:
                rtState = LooperState::playing;
                break;

            case LooperState::stopped:
                if (loopLengthSamples > 0)
                {
                    playheadSample = 0;
                    rtState = LooperState::playing;
                }
                break;
        }
    }

    // Bar-sync transition from armed -> recording on downbeat
    if (rtState == LooperState::armed && (downbeatEdge || !metroTel.running))
    {
        loopLengthSamples = 0;
        playheadSample = 0;
        rtState = LooperState::recording;
    }

    // 2. Process audio samples
    const bool isMuted = muted.load(std::memory_order_relaxed);
    const float vol = volumeLinear.load(std::memory_order_relaxed) * 0.85f;

    for (int i = 0; i < numSamples; ++i)
    {
        const float inL = (wetLeft != nullptr) ? wetLeft[i] : 0.0f;
        const float inR = (wetRight != nullptr) ? wetRight[i] : inL;

        if (rtState == LooperState::recording)
        {
            if (loopLengthSamples < kMaxLoopSamples)
            {
                mainL[static_cast<size_t>(loopLengthSamples)] = inL;
                mainR[static_cast<size_t>(loopLengthSamples)] = inR;
                ++loopLengthSamples;
                playheadSample = loopLengthSamples;
            }
            else
            {
                playheadSample = 0;
                rtState = LooperState::playing;
            }
        }
        else if ((rtState == LooperState::playing || rtState == LooperState::overdubbing) && loopLengthSamples > 0)
        {
            const float loopL = mainL[static_cast<size_t>(playheadSample)];
            const float loopR = mainR[static_cast<size_t>(playheadSample)];

            if (rtState == LooperState::overdubbing)
            {
                mainL[static_cast<size_t>(playheadSample)] = std::clamp(loopL + inL, -1.0f, 1.0f);
                mainR[static_cast<size_t>(playheadSample)] = std::clamp(loopR + inR, -1.0f, 1.0f);
            }

            if (!isMuted)
            {
                if (wetLeft != nullptr)
                    wetLeft[i] = std::clamp(inL + loopL * vol, -1.0f, 1.0f);
                if (wetRight != nullptr)
                    wetRight[i] = std::clamp(inR + loopR * vol, -1.0f, 1.0f);
            }

            ++playheadSample;
            if (playheadSample >= loopLengthSamples)
                playheadSample = 0;
        }
    }

    telState.store(static_cast<int>(rtState), std::memory_order_relaxed);
    telCanUndo.store(hasUndoSnapshot, std::memory_order_relaxed);
    telLoopLenSec.store(static_cast<double>(loopLengthSamples) / sr, std::memory_order_relaxed);
    telPosSec.store(static_cast<double>(playheadSample) / sr, std::memory_order_relaxed);
}

LooperTelemetry LooperEngine::getTelemetry() const noexcept
{
    LooperTelemetry t;
    t.state = static_cast<LooperState>(telState.load(std::memory_order_relaxed));
    t.muted = muted.load(std::memory_order_relaxed);
    t.barSyncEnabled = barSyncEnabled.load(std::memory_order_relaxed);
    t.canUndo = telCanUndo.load(std::memory_order_relaxed);
    t.loopLengthSeconds = telLoopLenSec.load(std::memory_order_relaxed);
    t.positionSeconds = telPosSec.load(std::memory_order_relaxed);
    t.volumeLinear = volumeLinear.load(std::memory_order_relaxed);
    return t;
}

bool LooperEngine::exportLoopToWav(const juce::File& destWav,
                                   double sampleRate,
                                   juce::String& outError) const
{
    if (loopLengthSamples <= 0)
    {
        outError = juce::String::fromUTF8("No hay ningún loop grabado para exportar.");
        return false;
    }

    if (destWav.existsAsFile())
        destWav.deleteFile();

    std::unique_ptr<juce::OutputStream> outStream = std::make_unique<juce::FileOutputStream>(destWav);
    auto* fs = dynamic_cast<juce::FileOutputStream*>(outStream.get());
    if (fs == nullptr || !fs->openedOk())
    {
        outError = juce::String::fromUTF8("No se pudo crear el archivo WAV de destino.");
        return false;
    }

    const double sr = (sampleRate > 0.0) ? sampleRate : 48000.0;
    juce::WavAudioFormat wav;
    auto writer = wav.createWriterFor(
        outStream,
        juce::AudioFormatWriterOptions()
            .withSampleRate(sr)
            .withNumChannels(2)
            .withBitsPerSample(24)
            .withSampleFormat(juce::AudioFormatWriterOptions::SampleFormat::integral));

    if (writer == nullptr)
    {
        outError = juce::String::fromUTF8("Error inicializando el codificador WAV 24-bit.");
        return false;
    }

    const float* channels[2] = { mainL.data(), mainR.data() };
    if (!writer->writeFromFloatArrays(channels, 2, loopLengthSamples))
    {
        outError = juce::String::fromUTF8("Error escribiendo las muestras del loop en WAV.");
        return false;
    }

    writer->flush();
    outError.clear();
    return true;
}
} // namespace omnitube::advanced
