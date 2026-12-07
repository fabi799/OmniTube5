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
        outError = juce::String::fromUTF8("La ruta VST3 no existe: ") + vst3Path.getFullPathName();
        return false;
    }

    auto* format = formatManager.getFormat(0);
    if (format == nullptr)
    {
        outError = juce::String::fromUTF8("VST3PluginFormat no está disponible en AudioPluginFormatManager.");
        return false;
    }

    juce::OwnedArray<juce::PluginDescription> found;
    format->findAllTypesForFile(found, vst3Path.getFullPathName());
    if (found.isEmpty())
    {
        outError = juce::String::fromUTF8("No se descubrió ningún plugin VST3 válido en: ")
                 + vst3Path.getFullPathName();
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

bool Vst3PluginHost::scanVst3InSubprocess(const juce::File& workerExe,
                                          const juce::File& vst3Path,
                                          std::vector<juce::PluginDescription>& outDescriptions,
                                          juce::String& outError,
                                          int timeoutMs)
{
    outDescriptions.clear();

    if (!workerExe.existsAsFile())
    {
        outError = juce::String::fromUTF8("No se encontró OmniTube5ScanWorker.exe en: ")
                 + workerExe.getFullPathName();
        return false;
    }

    if (!vst3Path.exists())
    {
        outError = juce::String::fromUTF8("La ruta VST3 no existe: ") + vst3Path.getFullPathName();
        return false;
    }

    const auto tempXml = juce::File::getSpecialLocation(juce::File::tempDirectory)
                             .getChildFile("omnitube5_scan_"
                                           + juce::String::toHexString(juce::Random::getSystemRandom().nextInt64())
                                           + ".xml");

    juce::StringArray args;
    args.add(workerExe.getFullPathName());
    args.add("--vst3");
    args.add(vst3Path.getFullPathName());
    args.add("--out");
    args.add(tempXml.getFullPathName());

    juce::ChildProcess worker;
    if (!worker.start(args, juce::ChildProcess::wantStdOut | juce::ChildProcess::wantStdErr))
    {
        outError = juce::String::fromUTF8("No se pudo iniciar el subproceso de escaneo VST3.");
        return false;
    }

    if (!worker.waitForProcessToFinish(timeoutMs))
    {
        worker.kill();
        tempXml.deleteFile();
        outError = juce::String::fromUTF8("El escaneo VST3 superó el tiempo límite (")
                 + juce::String(timeoutMs) + " ms) y fue terminado de forma segura.";
        return false;
    }

    const auto exitCode = worker.getExitCode();
    const auto workerOutput = worker.readAllProcessOutput().trim();

    if (exitCode != 0)
    {
        tempXml.deleteFile();
        outError = juce::String::fromUTF8("El subproceso de escaneo VST3 falló (código ")
                 + juce::String(exitCode) + "): "
                 + (workerOutput.isNotEmpty() ? workerOutput : juce::String("sin detalles"));
        return false;
    }

    if (!tempXml.existsAsFile())
    {
        outError = juce::String::fromUTF8("El subproceso de escaneo finalizó sin generar el archivo de resultados XML.");
        return false;
    }

    const auto xmlText = tempXml.loadFileAsString();
    tempXml.deleteFile();

    auto parsedXml = juce::XmlDocument::parse(xmlText);
    if (parsedXml == nullptr || !parsedXml->hasTagName("VST3ScanResult"))
    {
        outError = juce::String::fromUTF8("El archivo XML del subproceso de escaneo es inválido.");
        return false;
    }

    for (auto* child : parsedXml->getChildIterator())
    {
        if (child != nullptr && child->hasTagName("PLUGIN"))
        {
            juce::PluginDescription desc;
            if (desc.loadFromXml(*child))
                outDescriptions.push_back(std::move(desc));
        }
    }

    if (outDescriptions.empty())
    {
        outError = juce::String::fromUTF8("No se encontraron descripciones VST3 válidas en el resultado del escaneo.");
        return false;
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

    const double sr = (sampleRate > 0.0) ? sampleRate : 48000.0;
    const int bs = (maxBlockSize > 0) ? maxBlockSize : 256;

    juce::String createError;
    auto plugin = formatManager.createPluginInstance(description, sr, bs, createError);
    if (plugin == nullptr)
    {
        outError = juce::String::fromUTF8("Error al instanciar plugin VST3: ")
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
                                 sr,
                                 bs);
    if (attachedPlayHead != nullptr)
        plugin->setPlayHead(attachedPlayHead);
    plugin->prepareToPlay(sr, bs);

    instance = std::move(plugin);
    loadedDescription = description;
    preparedSampleRate = sr;
    preparedBlockSize = bs;
    outError.clear();
    return true;
}

bool Vst3PluginHost::loadPluginInstanceForTest(std::unique_ptr<juce::AudioPluginInstance> testInstance,
                                               const juce::PluginDescription& description,
                                               double sampleRate,
                                               int maxBlockSize)
{
    unloadPlugin();
    if (testInstance == nullptr)
        return false;

    const double sr = (sampleRate > 0.0) ? sampleRate : 48000.0;
    const int bs = (maxBlockSize > 0) ? maxBlockSize : 256;

    testInstance->setPlayConfigDetails(testInstance->getTotalNumInputChannels(),
                                       testInstance->getTotalNumOutputChannels(),
                                       sr,
                                       bs);
    if (attachedPlayHead != nullptr)
        testInstance->setPlayHead(attachedPlayHead);
    testInstance->prepareToPlay(sr, bs);

    instance = std::move(testInstance);
    loadedDescription = description;
    preparedSampleRate = sr;
    preparedBlockSize = bs;
    return true;
}

bool Vst3PluginHost::prepareForAudio(double sampleRate, int maxBlockSize)
{
    if (instance == nullptr)
        return false;

    const double sr = (sampleRate > 0.0) ? sampleRate : 48000.0;
    const int bs = (maxBlockSize > 0) ? maxBlockSize : 256;

    if (sr == preparedSampleRate && bs == preparedBlockSize)
        return true;

    instance->releaseResources();
    instance->setPlayConfigDetails(instance->getTotalNumInputChannels(),
                                   instance->getTotalNumOutputChannels(),
                                   sr,
                                   bs);
    instance->prepareToPlay(sr, bs);
    preparedSampleRate = sr;
    preparedBlockSize = bs;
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

void Vst3PluginHost::setPlayHead(juce::AudioPlayHead* playHead)
{
    attachedPlayHead = playHead;
    if (instance != nullptr)
        instance->setPlayHead(playHead);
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
        outError = juce::String::fromUTF8("No hay ninguna instancia VST3 cargada para restaurar estado.");
        return false;
    }

    if (state.getSize() == 0)
    {
        outError = juce::String::fromUTF8("El bloque de estado VST3 está vacío.");
        return false;
    }

    instance->setStateInformation(state.getData(), static_cast<int>(state.getSize()));
    outError.clear();
    return true;
}
} // namespace omnitube
