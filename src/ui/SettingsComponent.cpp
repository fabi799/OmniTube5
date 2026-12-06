#include "ui/SettingsComponent.h"
#include "OmniTubeVersion.h"

namespace omnitube::ui
{
SettingsComponent::SettingsComponent(const AppPaths& paths,
                                     const AmpliTubeInstallationInfo& info)
    : appPaths(paths),
      ampliTubeInfo(info)
{
    inputSectionLabel.setText(
        juce::String::fromUTF8("Entrada de Guitarra y Aislamiento de Micrófono"),
        juce::dontSendNotification);
    inputSectionLabel.setFont(juce::FontOptions(15.0f, juce::Font::bold));
    inputSectionLabel.setColour(juce::Label::textColourId, colors::kAmber);
    addAndMakeVisible(inputSectionLabel);

    inputHintLabel.setText(
        juce::String::fromUTF8(
            "Si tienes guitarra y micrófono conectados en la misma interfaz (p. ej. Behringer UMC204HD), "
            "elige aquí (o en la barra superior) únicamente el canal físico de la guitarra. "
            "Tanto OmniTune como AmpliTube 5 VST3 recibirán solo ese canal."),
        juce::dontSendNotification);
    inputHintLabel.setFont(juce::FontOptions(12.5f));
    inputHintLabel.setColour(juce::Label::textColourId, colors::kTextSecondary);
    addAndMakeVisible(inputHintLabel);

    guitarInputLabel.setText("Canal de Guitarra (DI):", juce::dontSendNotification);
    guitarInputLabel.setColour(juce::Label::textColourId, colors::kTextPrimary);
    addAndMakeVisible(guitarInputLabel);

    guitarInputBox.onChange = [this]
    {
        const int idx = guitarInputBox.getSelectedId() - 1;
        if (idx >= 0 && onGuitarInputChannelSelected)
            onGuitarInputChannelSelected(idx);
    };
    addAndMakeVisible(guitarInputBox);

    openAudioSettingsButton.setButtonText("Ajustes de dispositivo de audio...");
    openAudioSettingsButton.onClick = [this]
    {
        if (onOpenAudioSettingsRequested)
            onOpenAudioSettingsRequested();
    };
    addAndMakeVisible(openAudioSettingsButton);

    profileSectionLabel.setText("Perfil y Arranque Seguro", juce::dontSendNotification);
    profileSectionLabel.setFont(juce::FontOptions(15.0f, juce::Font::bold));
    profileSectionLabel.setColour(juce::Label::textColourId, colors::kCopper);
    addAndMakeVisible(profileSectionLabel);

    guitarNameLabel.setText("Guitarra activa:", juce::dontSendNotification);
    guitarNameLabel.setColour(juce::Label::textColourId, colors::kTextPrimary);
    addAndMakeVisible(guitarNameLabel);

    guitarNameEditor.setTextToShowWhenEmpty("Ej. Fender Stratocaster / Les Paul...", colors::kTextSecondary);
    addAndMakeVisible(guitarNameEditor);

    saveGuitarNameButton.setButtonText("Guardar perfil");
    saveGuitarNameButton.onClick = [this]
    {
        if (onGuitarNameChanged)
            onGuitarNameChanged(guitarNameEditor.getText().trim());
    };
    addAndMakeVisible(saveGuitarNameButton);

    autoRestoreToggle.setButtonText(
        juce::String::fromUTF8("Cargar última escena validada al iniciar (siempre en MUTE seguro)"));
    autoRestoreToggle.onClick = [this]
    {
        if (onAutoRestoreChanged)
            onAutoRestoreChanged(autoRestoreToggle.getToggleState());
    };
    addAndMakeVisible(autoRestoreToggle);

    diagnosticsSectionLabel.setText(juce::String::fromUTF8("Diagnóstico real y rutas del sistema"),
                                    juce::dontSendNotification);
    diagnosticsSectionLabel.setFont(juce::FontOptions(15.0f, juce::Font::bold));
    diagnosticsSectionLabel.setColour(juce::Label::textColourId, colors::kAmber);
    addAndMakeVisible(diagnosticsSectionLabel);

    diagnosticsBox.setMultiLine(true);
    diagnosticsBox.setReadOnly(true);
    diagnosticsBox.setScrollbarsShown(true);
    diagnosticsBox.setFont(juce::FontOptions(12.5f));
    addAndMakeVisible(diagnosticsBox);

    copyDiagnosticsButton.setButtonText(juce::String::fromUTF8("Copiar diagnóstico"));
    copyDiagnosticsButton.onClick = [this]
    {
        juce::SystemClipboard::copyTextToClipboard(diagnosticsBox.getText());
        copyFeedbackLabel.setText(juce::String::fromUTF8("Diagnóstico copiado al portapapeles."),
                                  juce::dontSendNotification);
    };
    addAndMakeVisible(copyDiagnosticsButton);

    copyFeedbackLabel.setFont(juce::FontOptions(12.5f));
    copyFeedbackLabel.setColour(juce::Label::textColourId, colors::kOkGreen);
    addAndMakeVisible(copyFeedbackLabel);
}

void SettingsComponent::syncFromState(const AppSettingsData& settings,
                                      const juce::StringArray& inputChannelNames,
                                      int selectedInputChannel,
                                      const AudioTelemetrySnapshot& telemetry)
{
    if (inputChannelNames != lastChannelNames || guitarInputBox.getNumItems() == 0)
    {
        lastChannelNames = inputChannelNames;
        guitarInputBox.clear(juce::dontSendNotification);
        if (inputChannelNames.isEmpty())
        {
            guitarInputBox.addItem("IN 1 (Canal 1)", 1);
            guitarInputBox.addItem("IN 2 (Canal 2)", 2);
        }
        else
        {
            for (int i = 0; i < inputChannelNames.size(); ++i)
            {
                guitarInputBox.addItem("IN " + juce::String(i + 1) + " — " + inputChannelNames[i], i + 1);
            }
        }
    }

    const int desiredId = std::clamp(selectedInputChannel + 1, 1, std::max(1, guitarInputBox.getNumItems()));
    if (guitarInputBox.getSelectedId() != desiredId)
        guitarInputBox.setSelectedId(desiredId, juce::dontSendNotification);

    if (!guitarNameEditor.hasKeyboardFocus(true) && guitarNameEditor.getText() != settings.defaultGuitarName)
        guitarNameEditor.setText(settings.defaultGuitarName, juce::dontSendNotification);

    if (autoRestoreToggle.getToggleState() != settings.autoLoadLastSceneOnStartup)
        autoRestoreToggle.setToggleState(settings.autoLoadLastSceneOnStartup, juce::dontSendNotification);

    rebuildDiagnosticsText(telemetry);
}

void SettingsComponent::rebuildDiagnosticsText(const AudioTelemetrySnapshot& telemetry)
{
    juce::String text;
    text << kAppName << " v" << kVersionString
         << (kAsioCompiledIn ? " (WASAPI + ASIO compilado)\n" : " (WASAPI)\n")
         << "------------------------------------------------------------\n"
         << "Audio abierto: " << (telemetry.deviceOpen ? "SI" : "NO")
         << " | API: " << (telemetry.audioApiName.isNotEmpty() ? telemetry.audioApiName : juce::String("N/A"))
         << " | Dispositivo: " << (telemetry.deviceName.isNotEmpty() ? telemetry.deviceName : juce::String("Ninguno")) << "\n"
         << "Entrada Guitarra aislada: CH " << (telemetry.selectedGuitarInputChannel + 1)
         << " (" << telemetry.selectedGuitarInputName << ")\n"
         << "SampleRate: " << juce::String(telemetry.sampleRate, 0) << " Hz | Buffer: "
         << telemetry.bufferSize << " muestras | XRuns: " << telemetry.xrunCount
         << " | CPU: " << juce::String(telemetry.cpuUsagePercent, 1) << " %\n"
         << "Plugin VST3: " << (telemetry.pluginLoaded
                                    ? (telemetry.pluginName + " v" + telemetry.pluginVersion)
                                    : juce::String("No cargado"))
         << " | Latencia plugin: " << telemetry.pluginLatencySamples << " muestras\n"
         << "------------------------------------------------------------\n"
         << "Carpeta de datos de usuario: " << appPaths.getUserDataRoot().getFullPathName() << "\n"
         << "Carpeta de escenas OmniTube: " << appPaths.getScenesDir().getFullPathName() << "\n"
         << "AmpliTube 5 VST3 (solo lectura): "
         << (ampliTubeInfo.vst3Found ? ampliTubeInfo.vst3BundlePath.getFullPathName() : juce::String("No detectado")) << "\n"
         << "Presets AmpliTube 5 (solo lectura): "
         << (ampliTubeInfo.presetsDirectoryFound ? ampliTubeInfo.presetsDirectory.getFullPathName() : juce::String("No detectado"));

    if (diagnosticsBox.getText() != text)
        diagnosticsBox.setText(text, false);
}

void SettingsComponent::paint(juce::Graphics& g)
{
    g.fillAll(colors::kBackground);
}

void SettingsComponent::resized()
{
    auto b = getLocalBounds().reduced(16);

    inputSectionLabel.setBounds(b.removeFromTop(24));
    b.removeFromTop(4);
    inputHintLabel.setBounds(b.removeFromTop(38));
    b.removeFromTop(8);

    auto inputRow = b.removeFromTop(30);
    guitarInputLabel.setBounds(inputRow.removeFromLeft(165));
    guitarInputBox.setBounds(inputRow.removeFromLeft(290));
    inputRow.removeFromLeft(14);
    openAudioSettingsButton.setBounds(inputRow.removeFromLeft(230));

    b.removeFromTop(18);
    profileSectionLabel.setBounds(b.removeFromTop(24));
    b.removeFromTop(8);

    auto profileRow = b.removeFromTop(28);
    guitarNameLabel.setBounds(profileRow.removeFromLeft(120));
    guitarNameEditor.setBounds(profileRow.removeFromLeft(280));
    profileRow.removeFromLeft(10);
    saveGuitarNameButton.setBounds(profileRow.removeFromLeft(130));

    b.removeFromTop(8);
    autoRestoreToggle.setBounds(b.removeFromTop(24));

    b.removeFromTop(18);
    diagnosticsSectionLabel.setBounds(b.removeFromTop(24));
    b.removeFromTop(6);

    auto copyRow = b.removeFromBottom(30);
    copyDiagnosticsButton.setBounds(copyRow.removeFromLeft(165));
    copyRow.removeFromLeft(12);
    copyFeedbackLabel.setBounds(copyRow);

    b.removeFromBottom(8);
    diagnosticsBox.setBounds(b);
}
} // namespace omnitube::ui
