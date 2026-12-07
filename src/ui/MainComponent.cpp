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

MainComponent::MainComponent(const AppPaths& paths,
                             AppSettings& settingsStore,
                             SceneManager& scenes,
                             AudioEngine& engine,
                             RecoveryJournal& journal,
                             const StartupDecision& startup,
                             const AmpliTubeInstallationInfo& ampliTubeInfo)
    : appPaths(paths),
      appSettings(settingsStore),
      settingsData(settingsStore.load()),
      sceneManager(scenes),
      audioEngine(engine),
      recoveryJournal(journal),
      startupDecision(startup),
      ampliTubeStatus(ampliTubeInfo),
      safeModeBannerVisible(startup.blockPluginAutoLoad),
      dashboardComponent(engine),
      mySoundsComponent(paths, scenes, ampliTubeInfo.presetsDirectory),
      omniTuneComponent(engine, omniTuneEngine),
      practiceComponent(paths, engine),
      toneLabComponent(paths, engine),
      studioAndTheoryComponent(paths, engine),
      settingsComponent(paths, ampliTubeInfo)
{
    setLookAndFeel(&lookAndFeel);
    setWantsKeyboardFocus(true);

    titleLabel.setText(juce::String(kAppName) + juce::String::fromUTF8(" — ") + kAppSubtitle,
                       juce::dontSendNotification);
    titleLabel.setFont(juce::FontOptions(20.0f, juce::Font::bold));
    titleLabel.setColour(juce::Label::textColourId, colors::kAmber);
    addAndMakeVisible(titleLabel);

    versionLabel.setText(
        "v" + juce::String(kVersionString)
            + (kAsioCompiledIn ? " | WASAPI + ASIO" : " | WASAPI"),
        juce::dontSendNotification);
    versionLabel.setFont(juce::FontOptions(12.5f));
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
        (void) recoveryJournal.clearPendingAttemptMarker();
        safeModeBannerVisible = false;
        handleRestoreLastValidated();
        resized();
    };
    addChildComponent(safeModeRestoreButton);

    safeModeContinueButton.setButtonText("Continuar sin plugin");
    safeModeContinueButton.onClick = [this]
    {
        (void) recoveryJournal.clearPendingAttemptMarker();
        safeModeBannerVisible = false;
        rigStatusMessage = juce::String::fromUTF8("Modo seguro reconocido: sesión limpia sin plugin.");
        resized();
    };
    addChildComponent(safeModeContinueButton);

    // Persistent Master Safety Bar
    emergencyMuteButton.setButtonText("MUTE DE EMERGENCIA (ACTIVO)");
    emergencyMuteButton.setTitle("Mute de emergencia");
    emergencyMuteButton.setDescription(juce::String::fromUTF8("Silencia inmediatamente toda salida de audio (atajo Ctrl+M o F12)."));
    emergencyMuteButton.setTooltip(juce::String::fromUTF8("Silencia inmediatamente toda la salida de audio (Ctrl+M o F12)."));
    emergencyMuteButton.onClick = [this]
    {
        audioEngine.setEmergencyMute(!audioEngine.isEmergencyMuted());
        updateMuteVisualState();
    };
    addAndMakeVisible(emergencyMuteButton);

    audioSettingsButton.setButtonText("Ajustes de audio...");
    audioSettingsButton.setTitle("Ajustes de audio");
    audioSettingsButton.setTooltip(juce::String::fromUTF8("Abre el selector de interfaz ASIO/WASAPI, frecuencia de muestreo y búfer."));
    audioSettingsButton.onClick = [this] { openAudioSettingsDialog(); };
    addAndMakeVisible(audioSettingsButton);

    resetClipButton.setButtonText("Reiniciar clip");
    resetClipButton.setTooltip(juce::String::fromUTF8("Reinicia los indicadores de saturación (CLIP) de entrada DI y salida."));
    resetClipButton.onClick = [this] { audioEngine.resetClipIndicators(); };
    addAndMakeVisible(resetClipButton);

    guitarInputLabel.setText("Entrada Guitarra:", juce::dontSendNotification);
    guitarInputLabel.setFont(juce::FontOptions(12.5f, juce::Font::bold));
    guitarInputLabel.setColour(juce::Label::textColourId, colors::kAmber);
    guitarInputLabel.setJustificationType(juce::Justification::centredRight);
    addAndMakeVisible(guitarInputLabel);

    guitarInputBox.setTooltip(
        juce::String::fromUTF8("Selecciona únicamente el canal de tu guitarra para evitar que el micrófono entre al afinador o a AmpliTube."));
    guitarInputBox.onChange = [this]
    {
        const int idx = guitarInputBox.getSelectedId() - 1;
        if (idx >= 0)
            handleGuitarInputChannelSelected(idx);
    };
    addAndMakeVisible(guitarInputBox);

    diMeterLabel.setFont(juce::FontOptions(13.0f));
    addAndMakeVisible(diMeterLabel);

    outMeterLabel.setFont(juce::FontOptions(13.0f));
    addAndMakeVisible(outMeterLabel);

    compactTunerLabel.setFont(juce::FontOptions(13.0f, juce::Font::bold));
    compactTunerLabel.setJustificationType(juce::Justification::centredRight);
    compactTunerLabel.setText("OmniTune: --", juce::dontSendNotification);
    compactTunerLabel.setColour(juce::Label::textColourId, colors::kTextSecondary);
    addAndMakeVisible(compactTunerLabel);

    monitorToggle.setButtonText(
        juce::String::fromUTF8("Monitorización SW (MIX en PB)"));
    monitorToggle.setToggleState(audioEngine.isSoftwareMonitoringEnabled(), juce::dontSendNotification);
    monitorToggle.onClick = [this]
    {
        audioEngine.setSoftwareMonitoringEnabled(monitorToggle.getToggleState());
    };
    addAndMakeVisible(monitorToggle);

    // -----------------------------------------------------------------------
    // Tab 1: Rig / AmpliTube controls
    // -----------------------------------------------------------------------
    inputGainLabel.setText("Entrada DI", juce::dontSendNotification);
    inputGainLabel.setColour(juce::Label::textColourId, colors::kTextSecondary);
    rigTabContent.addAndMakeVisible(inputGainLabel);

    inputGainSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    inputGainSlider.setRange(0.0, 2.0, 0.01);
    inputGainSlider.setValue(audioEngine.getInputGainLinear(), juce::dontSendNotification);
    inputGainSlider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 52, 22);
    inputGainSlider.onValueChange = [this]
    {
        audioEngine.setInputGainLinear(static_cast<float>(inputGainSlider.getValue()));
    };
    rigTabContent.addAndMakeVisible(inputGainSlider);

    outputGainLabel.setText("Salida", juce::dontSendNotification);
    outputGainLabel.setColour(juce::Label::textColourId, colors::kTextSecondary);
    rigTabContent.addAndMakeVisible(outputGainLabel);

    outputGainSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    outputGainSlider.setRange(0.0, 1.0, 0.01);
    outputGainSlider.setValue(audioEngine.getOutputGainLinear(), juce::dontSendNotification);
    outputGainSlider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 52, 22);
    outputGainSlider.onValueChange = [this]
    {
        audioEngine.setOutputGainLinear(static_cast<float>(outputGainSlider.getValue()));
    };
    rigTabContent.addAndMakeVisible(outputGainSlider);

    rigHeaderLabel.setText("Motor AmpliTube 5 (VST3 & Standalone)", juce::dontSendNotification);
    rigHeaderLabel.setFont(juce::FontOptions(15.5f, juce::Font::bold));
    rigHeaderLabel.setColour(juce::Label::textColourId, colors::kCopper);
    rigTabContent.addAndMakeVisible(rigHeaderLabel);

    loadVst3Button.setButtonText("Cargar AmpliTube 5 (VST3)");
    loadVst3Button.onClick = [this] { handleLoadAmpliTubeVst3(); };
    rigTabContent.addAndMakeVisible(loadVst3Button);

    unloadVst3Button.setButtonText("Descargar VST3");
    unloadVst3Button.onClick = [this] { handleUnloadAmpliTubeVst3(); };
    rigTabContent.addAndMakeVisible(unloadVst3Button);

    openEditorButton.setButtonText("Abrir editor AmpliTube 5");
    openEditorButton.onClick = [this] { handleOpenPluginEditor(); };
    rigTabContent.addAndMakeVisible(openEditorButton);

    bypassVst3Toggle.setButtonText("Bypass VST3");
    bypassVst3Toggle.setToggleState(audioEngine.isPluginBypassed(), juce::dontSendNotification);
    bypassVst3Toggle.onClick = [this]
    {
        audioEngine.setPluginBypassed(bypassVst3Toggle.getToggleState());
    };
    rigTabContent.addAndMakeVisible(bypassVst3Toggle);

    restoreSnapshotButton.setButtonText(juce::String::fromUTF8("Restaurar último validado"));
    restoreSnapshotButton.onClick = [this] { handleRestoreLastValidated(); };
    rigTabContent.addAndMakeVisible(restoreSnapshotButton);

    autoRestoreLastSceneToggle.setButtonText(
        juce::String::fromUTF8("Recuperar última escena al iniciar (silenciado)"));
    autoRestoreLastSceneToggle.setToggleState(settingsData.autoLoadLastSceneOnStartup, juce::dontSendNotification);
    autoRestoreLastSceneToggle.onClick = [this]
    {
        settingsData.autoLoadLastSceneOnStartup = autoRestoreLastSceneToggle.getToggleState();
        (void) appSettings.save(settingsData);
    };
    rigTabContent.addAndMakeVisible(autoRestoreLastSceneToggle);

    rigStatusMessage = "Sin plugin VST3 cargado. Pulsa 'Cargar AmpliTube 5 (VST3)' para iniciar.";
    rigStatusLabel.setText(rigStatusMessage, juce::dontSendNotification);
    rigStatusLabel.setFont(juce::FontOptions(13.0f));
    rigStatusLabel.setColour(juce::Label::textColourId, colors::kTextPrimary);
    rigTabContent.addAndMakeVisible(rigStatusLabel);

    // §9.4 / §9.6 "Guardar sonido en OmniTube"
    saveSectionLabel.setText(juce::String::fromUTF8("Guardar sonido actual en OmniTube (§9.4)"),
                             juce::dontSendNotification);
    saveSectionLabel.setFont(juce::FontOptions(14.5f, juce::Font::bold));
    saveSectionLabel.setColour(juce::Label::textColourId, colors::kAmber);
    rigTabContent.addAndMakeVisible(saveSectionLabel);

    sceneNameInput.setTextToShowWhenEmpty("Nombre de la escena (ej. Strat Clean Blues)...", colors::kTextSecondary);
    rigTabContent.addAndMakeVisible(sceneNameInput);

    const auto cats = SceneManager::getStandardCategories();
    for (int i = 0; i < cats.size(); ++i)
        sceneCategoryBox.addItem(cats[i], i + 1);
    sceneCategoryBox.setSelectedId(1, juce::dontSendNotification);
    rigTabContent.addAndMakeVisible(sceneCategoryBox);

    const juce::StringArray tunings {
        "E Standard", "Eb Standard", "D Standard", "C Standard",
        "Drop D", "Drop C#", "Drop C", "Drop B", "Drop A",
        "Open D", "Open G", "Open E", "Open A", "DADGAD"
    };
    for (int i = 0; i < tunings.size(); ++i)
        sceneTuningBox.addItem(tunings[i], i + 1);
    sceneTuningBox.setSelectedId(1, juce::dontSendNotification);
    rigTabContent.addAndMakeVisible(sceneTuningBox);

    presetHintInput.setTextToShowWhenEmpty("Preset original de AmpliTube (opcional)...", colors::kTextSecondary);
    rigTabContent.addAndMakeVisible(presetHintInput);

    sceneNotesInput.setTextToShowWhenEmpty("Notas o etiquetas separadas por coma...", colors::kTextSecondary);
    rigTabContent.addAndMakeVisible(sceneNotesInput);

    saveSoundButton.setButtonText("Guardar sonido en OmniTube");
    saveSoundButton.onClick = [this] { handleSaveSoundAsScene(); };
    rigTabContent.addAndMakeVisible(saveSoundButton);

    // Standalone handoff & folders
    launchStandaloneButton.setButtonText("Abrir AmpliTube 5 Standalone");
    launchStandaloneButton.onClick = [this] { handleLaunchStandalone(); };
    rigTabContent.addAndMakeVisible(launchStandaloneButton);

    reclaimAudioButton.setButtonText("Recuperar audio");
    reclaimAudioButton.onClick = [this] { handleReclaimAudio(); };
    rigTabContent.addAndMakeVisible(reclaimAudioButton);

    openInstallFolderButton.setButtonText(juce::String::fromUTF8("Carpeta instalación"));
    openInstallFolderButton.onClick = [this]
    {
        if (ampliTubeStatus.standaloneFound)
            StandaloneLauncher::revealDirectoryInExplorer(ampliTubeStatus.standaloneExecutable.getParentDirectory());
    };
    rigTabContent.addAndMakeVisible(openInstallFolderButton);

    openPresetsFolderButton.setButtonText("Carpeta presets (solo lectura)");
    openPresetsFolderButton.onClick = [this]
    {
        if (ampliTubeStatus.presetsDirectoryFound)
            StandaloneLauncher::revealDirectoryInExplorer(ampliTubeStatus.presetsDirectory);
    };
    rigTabContent.addAndMakeVisible(openPresetsFolderButton);

    audioDeviceInfoLabel.setFont(juce::FontOptions(13.0f));
    audioDeviceInfoLabel.setJustificationType(juce::Justification::topLeft);
    rigTabContent.addAndMakeVisible(audioDeviceInfoLabel);

    juce::String atSummary;
    atSummary << juce::String::fromUTF8("Detección local (solo lectura): ")
              << "Standalone=" << (ampliTubeStatus.standaloneFound ? "OK" : "No")
              << " | VST3=" << (ampliTubeStatus.vst3Found ? "OK" : "No")
              << " | Presets=" << (ampliTubeStatus.presetsDirectoryFound
                                       ? ampliTubeStatus.presetsDirectory.getFullPathName()
                                       : juce::String("No detectada"));
    ampliTubeStatusLabel.setText(atSummary, juce::dontSendNotification);
    ampliTubeStatusLabel.setFont(juce::FontOptions(12.5f));
    ampliTubeStatusLabel.setColour(juce::Label::textColourId, colors::kTextSecondary);
    rigTabContent.addAndMakeVisible(ampliTubeStatusLabel);

    // Wire DashboardComponent callbacks
    dashboardComponent.onOpenAudioSettingsRequested = [this] { openAudioSettingsDialog(); };
    dashboardComponent.onOpenRigTabRequested = [this] { tabs.setCurrentTabIndex(1); };
    dashboardComponent.onOpenMySoundsTabRequested = [this] { tabs.setCurrentTabIndex(2); };
    dashboardComponent.onOpenTunerTabRequested = [this] { tabs.setCurrentTabIndex(3); };
    dashboardComponent.onOpenPluginEditorRequested = [this] { handleOpenPluginEditor(); };

    // Wire SettingsComponent callbacks
    settingsComponent.onGuitarInputChannelSelected = [this](int idx)
    {
        handleGuitarInputChannelSelected(idx);
    };
    settingsComponent.onOpenAudioSettingsRequested = [this] { openAudioSettingsDialog(); };
    settingsComponent.onGuitarNameChanged = [this](const juce::String& name)
    {
        settingsData.defaultGuitarName = name;
        (void) appSettings.save(settingsData);
    };
    settingsComponent.onAutoRestoreChanged = [this](bool enabled)
    {
        settingsData.autoLoadLastSceneOnStartup = enabled;
        autoRestoreLastSceneToggle.setToggleState(enabled, juce::dontSendNotification);
        (void) appSettings.save(settingsData);
    };
    settingsComponent.onLowPowerVisualModeChanged = [this](bool enabled)
    {
        settingsData.lowPowerVisualMode = enabled;
        (void) appSettings.save(settingsData);
        applyVisualModeSettings();
    };
    settingsComponent.onCompactModeChanged = [this](bool enabled)
    {
        settingsData.compactMode = enabled;
        (void) appSettings.save(settingsData);
        applyVisualModeSettings();
    };
    settingsComponent.onUpdateSettingsChanged = [this](const juce::String& channel,
                                                       bool checkOnStartup,
                                                       bool installOnExit,
                                                       const juce::String& manifestUrl)
    {
        settingsData.updateChannel = channel;
        settingsData.checkUpdatesOnStartup = checkOnStartup;
        settingsData.installUpdatesOnExit = installOnExit;
        settingsData.customUpdateManifestUrl = manifestUrl;
        (void) appSettings.save(settingsData);
    };
    settingsComponent.onQueryUpdateActivity = [this]() -> updater::UpdateSafetyGuard::ActivitySnapshot
    {
        updater::UpdateSafetyGuard::ActivitySnapshot snap;
        snap.isRecording = audioEngine.getRecorderTelemetry().recording;
        const auto loopState = audioEngine.getLooperTelemetry().state;
        snap.isLooperWriting = (loopState == advanced::LooperState::recording
                             || loopState == advanced::LooperState::overdubbing);
        snap.isAudioActiveUnmuted = (latestTelemetry.deviceOpen && !audioEngine.isEmergencyMuted());
        snap.isSavingScene = awaitingPluginValidation;
        snap.isExporting = false;
        return snap;
    };
    settingsComponent.onRequestRestartForUpdate = []()
    {
        if (auto* app = juce::JUCEApplication::getInstance())
            app->systemRequestedQuit();
    };

    // Wire MySoundsComponent callbacks
    mySoundsComponent.onLoadSceneRequested = [this](const juce::String& sceneId)
    {
        tabs.setCurrentTabIndex(1);
        handleLoadSceneById(sceneId);
    };
    mySoundsComponent.onPresetsFolderChanged = [this](const juce::File& newDir)
    {
        ampliTubeStatus.presetsDirectory = newDir;
        ampliTubeStatus.presetsDirectoryFound = newDir.isDirectory();
        settingsData.customPresetsDir = newDir.getFullPathName();
        (void) appSettings.save(settingsData);
    };
    mySoundsComponent.onSelectPresetHint = [this](const juce::String& presetName)
    {
        if (presetHintInput.getText().trim().isEmpty())
            presetHintInput.setText(presetName, juce::dontSendNotification);
    };

    practiceComponent.onLoadAssociatedSceneRequested = [this](const juce::String& sceneId)
    {
        tabs.setCurrentTabIndex(1);
        handleLoadSceneById(sceneId);
    };

    // Add real operational tabs only (§19)
    tabs.setTabBarDepth(30);
    tabs.addTab("Inicio", colors::kBackground, &dashboardComponent, false);
    tabs.addTab("Rig / AmpliTube", colors::kBackground, &rigTabContent, false);
    tabs.addTab("Mis sonidos", colors::kBackground, &mySoundsComponent, false);
    tabs.addTab("OmniTune", colors::kBackground, &omniTuneComponent, false);
    tabs.addTab(juce::String::fromUTF8("Práctica y Grabación"), colors::kBackground, &practiceComponent, false);
    tabs.addTab("Tone Lab y Guitarra", colors::kBackground, &toneLabComponent, false);
    tabs.addTab(juce::String::fromUTF8("Estudio y Teoría"), colors::kBackground, &studioAndTheoryComponent, false);
    tabs.addTab("Ajustes", colors::kBackground, &settingsComponent, false);
    addAndMakeVisible(tabs);

    // Wire MIDI controller actions to real workstation controls (§8, §20)
    audioEngine.getMidiController().onActionTriggered = [this](advanced::MidiAction act, int sceneSlot)
    {
        switch (act)
        {
            case advanced::MidiAction::toggleMute:
                audioEngine.setEmergencyMute(!audioEngine.isEmergencyMuted());
                updateMuteVisualState();
                break;
            case advanced::MidiAction::toggleBypass:
                audioEngine.setPluginBypassed(!audioEngine.isPluginBypassed());
                bypassVst3Toggle.setToggleState(audioEngine.isPluginBypassed(), juce::dontSendNotification);
                break;
            case advanced::MidiAction::toggleMetronome:
                audioEngine.getMetronome().setRunning(!audioEngine.getMetronome().isRunning());
                break;
            case advanced::MidiAction::toggleTunerMute:
                audioEngine.setTunerMute(!audioEngine.isTunerMuteActive());
                break;
            case advanced::MidiAction::looperRecPlay:
                audioEngine.getLooper().triggerRecordOrPlay();
                break;
            case advanced::MidiAction::looperStop:
                audioEngine.getLooper().stop();
                break;
            case advanced::MidiAction::looperUndo:
                audioEngine.getLooper().undoLastOverdub();
                break;
            case advanced::MidiAction::loadSceneSlot:
            {
                const auto scenesList = sceneManager.listScenes();
                if (sceneSlot >= 0 && sceneSlot < static_cast<int>(scenesList.size()))
                    handleLoadSceneById(scenesList[static_cast<size_t>(sceneSlot)].sceneId);
                break;
            }
        }
    };

    refreshGuitarInputSelector();
    updateMuteVisualState();
    updateControlStates();
    setSize(1080, 760);
    applyVisualModeSettings();

    // Optional clean-boot last scene restore (blocked automatically in Safe Mode — §9.6, §32.1)
    if (startupDecision.mode == StartupMode::normal
        && settingsData.autoLoadLastSceneOnStartup
        && settingsData.lastUsedSceneId.isNotEmpty()
        && ampliTubeStatus.vst3Found)
    {
        const auto sceneToRestore = settingsData.lastUsedSceneId;
        juce::MessageManager::callAsync([this, sceneToRestore]
        {
            handleLoadSceneById(sceneToRestore);
        });
    }
}

