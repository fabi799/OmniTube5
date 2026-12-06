#include "amplitube/Vst3PluginHost.h"

namespace omnitube
{
Vst3PluginHost::Vst3PluginHost()
{
    formatManager.addFormat(std::make_unique<juce::VST3PluginFormat>());
}

Vst3PluginHost::~Vst3PluginHost()
{
    unloadPlugin();
}

bool Vst3PluginHost::scanVst3File(const juce::File& vst3Path,
                                  std::vector<juce::PluginDescription>& outDescriptions,
                                  juce::String& outError)
{
    outDescriptions.clear();
    if (!vst3Path.exists())
    {
        outError = "La ruta VST3 no existe: " + vst3Path.getFullPathName();
        return false;
    }

    auto* format = formatManager.getFormat(0);
    if (format == nullptr)
    {
        outError = "VST3PluginFormat no está disponible en AudioPluginFormatManager.";
        return false;
    }

    juce::OwnedArray<juce::PluginDescription> found;
    format->findAllTypesForFile(found, vst3Path.getFullPathName());
    if (found.isEmpty())
    {
        outError = "No se descubrió ningún plugin VST3 válido en: " + vst3Path.getFullPathName();
        return false;
    }

    for (auto* desc : found)
    {
        if (desc != nullptr)
            outDescriptions.push_back(*desc);
    }

    outError.clear();
    return true;
}

bool Vst3PluginHost::loadPlugin(const juce::PluginDescription& description,
                                double sampleRate,
                                int maxBlockSize,
                                juce::String& outError)
{
    unloadPlugin();

    juce::String createError;
    auto plugin = formatManager.createPluginInstance(description, sampleRate, maxBlockSize, createError);
    if (plugin == nullptr)
    {
        outError = "Error al instanciar plugin VST3: "
                 + (createError.isNotEmpty() ? createError : juce::String("instancia nula"));
        return false;
    }

    // Prefer mono input -> stereo output for guitar DI, falling back to stereo -> stereo if required
    juce::AudioProcessor::BusesLayout monoToStereo;
    monoToStereo.inputBuses.add(juce::AudioChannelSet::mono());
    monoToStereo.outputBuses.add(juce::AudioChannelSet::stereo());

    juce::AudioProcessor::BusesLayout stereoToStereo;
    stereoToStereo.inputBuses.add(juce::AudioChannelSet::stereo());
    stereoToStereo.outputBuses.add(juce::AudioChannelSet::stereo());

    if (plugin->checkBusesLayoutSupported(monoToStereo))
        plugin->setBusesLayout(monoToStereo);
    else if (plugin->checkBusesLayoutSupported(stereoToStereo))
        plugin->setBusesLayout(stereoToStereo);

    plugin->setPlayConfigDetails(plugin->getTotalNumInputChannels(),
                                 plugin->getTotalNumOutputChannels(),
                                 sampleRate,
                                 maxBlockSize);
    plugin->prepareToPlay(sampleRate, maxBlockSize);

    instance = std::move(plugin);
    loadedDescription = description;
    preparedSampleRate = sampleRate;
    preparedBlockSize = maxBlockSize;
    outError.clear();
    return true;
}

void Vst3PluginHost::unloadPlugin()
{
    if (instance != nullptr)
    {
        instance->releaseResources();
        instance.reset();
    }
    loadedDescription = {};
    preparedSampleRate = 0.0;
    preparedBlockSize = 0;
}

int Vst3PluginHost::getTotalNumInputChannels() const noexcept
{
    return instance != nullptr ? instance->getTotalNumInputChannels() : 0;
}

int Vst3PluginHost::getTotalNumOutputChannels() const noexcept
{
    return instance != nullptr ? instance->getTotalNumOutputChannels() : 0;
}

int Vst3PluginHost::getLatencySamples() const noexcept
{
    return instance != nullptr ? instance->getLatencySamples() : 0;
}

int Vst3PluginHost::getNumPrograms() const noexcept
{
    return instance != nullptr ? instance->getNumPrograms() : 0;
}

juce::String Vst3PluginHost::getCurrentProgramName() const
{
    if (instance == nullptr || instance->getNumPrograms() <= 0)
        return {};
    return instance->getProgramName(instance->getCurrentProgram());
}

int Vst3PluginHost::getParameterCount() const noexcept
{
    return instance != nullptr ? static_cast<int>(instance->getParameters().size()) : 0;
}

void Vst3PluginHost::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    if (instance != nullptr)
        instance->processBlock(buffer, midiMessages);
}

bool Vst3PluginHost::captureState(juce::MemoryBlock& outState) const
{
    if (instance == nullptr)
        return false;

    outState.reset();
    instance->getStateInformation(outState);
    return outState.getSize() > 0;
}

bool Vst3PluginHost::restoreState(const juce::MemoryBlock& state, juce::String& outError)
{
    if (instance == nullptr)
    {
        outError = "No hay ninguna instancia VST3 cargada para restaurar estado.";
        return false;
    }

    if (state.getSize() == 0)
    {
        outError = "El bloque de estado VST3 está vacío.";
        return false;
    }

    instance->setStateInformation(state.getData(), static_cast<int>(state.getSize()));
    outError.clear();
    return true;
}
} // namespace omnitube
