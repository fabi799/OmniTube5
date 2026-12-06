#include "ui/MainComponent.h"
#include "OmniTubeVersion.h"
#include "amplitube/StandaloneLauncher.h"
#include "amplitube/Vst3PluginHost.h"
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
                             RecoveryJournal& journal,
                             const StartupDecision& startup,
                             const AmpliTubeInstallationInfo& ampliTubeInfo)
    : audioEngine(engine),
      recoveryJournal(journal),
      startupDecision(startup),
      ampliTubeStatus(ampliTubeInfo),
      safeModeBannerVisible(startup.blockPluginAutoLoad)
{
    setLookAndFeel(&lookAndFeel);

    titleLabel.setText(juce::String(kAppName) + juce::String::fromUTF8(" — ") + kAppSubtitle,
                       juce::dontSendNotification);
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

    // Safe Mode recovery banner (§32.1)
    safeModeBanner.setText(startupDecision.diagnosticSummary, juce::dontSendNotification);
    safeModeBanner.setColour(juce::Label::backgroundColourId, colors::kErrorRed.withAlpha(0.25f));
    safeModeBanner.setColour(juce::Label::textColourId, colors::kTextPrimary);
    safeModeBanner.setColour(juce::Label::outlineColourId, colors::kErrorRed);
    addChildComponent(safeModeBanner);

    safeModeRestoreButton.setButtonText(juce::String::fromUTF8("Recuperar último validado"));
    safeModeRestoreButton.onClick = [this]
    {
        recoveryJournal.clearPendingAttemptMarker();
        safeModeBannerVisible = false;
        handleRestoreLastValidated();
        resized();
    };
    addChildComponent(safeModeRestoreButton);

    safeModeContinueButton.setButtonText("Continuar sin plugin");
    safeModeContinueButton.onClick = [this]
    {
        recoveryJournal.clearPendingAttemptMarker();
        safeModeBannerVisible = false;
        rigStatusMessage = juce::String::fromUTF8("Modo seguro reconocido: sesión limpia sin plugin.");
        resized();
    };
    addChildComponent(safeModeContinueButton);

    // Master & safety bar
    emergencyMuteButton.setButtonText("MUTE DE EMERGENCIA (ACTIVO)");
    emergencyMuteButton.onClick = [this]
    {
        audioEngine.setEmergencyMute(!audioEngine.isEmergencyMuted());
        updateMuteVisualState();
    };
    addAndMakeVisible(emergencyMuteButton);

    audioSettingsButton.setButtonText("Ajustes de audio...");
    audioSettingsButton.onClick = [this] { openAudioSettingsDialog(); };
    addAndMakeVisible(audioSettingsButton);

    resetClipButton.setButtonText("Reiniciar clip");
    resetClipButton.onClick = [this] { audioEngine.resetClipIndicators(); };
    addAndMakeVisible(resetClipButton);

    monitorToggle.setButtonText(
        juce::String::fromUTF8("Monitorización software (en UMC204HD pon MIX en PB para evitar doble señal)"));
    monitorToggle.setToggleState(audioEngine.isSoftwareMonitoringEnabled(), juce::dontSendNotification);
    monitorToggle.onClick = [this]
    {
        audioEngine.setSoftwareMonitoringEnabled(monitorToggle.getToggleState());
    };
    addAndMakeVisible(monitorToggle);

    inputGainLabel.setText("Ganancia entrada DI", juce::dontSendNotification);
    inputGainLabel.setColour(juce::Label::textColourId, colors::kTextSecondary);
    addAndMakeVisible(inputGainLabel);

    inputGainSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    inputGainSlider.setRange(0.0, 2.0, 0.01);
    inputGainSlider.setValue(audioEngine.getInputGainLinear(), juce::dontSendNotification);
    inputGainSlider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 58, 24);
    inputGainSlider.onValueChange = [this]
    {
        audioEngine.setInputGainLinear(static_cast<float>(inputGainSlider.getValue()));
    };
    addAndMakeVisible(inputGainSlider);

    outputGainLabel.setText("Ganancia salida", juce::dontSendNotification);
    outputGainLabel.setColour(juce::Label::textColourId, colors::kTextSecondary);
    addAndMakeVisible(outputGainLabel);

    outputGainSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    outputGainSlider.setRange(0.0, 1.0, 0.01);
    outputGainSlider.setValue(audioEngine.getOutputGainLinear(), juce::dontSendNotification);
    outputGainSlider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 58, 24);
    outputGainSlider.onValueChange = [this]
    {
        audioEngine.setOutputGainLinear(static_cast<float>(outputGainSlider.getValue()));
    };
    addAndMakeVisible(outputGainSlider);

    // Rig / AmpliTube 5 VST3 controls
    rigHeaderLabel.setText("Rig / AmpliTube 5 (VST3 & Standalone)", juce::dontSendNotification);
    rigHeaderLabel.setFont(juce::FontOptions(16.0f, juce::Font::bold));
    rigHeaderLabel.setColour(juce::Label::textColourId, colors::kCopper);
    addAndMakeVisible(rigHeaderLabel);

    loadVst3Button.setButtonText("Cargar AmpliTube 5 (VST3)");
    loadVst3Button.onClick = [this] { handleLoadAmpliTubeVst3(); };
    addAndMakeVisible(loadVst3Button);

    unloadVst3Button.setButtonText("Descargar VST3");
    unloadVst3Button.onClick = [this] { handleUnloadAmpliTubeVst3(); };
    addAndMakeVisible(unloadVst3Button);

    openEditorButton.setButtonText("Abrir editor AmpliTube 5");
    openEditorButton.onClick = [this] { handleOpenPluginEditor(); };
    addAndMakeVisible(openEditorButton);

    bypassVst3Toggle.setButtonText("Bypass VST3");
    bypassVst3Toggle.setToggleState(audioEngine.isPluginBypassed(), juce::dontSendNotification);
    bypassVst3Toggle.onClick = [this]
    {
        audioEngine.setPluginBypassed(bypassVst3Toggle.getToggleState());
    };
    addAndMakeVisible(bypassVst3Toggle);

    captureSnapshotButton.setButtonText("Guardar snapshot VST3");
    captureSnapshotButton.onClick = [this] { handleCaptureSnapshot(); };
    addAndMakeVisible(captureSnapshotButton);

    restoreSnapshotButton.setButtonText(juce::String::fromUTF8("Restaurar último validado"));
    restoreSnapshotButton.onClick = [this] { handleRestoreLastValidated(); };
    addAndMakeVisible(restoreSnapshotButton);

    rigStatusMessage = "Sin plugin VST3 cargado. Pulsa 'Cargar AmpliTube 5 (VST3)' para iniciar.";
    rigStatusLabel.setText(rigStatusMessage, juce::dontSendNotification);
    rigStatusLabel.setFont(juce::FontOptions(13.5f));
    rigStatusLabel.setColour(juce::Label::textColourId, colors::kTextPrimary);
    addAndMakeVisible(rigStatusLabel);

    // Standalone handoff & read-only folders
    launchStandaloneButton.setButtonText("Abrir AmpliTube 5 Standalone");
    launchStandaloneButton.onClick = [this] { handleLaunchStandalone(); };
    addAndMakeVisible(launchStandaloneButton);

    reclaimAudioButton.setButtonText("Recuperar audio");
    reclaimAudioButton.onClick = [this] { handleReclaimAudio(); };
    addAndMakeVisible(reclaimAudioButton);

    openInstallFolderButton.setButtonText(juce::String::fromUTF8("Carpeta instalación"));
    openInstallFolderButton.onClick = [this]
    {
        if (ampliTubeStatus.standaloneFound)
            StandaloneLauncher::revealDirectoryInExplorer(ampliTubeStatus.standaloneExecutable.getParentDirectory());
    };
    addAndMakeVisible(openInstallFolderButton);

    openPresetsFolderButton.setButtonText("Carpeta presets (solo lectura)");
    openPresetsFolderButton.onClick = [this]
    {
        if (ampliTubeStatus.presetsDirectoryFound)
            StandaloneLauncher::revealDirectoryInExplorer(ampliTubeStatus.presetsDirectory);
    };
    addAndMakeVisible(openPresetsFolderButton);

    // Live telemetry labels
    audioDeviceInfoLabel.setFont(juce::FontOptions(14.0f));
    audioDeviceInfoLabel.setJustificationType(juce::Justification::topLeft);
    addAndMakeVisible(audioDeviceInfoLabel);

    diMeterLabel.setFont(juce::FontOptions(14.0f));
    addAndMakeVisible(diMeterLabel);

    outMeterLabel.setFont(juce::FontOptions(14.0f));
    addAndMakeVisible(outMeterLabel);

    juce::String atSummary;
    atSummary << juce::String::fromUTF8("Detección local de AmpliTube 5 (solo lectura):\n")
              << "  - Standalone: "
              << (ampliTubeStatus.standaloneFound ? ampliTubeStatus.standaloneExecutable.getFullPathName() : "No detectado")
              << "\n  - Plugin VST3: "
              << (ampliTubeStatus.vst3Found ? ampliTubeStatus.vst3BundlePath.getFullPathName() : "No detectado")
              << "\n  - Carpeta de presets: "
              << (ampliTubeStatus.presetsDirectoryFound ? ampliTubeStatus.presetsDirectory.getFullPathName() : "No detectada");
    ampliTubeStatusLabel.setText(atSummary, juce::dontSendNotification);
    ampliTubeStatusLabel.setFont(juce::FontOptions(13.0f));
    ampliTubeStatusLabel.setColour(juce::Label::textColourId, colors::kTextSecondary);
    ampliTubeStatusLabel.setJustificationType(juce::Justification::topLeft);
    addAndMakeVisible(ampliTubeStatusLabel);

    updateMuteVisualState();
    updateControlStates();
    setSize(980, 680);
    startTimerHz(20);
}