MainComponent::~MainComponent()
{
    stopTimer();
    audioEngine.getMidiController().onActionTriggered = nullptr;
    audioEngine.getSessionRecorder().stopRecordingIfActive();
    audioEngine.getBackingTrackPlayer().setPlaying(false);
    audioEngine.setReferenceTone(false, 440.0);
    audioEngine.setTunerMute(false);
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
    (void) recoveryJournal.beginCandidateAttempt(sceneId, desc.name, desc.version, "loadPlugin");

    if (!audioEngine.loadVst3Plugin(desc, err))
    {
        (void) recoveryJournal.recordAttemptFailure(err);
        rigStatusMessage = "Error al cargar AmpliTube 5 VST3: " + err;
        updateControlStates();
        return;
    }

    (void) recoveryJournal.updateAttemptStage("stabilizing");
    awaitingPluginValidation = true;
    pendingValidationSceneId = sceneId;
    rigStatusMessage = juce::String::fromUTF8("AmpliTube 5 cargado (") + desc.version
                     + juce::String::fromUTF8(") — esperando estabilización de audio...");
    updateControlStates();
}

void MainComponent::handleUnloadAmpliTubeVst3()
{
    closePluginEditorWindow();
    audioEngine.unloadVst3Plugin();
    awaitingPluginValidation = false;
    pendingValidationSceneId.clear();
    activeSceneName = "Ninguna";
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
        rigStatusMessage = juce::String::fromUTF8("El plugin cargado no expone un editor gráfico nativo.");
        updateControlStates();
        return;
    }

    editorWindow = std::make_unique<PluginEditorWindow>(
        juce::String::fromUTF8("AmpliTube 5 — Editor nativo (OmniTube 5)"),
        editor,
        [this] { closePluginEditorWindow(); });
}

