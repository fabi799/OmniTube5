#include "ui/MainComponent.h"
#include "OmniTubeVersion.h"
#include "core/AudioMath.h"

#include <iomanip>
#include <sstream>

namespace omnitube::ui
{
namespace
{
juce::String formatDb(float linear)
{
    const double db = math::linearToDbfs(linear);
    if (db <= math::kMinDbfs + 0.1)
        return "-inf dBFS";

    std::ostringstream oss;
    oss << std::fixed << std::setprecision(1) << db << " dBFS";
    return juce::String(oss.str());
}
} // namespace

MainComponent::MainComponent(AudioEngine& engine,
                             const StartupDecision& startup,
                             const AmpliTubeInstallationInfo& ampliTubeInfo)
    : audioEngine(engine),
      startupDecision(startup),
      ampliTubeStatus(ampliTubeInfo)
{
    setLookAndFeel(&lookAndFeel);

    titleLabel.setText(juce::String(kAppName) + " — " + kAppSubtitle, juce::dontSendNotification);
    titleLabel.setFont(juce::FontOptions(22.0f, juce::Font::bold));
    titleLabel.setColour(juce::Label::textColourId, colors::kAmber);
    addAndMakeVisible(titleLabel);

    versionLabel.setText(
        "v" + juce::String(kVersionString)
            + (kAsioCompiledIn ? " | WASAPI + ASIO" : " | WASAPI (ASIO deshabilitado)"),
        juce::dontSendNotification);
    versionLabel.setFont(juce::FontOptions(13.0f));
    versionLabel.setColour(juce::Label::textColourId, colors::kTextSecondary);
    versionLabel.setJustificationType(juce::Justification::centredRight);
    addAndMakeVisible(versionLabel);

    if (startupDecision.blockPluginAutoLoad)
    {
        safeModeBanner.setText(startupDecision.diagnosticSummary, juce::dontSendNotification);
        safeModeBanner.setColour(juce::Label::backgroundColourId, colors::kErrorRed.withAlpha(0.25f));
        safeModeBanner.setColour(juce::Label::textColourId, colors::kTextPrimary);
        safeModeBanner.setColour(juce::Label::outlineColourId, colors::kErrorRed);
        addAndMakeVisible(safeModeBanner);
    }

    emergencyMuteButton.setButtonText("MUTE DE EMERGENCIA (ACTIVO)");
    emergencyMuteButton.onClick = [this]
    {
        audioEngine.setEmergencyMute(!audioEngine.isEmergencyMuted());
        updateMuteVisualState();
    };
    addAndMakeVisible(emergencyMuteButton);

    monitorToggle.setButtonText("Monitorización software (evitar duplicar con UMC204HD directo)");
    monitorToggle.setToggleState(audioEngine.isSoftwareMonitoringEnabled(), juce::dontSendNotification);
    monitorToggle.onClick = [this]
    {
        audioEngine.setSoftwareMonitoringEnabled(monitorToggle.getToggleState());
    };
    addAndMakeVisible(monitorToggle);

    outputGainLabel.setText("Ganancia de salida", juce::dontSendNotification);
    outputGainLabel.setColour(juce::Label::textColourId, colors::kTextSecondary);
    addAndMakeVisible(outputGainLabel);

    outputGainSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    outputGainSlider.setRange(0.0, 1.0, 0.01);
    outputGainSlider.setValue(audioEngine.getOutputGainLinear(), juce::dontSendNotification);
    outputGainSlider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 64, 24);
    outputGainSlider.onValueChange = [this]
    {
        audioEngine.setOutputGainLinear(static_cast<float>(outputGainSlider.getValue()));
    };
    addAndMakeVisible(outputGainSlider);

    audioSettingsButton.setButtonText("Ajustes de audio...");
    audioSettingsButton.onClick = [this] { openAudioSettingsDialog(); };
    addAndMakeVisible(audioSettingsButton);

    resetClipButton.setButtonText("Reiniciar clip");
    resetClipButton.onClick = [this] { audioEngine.resetClipIndicators(); };
    addAndMakeVisible(resetClipButton);

    audioDeviceInfoLabel.setFont(juce::FontOptions(14.0f));
    audioDeviceInfoLabel.setJustificationType(juce::Justification::topLeft);
    addAndMakeVisible(audioDeviceInfoLabel);

    diMeterLabel.setFont(juce::FontOptions(14.0f));
    addAndMakeVisible(diMeterLabel);

    outMeterLabel.setFont(juce::FontOptions(14.0f));
    addAndMakeVisible(outMeterLabel);

    juce::String atSummary;
    atSummary << "Detección local de AmpliTube 5 (solo lectura):\n"
              << "  • Standalone: "
              << (ampliTubeStatus.standaloneFound ? ampliTubeStatus.standaloneExecutable.getFullPathName() : "No detectado")
              << "\n  • Plugin VST3: "
              << (ampliTubeStatus.vst3Found ? ampliTubeStatus.vst3BundlePath.getFullPathName() : "No detectado")
              << "\n  • Carpeta de presets: "
              << (ampliTubeStatus.presetsDirectoryFound ? ampliTubeStatus.presetsDirectory.getFullPathName() : "No detectada");
    ampliTubeStatusLabel.setText(atSummary, juce::dontSendNotification);
    ampliTubeStatusLabel.setFont(juce::FontOptions(13.5f));
    ampliTubeStatusLabel.setColour(juce::Label::textColourId, colors::kTextSecondary);
    ampliTubeStatusLabel.setJustificationType(juce::Justification::topLeft);
    addAndMakeVisible(ampliTubeStatusLabel);

    updateMuteVisualState();
    setSize(920, 560);
    startTimerHz(20);
}

MainComponent::~MainComponent()
{
    stopTimer();
    setLookAndFeel(nullptr);
}