MainComponent::~MainComponent()
{
    stopTimer();
    closePluginEditorWindow();
    audioEngine.unloadVst3Plugin();
    setLookAndFeel(nullptr);
}

juce::File MainComponent::findScanWorkerExecutable() const
{
    const auto appDir = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory();
    return appDir.getChildFile("OmniTube5ScanWorker.exe");
}

void MainComponent::closePluginEditorWindow()
{
    editorWindow.reset();
}

void MainComponent::handleLoadAmpliTubeVst3()
{
    if (!ampliTubeStatus.vst3Found)
    {
        rigStatusMessage = "No se ha detectado AmpliTube 5.vst3 en el equipo.";
        updateControlStates();
        return;
    }

    if (audioEngine.isSuspendedForExternalApp())
    {
        rigStatusMessage = "Recupera primero el dispositivo de audio antes de cargar el VST3.";
        updateControlStates();
        return;
    }

    closePluginEditorWindow();

    std::vector<juce::PluginDescription> descriptions;
    juce::String err;
    const auto workerExe = findScanWorkerExecutable();

    bool scanned = false;
    if (workerExe.existsAsFile())
    {
        scanned = Vst3PluginHost::scanVst3InSubprocess(workerExe, ampliTubeStatus.vst3BundlePath, descriptions, err);
    }
    else
    {
        Vst3PluginHost fallbackScanner;
        scanned = fallbackScanner.scanVst3File(ampliTubeStatus.vst3BundlePath, descriptions, err);
    }

    if (!scanned || descriptions.empty())
    {
        rigStatusMessage = "Error en escaneo VST3: " + err;
        updateControlStates();
        return;
    }

    const auto& desc = descriptions.front();
    const juce::String sceneId = "amplitube-active-session";

    // Write pending-attempt marker BEFORE instantiating in-process VST3 (§32.1)
    recoveryJournal.beginCandidateAttempt(sceneId, desc.name, desc.version, "loadPlugin");

    if (!audioEngine.loadVst3Plugin(desc, err))
    {
        recoveryJournal.recordAttemptFailure(err);
        rigStatusMessage = "Error al cargar AmpliTube 5 VST3: " + err;
        updateControlStates();
        return;
    }

    recoveryJournal.updateAttemptStage("stabilizing");
    awaitingPluginValidation = true;
    pendingValidationSceneId = sceneId;
    rigStatusMessage = "AmpliTube 5 cargado (" + desc.version + ") — esperando estabilización de audio...";
    updateControlStates();
}