void MainComponent::handleSaveSoundAsScene()
{
    if (!audioEngine.isPluginLoaded())
        return;

    const auto sceneName = sceneNameInput.getText().trim();
    if (sceneName.isEmpty())
    {
        rigStatusMessage = "Introduce un nombre para la escena antes de guardar.";
        updateControlStates();
        return;
    }

    juce::MemoryBlock stateBytes;
    if (!audioEngine.capturePluginState(stateBytes))
    {
        rigStatusMessage = "No se pudo capturar el estado VST3 actual.";
        updateControlStates();
        return;
    }

    const auto snap = audioEngine.getTelemetrySnapshot();
    SceneRecord rec;
    rec.name = sceneName;
    rec.category = sceneCategoryBox.getText();
    rec.tuning = sceneTuningBox.getText();
    rec.guitarName = settingsData.defaultGuitarName;
    rec.pluginId = snap.pluginName;
    rec.pluginManufacturer = "IK Multimedia";
    rec.pluginVersion = snap.pluginVersion;
    rec.originalPresetHint = presetHintInput.getText().trim();
    rec.inputGainLinear = snap.inputGainLinear;
    rec.outputGainLinear = snap.outputGainLinear;
    rec.notes = sceneNotesInput.getText().trim();
    rec.tags = juce::StringArray::fromTokens(rec.notes, ",", "");

    juce::String err;
    if (!sceneManager.saveScene(rec, stateBytes, err))
    {
        rigStatusMessage = "Error guardando escena: " + err;
        updateControlStates();
        return;
    }

    // Also update RecoveryJournal validated copy & lastUsedSceneId
    SceneSnapshotMetadata meta;
    meta.sceneId = rec.sceneId;
    meta.sceneName = rec.name;
    meta.pluginId = rec.pluginId;
    meta.pluginManufacturer = rec.pluginManufacturer;
    meta.pluginVersion = rec.pluginVersion;
    meta.originalPresetHint = rec.originalPresetHint;

    (void) recoveryJournal.beginCandidateAttempt(meta.sceneId, rec.pluginId, rec.pluginVersion, "saveScene");
    if (recoveryJournal.saveCandidatePayload(meta, stateBytes, err))
    {
        const int blocks = std::max(1, static_cast<int>(snap.pluginBlocksProcessed));
        (void) recoveryJournal.markCandidateValidated(meta.sceneId, blocks, snap.nonFiniteBlocks == 0, err);
    }

    activeSceneName = rec.name;
    settingsData.lastUsedSceneId = rec.sceneId;
    (void) appSettings.save(settingsData);
    mySoundsComponent.refreshScenes();

    rigStatusMessage = "Escena '" + rec.name + "' guardada en Mis sonidos ("
                     + juce::String(static_cast<int>(stateBytes.getSize())) + " bytes, SHA-256 verificado).";
    updateControlStates();
}