void MainComponent::updateMuteVisualState()
{
    const bool muted = audioEngine.isEmergencyMuted();
    emergencyMuteButton.setButtonText(muted ? "MUTE DE EMERGENCIA (ACTIVO)" : "MUTE DE EMERGENCIA");
    emergencyMuteButton.setColour(juce::TextButton::buttonColourId,
                                  muted ? colors::kErrorRed : colors::kPanel);
    emergencyMuteButton.setColour(juce::TextButton::textColourOffId, colors::kTextPrimary);
}

void MainComponent::openAudioSettingsDialog()
{
    auto selector = std::make_unique<juce::AudioDeviceSelectorComponent>(
        audioEngine.getDeviceManager(),
        1, 2,
        2, 2,
        false, false,
        true, false);
    selector->setSize(520, 420);

    juce::DialogWindow::LaunchOptions options;
    options.content.setOwned(selector.release());
    options.dialogTitle = "Ajustes de dispositivo de audio — OmniTube 5";
    options.dialogBackgroundColour = colors::kPanel;
    options.escapeKeyTriggersCloseButton = true;
    options.useNativeTitleBar = true;
    options.resizable = true;
    options.launchAsync();
}

void MainComponent::timerCallback()
{
    latestTelemetry = audioEngine.getTelemetrySnapshot();
    updateMuteVisualState();

    juce::String devText;
    if (latestTelemetry.deviceOpen)
    {
        const double latencyInMs = (latestTelemetry.sampleRate > 0.0)
            ? (1000.0 * latestTelemetry.reportedInputLatencySamples / latestTelemetry.sampleRate)
            : 0.0;
        const double latencyOutMs = (latestTelemetry.sampleRate > 0.0)
            ? (1000.0 * latestTelemetry.reportedOutputLatencySamples / latestTelemetry.sampleRate)
            : 0.0;

        devText << "Dispositivo activo: " << latestTelemetry.deviceName
                << " (" << latestTelemetry.audioApiName << ")\n"
                << "Frecuencia: " << juce::String(latestTelemetry.sampleRate, 0) << " Hz"
                << " | Buffer: " << latestTelemetry.bufferSize << " muestras"
                << " | Latencia reportada (E/S): "
                << juce::String(latencyInMs, 1) << " / " << juce::String(latencyOutMs, 1) << " ms\n"
                << "CPU audio: " << juce::String(latestTelemetry.cpuUsagePercent, 1) << " %"
                << " | XRuns: " << latestTelemetry.xrunCount
                << " | Bloques: " << juce::String(static_cast<juce::int64>(latestTelemetry.blocksProcessed));
    }
    else
    {
        devText = "Dispositivo de audio: ninguno activo. Abre 'Ajustes de audio...' para seleccionar tu interfaz.";
    }
    audioDeviceInfoLabel.setText(devText, juce::dontSendNotification);

    diMeterLabel.setText(
        "Entrada DI — RMS: " + formatDb(latestTelemetry.diRms)
            + " | Pico: " + formatDb(latestTelemetry.diPeak)
            + (latestTelemetry.diClipped ? " [CLIP]" : ""),
        juce::dontSendNotification);
    diMeterLabel.setColour(juce::Label::textColourId,
                           latestTelemetry.diClipped ? colors::kErrorRed : colors::kOkGreen);

    outMeterLabel.setText(
        "Salida estéreo — RMS: " + formatDb(latestTelemetry.outRms)
            + " | Pico: " + formatDb(latestTelemetry.outPeak)
            + (latestTelemetry.outClipped ? " [CLIP]" : ""),
        juce::dontSendNotification);
    outMeterLabel.setColour(juce::Label::textColourId,
                            latestTelemetry.outClipped ? colors::kErrorRed : colors::kAmber);

    repaint();
}

void MainComponent::paint(juce::Graphics& g)
{
    g.fillAll(colors::kBackground);

    const auto area = getLocalBounds().reduced(16);
    g.setColour(colors::kPanelBorder);
    g.drawRoundedRectangle(area.toFloat(), 6.0f, 1.0f);
}

void MainComponent::resized()
{
    auto bounds = getLocalBounds().reduced(24);

    auto header = bounds.removeFromTop(34);
    versionLabel.setBounds(header.removeFromRight(280));
    titleLabel.setBounds(header);

    bounds.removeFromTop(10);

    if (startupDecision.blockPluginAutoLoad)
    {
        safeModeBanner.setBounds(bounds.removeFromTop(48));
        bounds.removeFromTop(10);
    }

    auto controlBar = bounds.removeFromTop(36);
    emergencyMuteButton.setBounds(controlBar.removeFromLeft(250));
    controlBar.removeFromLeft(12);
    audioSettingsButton.setBounds(controlBar.removeFromLeft(160));
    controlBar.removeFromLeft(12);
    resetClipButton.setBounds(controlBar.removeFromLeft(120));

    bounds.removeFromTop(10);
    monitorToggle.setBounds(bounds.removeFromTop(26));

    bounds.removeFromTop(8);
    auto gainRow = bounds.removeFromTop(28);
    outputGainLabel.setBounds(gainRow.removeFromLeft(140));
    outputGainSlider.setBounds(gainRow.removeFromLeft(360));

    bounds.removeFromTop(16);
    audioDeviceInfoLabel.setBounds(bounds.removeFromTop(72));

    bounds.removeFromTop(10);
    diMeterLabel.setBounds(bounds.removeFromTop(26));
    bounds.removeFromTop(6);
    outMeterLabel.setBounds(bounds.removeFromTop(26));

    bounds.removeFromTop(20);
    ampliTubeStatusLabel.setBounds(bounds.removeFromTop(96));
}
} // namespace omnitube::ui