void MainComponent::handleUnloadAmpliTubeVst3()
{
    closePluginEditorWindow();
    audioEngine.unloadVst3Plugin();
    awaitingPluginValidation = false;
    pendingValidationSceneId.clear();
    rigStatusMessage = "Plugin VST3 descargado de forma segura.";
    updateControlStates();
}

void MainComponent::handleOpenPluginEditor()
{
    auto* plugin = audioEngine.getActivePluginInstance();
    if (plugin == nullptr)
        return;

    if (editorWindow != nullptr)
    {
        editorWindow->setVisible(true);
        editorWindow->toFront(true);
        return;
    }

    auto* editor = plugin->createEditorIfNeeded();
    if (editor == nullptr)
    {
        rigStatusMessage = "El plugin cargado no expone un editor gráfico nativo.";
        updateControlStates();
        return;
    }

    editorWindow = std::make_unique<PluginEditorWindow>(
        "AmpliTube 5 — Editor nativo (OmniTube 5)",
        editor,
        [this] { closePluginEditorWindow(); });
}

void MainComponent::handleCaptureSnapshot()
{
    if (!audioEngine.isPluginLoaded())
        return;

    juce::MemoryBlock stateBytes;
    if (!audioEngine.capturePluginState(stateBytes))
    {
        rigStatusMessage = "No se pudo capturar el estado VST3 actual.";
        updateControlStates();
        return;
    }

    const auto snap = audioEngine.getTelemetrySnapshot();
    SceneSnapshotMetadata meta;
    meta.sceneId = "user-snapshot";
    meta.sceneName = "Snapshot AmpliTube 5";
    meta.pluginId = snap.pluginName;
    meta.pluginManufacturer = "IK Multimedia";
    meta.pluginVersion = snap.pluginVersion;

    juce::String err;
    recoveryJournal.beginCandidateAttempt(meta.sceneId, snap.pluginName, snap.pluginVersion, "captureSnapshot");
    if (!recoveryJournal.saveCandidatePayload(meta, stateBytes, err))
    {
        recoveryJournal.recordAttemptFailure(err);
        rigStatusMessage = "Error guardando snapshot: " + err;
        updateControlStates();
        return;
    }

    const int blocks = std::max(1, static_cast<int>(snap.pluginBlocksProcessed));
    const bool finiteOk = (snap.nonFiniteBlocks == 0);
    if (!recoveryJournal.markCandidateValidated(meta.sceneId, blocks, finiteOk, err))
    {
        recoveryJournal.recordAttemptFailure(err);
        rigStatusMessage = "Error validando snapshot: " + err;
        updateControlStates();
        return;
    }

    rigStatusMessage = "Snapshot VST3 guardado y validado (" + juce::String(static_cast<int>(stateBytes.getSize()))
                     + " bytes, SHA-256 verificado).";
    updateControlStates();
}