void MainComponent::handleLoadSceneById(const juce::String& sceneId)
{
    SceneRecord rec;
    juce::MemoryBlock stateBytes;
    juce::String err;

    if (!sceneManager.loadScene(sceneId, rec, stateBytes, err))
    {
        rigStatusMessage = "No se pudo cargar la escena: " + err;
        updateControlStates();
        return;
    }

    if (!audioEngine.isPluginLoaded())
    {
        handleLoadAmpliTubeVst3();
        if (!audioEngine.isPluginLoaded())
            return;
    }

    const auto snapBefore = audioEngine.getTelemetrySnapshot();
    const bool versionMismatch = SceneManager::isPluginVersionMismatch(rec, snapBefore.pluginVersion);

    (void) recoveryJournal.beginCandidateAttempt(rec.sceneId, rec.pluginId, rec.pluginVersion, "restoreScene");
    if (!audioEngine.restorePluginState(stateBytes, err))
    {
        (void) recoveryJournal.recordAttemptFailure(err);
        rigStatusMessage = "Error restaurando escena '" + rec.name + "': " + err;
        updateControlStates();
        return;
    }

    audioEngine.setInputGainLinear(rec.inputGainLinear);
    audioEngine.setOutputGainLinear(rec.outputGainLinear);
    inputGainSlider.setValue(rec.inputGainLinear, juce::dontSendNotification);
    outputGainSlider.setValue(rec.outputGainLinear, juce::dontSendNotification);

    (void) recoveryJournal.updateAttemptStage("stabilizing");
    awaitingPluginValidation = true;
    pendingValidationSceneId = rec.sceneId;
    activeSceneName = rec.name;

    (void) sceneManager.touchLastUsed(rec.sceneId);
    settingsData.lastUsedSceneId = rec.sceneId;
    (void) appSettings.save(settingsData);

    rigStatusMessage = "Escena '" + rec.name + "' restaurada"
                     + (versionMismatch
                            ? (" [AVISO: guardada con v" + rec.pluginVersion
                               + ", activa v" + snapBefore.pluginVersion + "]")
                            : juce::String(""))
                     + juce::String::fromUTF8(" — verificando estabilidad...");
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
            rigStatusMessage = juce::String::fromUTF8("No hay ningún estado validado disponible: ") + err;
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

    (void) recoveryJournal.beginCandidateAttempt(meta.sceneId, meta.pluginId, meta.pluginVersion, "restoreState");
    if (!audioEngine.restorePluginState(stateBytes, err))
    {
        (void) recoveryJournal.recordAttemptFailure(err);
        rigStatusMessage = "Error restaurando estado VST3: " + err;
        updateControlStates();
        return;
    }

    (void) recoveryJournal.updateAttemptStage("stabilizing");
    awaitingPluginValidation = true;
    pendingValidationSceneId = meta.sceneId;
    activeSceneName = meta.sceneName.isNotEmpty() ? meta.sceneName : meta.sceneId;
    rigStatusMessage = "Estado validado restaurado (" + juce::String(static_cast<int>(stateBytes.getSize()))
                     + juce::String::fromUTF8(" bytes) — verificando estabilidad...");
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
    saveSoundButton.setEnabled(loaded);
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

void MainComponent::handleGuitarInputChannelSelected(int hwChannelIndex)
{
    audioEngine.setGuitarInputChannel(hwChannelIndex);
    const int applied = audioEngine.getGuitarInputChannel();
    if (settingsData.guitarInputChannelIndex != applied)
    {
        settingsData.guitarInputChannelIndex = applied;
        (void) appSettings.save(settingsData);
    }
    refreshGuitarInputSelector();
}

void MainComponent::refreshGuitarInputSelector()
{
    const auto names = audioEngine.getAvailableInputChannelNames();
    if (names != lastInputChannelNames || guitarInputBox.getNumItems() == 0)
    {
        lastInputChannelNames = names;
        guitarInputBox.clear(juce::dontSendNotification);
        if (names.isEmpty())
        {
            guitarInputBox.addItem("IN 1 (Canal 1)", 1);
            guitarInputBox.addItem("IN 2 (Canal 2)", 2);
        }
        else
        {
            for (int i = 0; i < names.size(); ++i)
                guitarInputBox.addItem("IN " + juce::String(i + 1) + ": " + names[i], i + 1);
        }
    }

    const int desiredId = std::clamp(audioEngine.getGuitarInputChannel() + 1,
                                     1,
                                     std::max(1, guitarInputBox.getNumItems()));
    if (guitarInputBox.getSelectedId() != desiredId)
        guitarInputBox.setSelectedId(desiredId, juce::dontSendNotification);
}

void MainComponent::timerCallback()
{
    latestTelemetry = audioEngine.getTelemetrySnapshot();
    refreshGuitarInputSelector();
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
            meta.sceneName = activeSceneName;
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
                                 + ") validado | Escena: " + activeSceneName
                                 + " | Latencia plugin: " + juce::String(latestTelemetry.pluginLatencySamples)
                                 + " muestras.";
            }
            else
            {
                (void) recoveryJournal.recordAttemptFailure(err);
                rigStatusMessage = "Aviso al validar estado en journal: " + err;
            }
        }
        else
        {
            (void) recoveryJournal.recordAttemptFailure("Bloques no finitos durante estabilizacion");
            rigStatusMessage = juce::String::fromUTF8("Alerta: salida no finita detectada durante estabilización (Mute activo).");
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
            : juce::String::fromUTF8("Audio liberado para Standalone (AmpliTube 5 no está en ejecución; pulsa 'Recuperar audio').");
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

        devText << "Dispositivo: " << latestTelemetry.deviceName
                << " (" << latestTelemetry.audioApiName << ") | "
                << juce::String(latestTelemetry.sampleRate, 0) << " Hz | Buffer: "
                << latestTelemetry.bufferSize << " muestras\n"
                << "Latencia driver (E/S): " << juce::String(latencyInMs, 1) << " / " << juce::String(latencyOutMs, 1)
                << " ms | Plugin: " << juce::String(pluginLatMs, 2) << " ms | CPU: "
                << juce::String(latestTelemetry.cpuUsagePercent, 1) << " % | XRuns: "
                << latestTelemetry.xrunCount;
    }
    else
    {
        devText = "Dispositivo de audio: ninguno activo. Abre 'Ajustes de audio...' para seleccionar tu interfaz.";
    }
    audioDeviceInfoLabel.setText(devText, juce::dontSendNotification);

    diMeterLabel.setText(
        "DI: RMS " + formatDb(latestTelemetry.diRms)
            + " | Pico " + formatDb(latestTelemetry.diPeak)
            + (latestTelemetry.diClipped ? " [CLIP]" : ""),
        juce::dontSendNotification);
    diMeterLabel.setColour(juce::Label::textColourId,
                           latestTelemetry.diClipped ? colors::kErrorRed : colors::kOkGreen);

    outMeterLabel.setText(
        "OUT: RMS " + formatDb(latestTelemetry.outRms)
            + " | Pico " + formatDb(latestTelemetry.outPeak)
            + (latestTelemetry.outClipped ? " [CLIP]" : ""),
        juce::dontSendNotification);
    outMeterLabel.setColour(juce::Label::textColourId,
                            latestTelemetry.outClipped ? colors::kErrorRed : colors::kAmber);

    // Poll OmniTune outside the RT audio callback (lock-free DI ring buffer — §10, §22)
    const auto tunerReading = omniTuneEngine.pollFromAudioEngine(audioEngine, 1.0 / 30.0);
    omniTuneComponent.setReading(tunerReading);

    if (tunerReading.hasPitch)
    {
        std::ostringstream toss;
        toss << "OmniTune: " << tunerReading.fullNoteName.toStdString()
             << " (" << (tunerReading.smoothedCents >= 0.0 ? "+" : "")
             << std::fixed << std::setprecision(1) << tunerReading.smoothedCents << " ct)"
             << (tunerReading.inTune ? " [OK]" : "");
        compactTunerLabel.setText(juce::String(toss.str()), juce::dontSendNotification);
        compactTunerLabel.setColour(juce::Label::textColourId,
                                    tunerReading.inTune ? colors::kOkGreen : colors::kAmber);
    }
    else
    {
        compactTunerLabel.setText("OmniTune: --", juce::dontSendNotification);
        compactTunerLabel.setColour(juce::Label::textColourId, colors::kTextSecondary);
    }

    // Update Dashboard, Practice & Settings tabs with live real data
    const int activeTab = tabs.getCurrentTabIndex();
    dashboardComponent.updateLiveState(latestTelemetry,
                                       tunerReading,
                                       activeSceneName,
                                       settingsData.defaultGuitarName);
    practiceComponent.updateLiveState(latestTelemetry,
                                      settingsData.lastUsedSceneId,
                                      activeSceneName,
                                      settingsData.defaultGuitarName);
    if (activeTab == 5 || !settingsData.lowPowerVisualMode)
        toneLabComponent.updateLiveState(latestTelemetry, tunerReading);
    if (activeTab == 6 || !settingsData.lowPowerVisualMode)
        studioAndTheoryComponent.updateLiveState(latestTelemetry, tunerReading);
    settingsComponent.syncFromState(settingsData,
                                    audioEngine.getAvailableInputChannelNames(),
                                    audioEngine.getGuitarInputChannel(),
                                    latestTelemetry);

    updateControlStates();
}

