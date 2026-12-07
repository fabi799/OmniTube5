#include "advanced/ReampEngine.h"

#include <juce_audio_formats/juce_audio_formats.h>

#include <algorithm>
#include <cmath>

namespace omnitube::advanced
{
bool reampDiFileThroughPlugin(const juce::File& sourceDiWav,
                              const juce::File& destWetWav,
                              juce::AudioPluginInstance& plugin,
                              float inputGainLinear,
                              float outputGainLinear,
                              juce::String& outError)
{
    if (!sourceDiWav.existsAsFile())
    {
        outError = juce::String::fromUTF8("El archivo DI origen no existe: ") + sourceDiWav.getFullPathName();
        return false;
    }

    if (sourceDiWav.getFullPathName().equalsIgnoreCase(destWetWav.getFullPathName()))
    {
        outError = juce::String::fromUTF8("Por seguridad, el reamping nunca puede sobrescribir el archivo DI original.");
        return false;
    }

    juce::AudioFormatManager fm;
    fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader(fm.createReaderFor(sourceDiWav));
    if (reader == nullptr || reader->lengthInSamples <= 0 || reader->sampleRate <= 0.0)
    {
        outError = juce::String::fromUTF8("No se pudo leer el archivo DI origen.");
        return false;
    }

    const double sr = reader->sampleRate;
    const int totalSamples = static_cast<int>(reader->lengthInSamples);
    juce::AudioBuffer<float> diInput(1, totalSamples);
    if (!reader->read(&diInput, 0, totalSamples, 0, true, false))
    {
        outError = juce::String::fromUTF8("Error decodificando las muestras DI.");
        return false;
    }

    const auto parentDir = destWetWav.getParentDirectory();
    if (!parentDir.isDirectory() && !parentDir.createDirectory())
    {
        outError = juce::String::fromUTF8("No se pudo crear la carpeta destino para el reamping.");
        return false;
    }

    if (destWetWav.existsAsFile())
        destWetWav.deleteFile();

    std::unique_ptr<juce::OutputStream> outStream = std::make_unique<juce::FileOutputStream>(destWetWav);
    auto* fs = dynamic_cast<juce::FileOutputStream*>(outStream.get());
    if (fs == nullptr || !fs->openedOk())
    {
        outError = juce::String::fromUTF8("No se pudo abrir el archivo WAV destino para reamping.");
        return false;
    }

    juce::WavAudioFormat wavFormat;
    auto writer = wavFormat.createWriterFor(
        outStream,
        juce::AudioFormatWriterOptions()
            .withSampleRate(sr)
            .withNumChannels(2)
            .withBitsPerSample(24)
            .withSampleFormat(juce::AudioFormatWriterOptions::SampleFormat::integral));

    if (writer == nullptr)
    {
        outError = juce::String::fromUTF8("No se pudo crear el escritor WAV 24-bit.");
        return false;
    }

    constexpr int kBlockSize = 512;
    const int numCh = std::max({ 2, plugin.getTotalNumInputChannels(), plugin.getTotalNumOutputChannels() });
    juce::AudioBuffer<float> procBuf(numCh, kBlockSize);
    juce::AudioBuffer<float> outBlock(2, kBlockSize);
    juce::MidiBuffer midi;

    plugin.setNonRealtime(true);
    plugin.prepareToPlay(sr, kBlockSize);

    const float inGain = std::clamp(inputGainLinear, 0.0f, 4.0f);
    const float outGain = std::clamp(outputGainLinear, 0.0f, 1.5f);
    const float* diSrc = diInput.getReadPointer(0);

    for (int pos = 0; pos < totalSamples; pos += kBlockSize)
    {
        const int chunk = std::min(kBlockSize, totalSamples - pos);
        procBuf.clear();
        midi.clear();

        float* ch0 = procBuf.getWritePointer(0);
        float* ch1 = (numCh > 1) ? procBuf.getWritePointer(1) : nullptr;
        for (int i = 0; i < chunk; ++i)
        {
            const float s = diSrc[pos + i] * inGain;
            ch0[i] = std::isfinite(s) ? s : 0.0f;
            if (ch1 != nullptr)
                ch1[i] = ch0[i];
        }

        juce::AudioBuffer<float> view(procBuf.getArrayOfWritePointers(), numCh, chunk);
        plugin.processBlock(view, midi);

        const float* srcL = procBuf.getReadPointer(0);
        const float* srcR = (plugin.getTotalNumOutputChannels() > 1) ? procBuf.getReadPointer(1) : srcL;
        float* dstL = outBlock.getWritePointer(0);
        float* dstR = outBlock.getWritePointer(1);

        for (int i = 0; i < chunk; ++i)
        {
            float l = srcL[i] * outGain;
            float r = srcR[i] * outGain;
            dstL[i] = std::isfinite(l) ? std::clamp(l, -1.0f, 1.0f) : 0.0f;
            dstR[i] = std::isfinite(r) ? std::clamp(r, -1.0f, 1.0f) : 0.0f;
        }

        if (!writer->writeFromAudioSampleBuffer(outBlock, 0, chunk))
        {
            plugin.setNonRealtime(false);
            outError = juce::String::fromUTF8("Error escribiendo el resultado reampeado.");
            return false;
        }
    }

    writer->flush();
    plugin.setNonRealtime(false);
    outError.clear();
    return true;
}
} // namespace omnitube::advanced