void MainComponent::handleRestoreLastValidated()
{
    juce::MemoryBlock stateBytes;
    SceneSnapshotMetadata meta;
    juce::String err;

    if (!recoveryJournal.loadLastKnownGoodPayload(stateBytes, meta, err))
    {
        if (!recoveryJournal.rollbackToPreviousValidated(err)
            || !recoveryJournal.loadLastKnownGoodPayload(stateBytes, meta, err))
        {
            rigStatusMessage = "No hay ningún estado validado disponible: " + err;
            updateControlStates();
            return;
        }
    }

    if (!audioEngine.isPluginLoaded())
    {
        handleLoadAmpliTubeVst3();
        if (!audioEngine.isPluginLoaded())
            return;
    }

    recoveryJournal.beginCandidateAttempt(meta.sceneId, meta.pluginId, meta.pluginVersion, "restoreState");
    if (!audioEngine.restorePluginState(stateBytes, err))
    {
        recoveryJournal.recordAttemptFailure(err);
        rigStatusMessage = "Error restaurando estado VST3: " + err;
        updateControlStates();
        return;
    }

    recoveryJournal.updateAttemptStage("stabilizing");
    awaitingPluginValidation = true;
    pendingValidationSceneId = meta.sceneId;
    rigStatusMessage = "Estado validado restaurado (" + juce::String(static_cast<int>(stateBytes.getSize()))
                     + " bytes) — verificando estabilidad...";
    updateControlStates();
}