void MainComponent::applyVisualModeSettings()
{
    titleLabel.setVisible(!settingsData.compactMode);
    versionLabel.setVisible(!settingsData.compactMode);
    startTimerHz(settingsData.lowPowerVisualMode ? 10 : 30);
    resized();
}

bool MainComponent::keyPressed(const juce::KeyPress& key)
{
    const auto mods = key.getModifiers();

    // Emergency Mute: Ctrl+M or F12 (works even if a non-text widget has focus)
    if (key.getKeyCode() == juce::KeyPress::F12Key
        || (mods.isCommandDown() && !mods.isShiftDown() && (key.getKeyCode() == 'M' || key.getKeyCode() == 'm')))
    {
        audioEngine.setEmergencyMute(!audioEngine.isEmergencyMuted());
        updateMuteVisualState();
        return true;
    }

    // Open AmpliTube editor: F2
    if (key.getKeyCode() == juce::KeyPress::F2Key)
    {
        if (audioEngine.isPluginLoaded())
            handleOpenPluginEditor();
        return true;
    }

    // Compact mode: Ctrl+Shift+C
    if (mods.isCommandDown() && mods.isShiftDown() && (key.getKeyCode() == 'C' || key.getKeyCode() == 'c'))
    {
        settingsData.compactMode = !settingsData.compactMode;
        (void) appSettings.save(settingsData);
        applyVisualModeSettings();
        return true;
    }

    // Low-power visual mode: Ctrl+Shift+L
    if (mods.isCommandDown() && mods.isShiftDown() && (key.getKeyCode() == 'L' || key.getKeyCode() == 'l'))
    {
        settingsData.lowPowerVisualMode = !settingsData.lowPowerVisualMode;
        (void) appSettings.save(settingsData);
        applyVisualModeSettings();
        return true;
    }

    // Direct tab switching: Ctrl+1..Ctrl+8
    if (mods.isCommandDown() && !mods.isShiftDown() && !mods.isAltDown())
    {
        const int code = key.getKeyCode();
        if (code >= '1' && code <= '8')
        {
            const int tabIdx = code - '1';
            if (tabIdx < tabs.getNumTabs())
            {
                tabs.setCurrentTabIndex(tabIdx);
                return true;
            }
        }
    }

    return false;
}

