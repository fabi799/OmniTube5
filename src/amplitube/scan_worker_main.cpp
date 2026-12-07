#include "amplitube/Vst3PluginHost.h"
#include "core/RecoveryJournal.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <iostream>
#include <string>
#include <vector>

#if JUCE_WINDOWS
 #include <windows.h>
#endif

// Isolated out-of-process VST3 plugin scanner (PROJECT_SPEC.md §8.2, §32.1).
// Usage: OmniTube5ScanWorker.exe --vst3 "<path>" --out "<output_xml_path>"
int main(int argc, char** argv)
{
#if JUCE_WINDOWS
    // Suppress Windows "Bad Image (0xc000012f)" and critical-error modal popups when scanning corrupt/invalid VST3 DLLs
    const UINT errMode = SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX | SEM_NOOPENFILEERRORBOX;
    SetErrorMode(errMode);
    DWORD prevThreadMode = 0;
    SetThreadErrorMode(errMode, &prevThreadMode);
#endif

    juce::ScopedJuceInitialiser_GUI juceGuiInit;

    juce::String vst3Path;
    juce::String outXmlPath;

    for (int i = 1; i + 1 < argc; ++i)
    {
        const std::string flag = argv[i];
        if (flag == "--vst3")
            vst3Path = juce::String::fromUTF8(argv[++i]);
        else if (flag == "--out")
            outXmlPath = juce::String::fromUTF8(argv[++i]);
    }

    if (vst3Path.isEmpty() || outXmlPath.isEmpty())
    {
        std::cerr << "Uso: OmniTube5ScanWorker --vst3 <ruta.vst3> --out <salida.xml>" << std::endl;
        return 2;
    }

    omnitube::Vst3PluginHost scanner;
    std::vector<juce::PluginDescription> descriptions;
    juce::String err;

    if (!scanner.scanVst3File(juce::File(vst3Path), descriptions, err))
    {
        std::cerr << err.toStdString() << std::endl;
        return 1;
    }

    juce::XmlElement root("VST3ScanResult");
    for (const auto& desc : descriptions)
    {
        if (auto pluginXml = desc.createXml())
            root.addChildElement(pluginXml.release());
    }

    const auto xmlString = root.toString();
    if (!omnitube::RecoveryJournal::writeAtomicTextFile(juce::File(outXmlPath), xmlString))
    {
        std::cerr << "No se pudo escribir el resultado XML en: " << outXmlPath.toStdString() << std::endl;
        return 3;
    }

    return 0;
}