void MainComponent::handleLaunchStandalone()
{
    if (!ampliTubeStatus.standaloneFound)
    {
        rigStatusMessage = "AmpliTube 5 Standalone no detectado en el equipo.";
        updateControlStates();
        return;
    }

    // Avoid running VST3 and Standalone simultaneously by default (§8.3) and release ASIO (§8.1)
    closePluginEditorWindow();
    if (audioEngine.isPluginLoaded())
        audioEngine.unloadVst3Plugin();
    audioEngine.suspendForExternalApp();

    juce::String err;
    if (!StandaloneLauncher::launchStandalone(ampliTubeStatus.standaloneExecutable, err))
    {
        rigStatusMessage = "Error al abrir AmpliTube 5 Standalone: " + err;
    }
    else
    {
        rigStatusMessage = "Dispositivo de audio liberado y AmpliTube 5 Standalone lanzado. "
                           "Cuando termines, pulsa 'Recuperar audio'.";
    }
    updateControlStates();
}

void MainComponent::handleReclaimAudio()
{
    audioEngine.resumeAfterExternalApp();
    rigStatusMessage = "Dispositivo de audio recuperado en estado silenciado (Mute activo por seguridad).";
    updateMuteVisualState();
    updateControlStates();
}

void MainComponent::updateMuteVisualState()
{
    const bool muted = audioEngine.isEmergencyMuted();
    emergencyMuteButton.setButtonText(muted ? "MUTE DE EMERGENCIA (ACTIVO)" : "MUTE DE EMERGENCIA");
    emergencyMuteButton.setColour(juce::TextButton::buttonColourId,
                                  muted ? colors::kErrorRed : colors::kPanel);
    emergencyMuteButton.setColour(juce::TextButton::textColourOffId, colors::kTextPrimary);
}