void MainComponent::paint(juce::Graphics& g)
{
    g.fillAll(colors::kBackground);
}

void MainComponent::layoutRigTab()
{
    auto b = rigTabContent.getLocalBounds().reduced(14);

    auto gainRow = b.removeFromTop(28);
    inputGainLabel.setBounds(gainRow.removeFromLeft(85));
    inputGainSlider.setBounds(gainRow.removeFromLeft(270));
    gainRow.removeFromLeft(24);
    outputGainLabel.setBounds(gainRow.removeFromLeft(65));
    outputGainSlider.setBounds(gainRow.removeFromLeft(270));

    b.removeFromTop(12);
    rigHeaderLabel.setBounds(b.removeFromTop(22));
    b.removeFromTop(6);

    auto vstRow = b.removeFromTop(32);
    loadVst3Button.setBounds(vstRow.removeFromLeft(195));
    vstRow.removeFromLeft(8);
    openEditorButton.setBounds(vstRow.removeFromLeft(185));
    vstRow.removeFromLeft(8);
    unloadVst3Button.setBounds(vstRow.removeFromLeft(125));
    vstRow.removeFromLeft(10);
    bypassVst3Toggle.setBounds(vstRow.removeFromLeft(115));
    vstRow.removeFromLeft(10);
    restoreSnapshotButton.setBounds(vstRow.removeFromLeft(185));

    b.removeFromTop(6);
    autoRestoreLastSceneToggle.setBounds(b.removeFromTop(24));

    b.removeFromTop(4);
    rigStatusLabel.setBounds(b.removeFromTop(24));

    // §9.4 Save sound form
    b.removeFromTop(14);
    saveSectionLabel.setBounds(b.removeFromTop(22));
    b.removeFromTop(6);

    auto saveRow1 = b.removeFromTop(28);
    sceneNameInput.setBounds(saveRow1.removeFromLeft(280));
    saveRow1.removeFromLeft(8);
    sceneCategoryBox.setBounds(saveRow1.removeFromLeft(145));
    saveRow1.removeFromLeft(8);
    sceneTuningBox.setBounds(saveRow1.removeFromLeft(145));
    saveRow1.removeFromLeft(8);
    presetHintInput.setBounds(saveRow1);

    b.removeFromTop(6);
    auto saveRow2 = b.removeFromTop(30);
    saveSoundButton.setBounds(saveRow2.removeFromRight(220));
    saveRow2.removeFromRight(8);
    sceneNotesInput.setBounds(saveRow2);

    // Standalone handoff
    b.removeFromTop(16);
    auto standaloneRow = b.removeFromTop(32);
    launchStandaloneButton.setBounds(standaloneRow.removeFromLeft(215));
    standaloneRow.removeFromLeft(8);
    reclaimAudioButton.setBounds(standaloneRow.removeFromLeft(135));
    standaloneRow.removeFromLeft(8);
    openInstallFolderButton.setBounds(standaloneRow.removeFromLeft(155));
    standaloneRow.removeFromLeft(8);
    openPresetsFolderButton.setBounds(standaloneRow.removeFromLeft(210));

    b.removeFromTop(14);
    audioDeviceInfoLabel.setBounds(b.removeFromTop(48));
    b.removeFromTop(6);
    ampliTubeStatusLabel.setBounds(b.removeFromTop(24));
}