void MainComponent::updateControlStates()
{
    const bool loaded = audioEngine.isPluginLoaded();
    const bool suspended = audioEngine.isSuspendedForExternalApp();

    safeModeBanner.setVisible(safeModeBannerVisible);
    safeModeRestoreButton.setVisible(safeModeBannerVisible);
    safeModeContinueButton.setVisible(safeModeBannerVisible);
    safeModeRestoreButton.setEnabled(startupDecision.hasLastKnownGood || startupDecision.hasPreviousValidated);

    loadVst3Button.setEnabled(ampliTubeStatus.vst3Found && !loaded && !suspended);
    unloadVst3Button.setEnabled(loaded);
    openEditorButton.setEnabled(loaded);
    bypassVst3Toggle.setEnabled(loaded);
    captureSnapshotButton.setEnabled(loaded);
    restoreSnapshotButton.setEnabled(!suspended && ampliTubeStatus.vst3Found);

    launchStandaloneButton.setEnabled(ampliTubeStatus.standaloneFound);
    reclaimAudioButton.setEnabled(suspended);
    openInstallFolderButton.setEnabled(ampliTubeStatus.standaloneFound);
    openPresetsFolderButton.setEnabled(ampliTubeStatus.presetsDirectoryFound);

    rigStatusLabel.setText(rigStatusMessage, juce::dontSendNotification);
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
    options.dialogTitle = juce::String::fromUTF8("Ajustes de dispositivo de audio — OmniTube 5");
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

    // Stabilization validation gate outside the audio callback (§32.1)
    if (awaitingPluginValidation && latestTelemetry.pluginLoaded
        && latestTelemetry.pluginBlocksProcessed >= 4)
    {
        awaitingPluginValidation = false;
        const bool finiteOk = (latestTelemetry.nonFiniteBlocks == 0);
        juce::MemoryBlock stateBytes;
        juce::String err;

        if (finiteOk && audioEngine.capturePluginState(stateBytes))
        {
            SceneSnapshotMetadata meta;
            meta.sceneId = pendingValidationSceneId;
            meta.sceneName = "Escena activa AmpliTube 5";
            meta.pluginId = latestTelemetry.pluginName;
            meta.pluginManufacturer = "IK Multimedia";
            meta.pluginVersion = latestTelemetry.pluginVersion;

            if (recoveryJournal.saveCandidatePayload(meta, stateBytes, err)
                && recoveryJournal.markCandidateValidated(meta.sceneId,
                                                          static_cast<int>(latestTelemetry.pluginBlocksProcessed),
                                                          true,
                                                          err))
            {
                rigStatusMessage = "AmpliTube 5 (" + latestTelemetry.pluginVersion
                                 + ") validado y estable | Latencia plugin: "
                                 + juce::String(latestTelemetry.pluginLatencySamples) + " muestras.";
            }
            else
            {
                recoveryJournal.recordAttemptFailure(err);
                rigStatusMessage = "Aviso al validar estado en journal: " + err;
            }
        }
        else
        {
            recoveryJournal.recordAttemptFailure("Bloques no finitos o estado vacío durante estabilización");
            rigStatusMessage = "Alerta: salida no finita detectada durante estabilización (Mute mantenido).";
            audioEngine.setEmergencyMute(true);
        }
    }

    juce::String devText;
    if (latestTelemetry.suspendedForStandalone)
    {
        const bool running = ampliTubeStatus.standaloneFound
                          && StandaloneLauncher::isProcessRunningByExeName(ampliTubeStatus.standaloneExecutable.getFileName());
        devText = running
            ? "Audio liberado para AmpliTube 5 Standalone (proceso activo detectado)."
            : "Audio liberado para Standalone (AmpliTube 5 no está en ejecución; puedes pulsar 'Recuperar audio').";
    }
    else if (latestTelemetry.deviceOpen)
    {
        const double latencyInMs = (latestTelemetry.sampleRate > 0.0)
            ? (1000.0 * latestTelemetry.reportedInputLatencySamples / latestTelemetry.sampleRate)
            : 0.0;
        const double latencyOutMs = (latestTelemetry.sampleRate > 0.0)
            ? (1000.0 * latestTelemetry.reportedOutputLatencySamples / latestTelemetry.sampleRate)
            : 0.0;
        const double pluginLatMs = (latestTelemetry.sampleRate > 0.0)
            ? (1000.0 * latestTelemetry.pluginLatencySamples / latestTelemetry.sampleRate)
            : 0.0;

        devText << "Dispositivo activo: " << latestTelemetry.deviceName
                << " (" << latestTelemetry.audioApiName << ")\n"
                << "Frecuencia: " << juce::String(latestTelemetry.sampleRate, 0) << " Hz"
                << " | Buffer: " << latestTelemetry.bufferSize << " muestras"
                << " | Latencia driver (E/S): "
                << juce::String(latencyInMs, 1) << " / " << juce::String(latencyOutMs, 1) << " ms"
                << " | Plugin: " << juce::String(pluginLatMs, 2) << " ms\n"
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
        juce::String::fromUTF8("Salida estéreo — RMS: ") + formatDb(latestTelemetry.outRms)
            + " | Pico: " + formatDb(latestTelemetry.outPeak)
            + (latestTelemetry.outClipped ? " [CLIP]" : ""),
        juce::dontSendNotification);
    outMeterLabel.setColour(juce::Label::textColourId,
                            latestTelemetry.outClipped ? colors::kErrorRed : colors::kAmber);

    updateControlStates();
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
    versionLabel.setBounds(header.removeFromRight(290));
    titleLabel.setBounds(header);

    bounds.removeFromTop(10);

    if (safeModeBannerVisible)
    {
        auto safeRow = bounds.removeFromTop(54);
        safeModeContinueButton.setBounds(safeRow.removeFromRight(155).reduced(2));
        safeModeRestoreButton.setBounds(safeRow.removeFromRight(185).reduced(2));
        safeModeBanner.setBounds(safeRow.reduced(2));
        bounds.removeFromTop(10);
    }

    auto controlBar = bounds.removeFromTop(36);
    emergencyMuteButton.setBounds(controlBar.removeFromLeft(250));
    controlBar.removeFromLeft(12);
    audioSettingsButton.setBounds(controlBar.removeFromLeft(160));
    controlBar.removeFromLeft(12);
    resetClipButton.setBounds(controlBar.removeFromLeft(120));

    bounds.removeFromTop(8);
    monitorToggle.setBounds(bounds.removeFromTop(24));

    bounds.removeFromTop(8);
    auto gainRow = bounds.removeFromTop(28);
    inputGainLabel.setBounds(gainRow.removeFromLeft(130));
    inputGainSlider.setBounds(gainRow.removeFromLeft(260));
    gainRow.removeFromLeft(24);
    outputGainLabel.setBounds(gainRow.removeFromLeft(110));
    outputGainSlider.setBounds(gainRow.removeFromLeft(260));

    bounds.removeFromTop(16);
    rigHeaderLabel.setBounds(bounds.removeFromTop(24));
    bounds.removeFromTop(6);

    auto vstRow = bounds.removeFromTop(34);
    loadVst3Button.setBounds(vstRow.removeFromLeft(200));
    vstRow.removeFromLeft(8);
    openEditorButton.setBounds(vstRow.removeFromLeft(190));
    vstRow.removeFromLeft(8);
    unloadVst3Button.setBounds(vstRow.removeFromLeft(130));
    vstRow.removeFromLeft(12);
    bypassVst3Toggle.setBounds(vstRow.removeFromLeft(120));

    bounds.removeFromTop(8);
    auto snapRow = bounds.removeFromTop(32);
    captureSnapshotButton.setBounds(snapRow.removeFromLeft(185));
    snapRow.removeFromLeft(8);
    restoreSnapshotButton.setBounds(snapRow.removeFromLeft(195));

    bounds.removeFromTop(6);
    rigStatusLabel.setBounds(bounds.removeFromTop(26));

    bounds.removeFromTop(10);
    auto standaloneRow = bounds.removeFromTop(32);
    launchStandaloneButton.setBounds(standaloneRow.removeFromLeft(220));
    standaloneRow.removeFromLeft(8);
    reclaimAudioButton.setBounds(standaloneRow.removeFromLeft(140));
    standaloneRow.removeFromLeft(8);
    openInstallFolderButton.setBounds(standaloneRow.removeFromLeft(155));
    standaloneRow.removeFromLeft(8);
    openPresetsFolderButton.setBounds(standaloneRow.removeFromLeft(210));

    bounds.removeFromTop(16);
    audioDeviceInfoLabel.setBounds(bounds.removeFromTop(70));

    bounds.removeFromTop(8);
    diMeterLabel.setBounds(bounds.removeFromTop(24));
    bounds.removeFromTop(4);
    outMeterLabel.setBounds(bounds.removeFromTop(24));

    bounds.removeFromTop(14);
    ampliTubeStatusLabel.setBounds(bounds.removeFromTop(88));
}
} // namespace omnitube::ui