void MainComponent::resized()
{
    auto bounds = getLocalBounds().reduced(settingsData.compactMode ? 8 : 16);

    if (!settingsData.compactMode)
    {
        auto header = bounds.removeFromTop(30);
        versionLabel.setBounds(header.removeFromRight(250));
        titleLabel.setBounds(header);
        bounds.removeFromTop(8);
    }

    if (safeModeBannerVisible)
    {
        auto safeRow = bounds.removeFromTop(48);
        safeModeContinueButton.setBounds(safeRow.removeFromRight(150).reduced(2));
        safeModeRestoreButton.setBounds(safeRow.removeFromRight(180).reduced(2));
        safeModeBanner.setBounds(safeRow.reduced(2));
        bounds.removeFromTop(8);
    }

    // Persistent Master Safety Bar
    auto masterRow = bounds.removeFromTop(34);
    emergencyMuteButton.setBounds(masterRow.removeFromLeft(225));
    masterRow.removeFromLeft(8);
    audioSettingsButton.setBounds(masterRow.removeFromLeft(135));
    masterRow.removeFromLeft(8);
    resetClipButton.setBounds(masterRow.removeFromLeft(95));
    masterRow.removeFromLeft(8);
    guitarInputLabel.setBounds(masterRow.removeFromLeft(112));
    masterRow.removeFromLeft(4);
    guitarInputBox.setBounds(masterRow.removeFromLeft(175));
    masterRow.removeFromLeft(10);
    monitorToggle.setBounds(masterRow);

    bounds.removeFromTop(6);
    auto meterRow = bounds.removeFromTop(22);
    const int thirdW = meterRow.getWidth() / 3;
    diMeterLabel.setBounds(meterRow.removeFromLeft(thirdW));
    outMeterLabel.setBounds(meterRow.removeFromLeft(thirdW));
    compactTunerLabel.setBounds(meterRow);

    bounds.removeFromTop(10);
    tabs.setBounds(bounds);
    layoutRigTab();
}
} // namespace omnitube::ui
