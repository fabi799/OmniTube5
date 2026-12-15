#include "ui/MainComponent.h"
#include "OmniTubeVersion.h"
#include "amplitube/StandaloneLauncher.h"
#include "amplitube/Vst3PluginHost.h"
#include "core/AudioMath.h"

#include <iomanip>
#include <sstream>

namespace omnitube::ui
{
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
      mySoundsComponent(paths, scenes, ampliTubeInfo.presetsDirectory),
      omniTuneComponent(engine, omniTuneEngine),
      dashboardComponent(engine),
      practiceComponent(paths, engine),
      toneLabComponent(paths, engine),
      studioAndTheoryComponent(paths, engine),
      settingsComponent(paths, ampliTubeInfo),
      omniTabsComponent(paths, engine, scenes)
{
    setLookAndFeel(&lookAndFeel);
    setWantsKeyboardFocus(true);

    // -----------------------------------------------------------------------
    // 1. Top Utility Bar (38 px)
    // -----------------------------------------------------------------------
    addAndMakeVisible(brandWidget);

    scenePill.setClickable(true);
    scenePill.onClick = [this] { showQuickScenePopupMenu(); };
    addAndMakeVisible(scenePill);

    audioPill.setClickable(true);
    audioPill.onClick = [this] { openAudioSettingsDialog(); };
    addAndMakeVisible(audioPill);

    pluginPill.setClickable(true);
    pluginPill.onClick = [this]
    {
        if (audioEngine.isPluginLoaded())
            handleOpenPluginEditor();
        else
            handleLoadAmpliTubeVst3();
    };
    addAndMakeVisible(pluginPill);

    metroPill.setClickable(true);
    metroPill.onClick = [this]
    {
        audioEngine.getMetronome().setRunning(!audioEngine.getMetronome().isRunning());
    };
    addAndMakeVisible(metroPill);

    compactToggleButton.setButtonText("Compacto");
    compactToggleButton.setTooltip(juce::String::fromUTF8("Alternar modo compacto (Ctrl+Shift+C)"));
    compactToggleButton.onClick = [this]
    {
        settingsData.compactMode = !settingsData.compactMode;
        (void) appSettings.save(settingsData);
        applyVisualModeSettings();
    };
    addAndMakeVisible(compactToggleButton);

    inspectorToggleButton.setButtonText("Inspector");
    inspectorToggleButton.setTooltip(juce::String::fromUTF8("Mostrar u ocultar panel inspector derecho (Ctrl+I)"));
    inspectorToggleButton.onClick = [this]
    {
        settingsData.inspectorVisible = !settingsData.inspectorVisible;
        (void) appSettings.save(settingsData);
        resized();
    };
    addAndMakeVisible(inspectorToggleButton);

    // Safe Mode recovery banner (§32.1)
    safeModeBanner.setText(startupDecision.diagnosticSummary, juce::dontSendNotification);
    safeModeBanner.setFont(ds::uiFont(12.0f, true));
    safeModeBanner.setColour(juce::Label::backgroundColourId, ds::color::kErrorRed.withAlpha(0.22f));
    safeModeBanner.setColour(juce::Label::textColourId, ds::color::kTextPrimary);
    safeModeBanner.setColour(juce::Label::outlineColourId, ds::color::kErrorRed);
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

    // -----------------------------------------------------------------------
    // 2. Left Navigation Rail (SidebarNav)
    // -----------------------------------------------------------------------
    sidebarNav.setItems({
        { "Rig",                                      "Ctrl+1", StudioIconType::rig },
        { "Mis sonidos",                              "Ctrl+2", StudioIconType::sounds },
        { "OmniTune",                                 "Ctrl+3", StudioIconType::tuner },
        { "Inicio",                                   "Ctrl+4", StudioIconType::home },
        { juce::String::fromUTF8("Práctica y Grab."), "Ctrl+5", StudioIconType::practice },
        { "Tone Lab",                                 "Ctrl+6", StudioIconType::tonelab },
        { juce::String::fromUTF8("Estudio y Teoría"), "Ctrl+7", StudioIconType::studio },
        { "Ajustes",                                  "Ctrl+8", StudioIconType::settings },
        { "OmniTabs",                                 "Ctrl+9", StudioIconType::tabs }
    });
    sidebarNav.setCollapsed(settingsData.sidebarCollapsed);
    sidebarNav.onModuleSelected = [this](int idx) { selectModule(idx); };
    sidebarNav.onCollapseToggled = [this](bool collapsed)
    {
        settingsData.sidebarCollapsed = collapsed;
        (void) appSettings.save(settingsData);
        resized();
    };
    addAndMakeVisible(sidebarNav);

    // -----------------------------------------------------------------------
    // 3. Rig Central Workspace
    // -----------------------------------------------------------------------
    signalChainWidget.onInputBlockClicked = [this] { openAudioSettingsDialog(); };
    signalChainWidget.onPluginBlockClicked = [this]
    {
        if (audioEngine.isPluginLoaded())
            handleOpenPluginEditor();
        else
            handleLoadAmpliTubeVst3();
    };
    signalChainWidget.onOutputBlockClicked = [this]
    {
        audioEngine.setEmergencyMute(!audioEngine.isEmergencyMuted());
        updateMuteVisualState();
    };
    rigWorkspace.addAndMakeVisible(signalChainWidget);

    quickSceneLabel.setText(juce::String::fromUTF8("ESCENA RÁPIDA:"), juce::dontSendNotification);
    quickSceneLabel.setFont(ds::monoFont(11.0f, true));
    quickSceneLabel.setColour(juce::Label::textColourId, ds::color::kAccentCopper);
    rigWorkspace.addAndMakeVisible(quickSceneLabel);

    prevSceneButton.setButtonText("<");
    prevSceneButton.setTooltip("Cargar escena anterior");
    prevSceneButton.onClick = [this] { stepRigScene(-1); };
    rigWorkspace.addAndMakeVisible(prevSceneButton);

    quickSceneBox.setTooltip(juce::String::fromUTF8("Cambia al instante entre tus sonidos guardados de AmpliTube sin abrir su editor."));
    quickSceneBox.onChange = [this]
    {
        const int idx = quickSceneBox.getSelectedId() - 1;
        if (idx >= 0 && idx < static_cast<int>(cachedRigScenes.size()))
        {
            const auto targetId = cachedRigScenes[static_cast<size_t>(idx)].sceneId;
            if (targetId != activeSceneId)
            {
                juce::Component::SafePointer<MainComponent> safeThis(this);
                juce::MessageManager::callAsync([safeThis, targetId]
                {
                    if (safeThis != nullptr)
                        safeThis->handleLoadSceneById(targetId);
                });
            }
        }
    };
    rigWorkspace.addAndMakeVisible(quickSceneBox);

    nextSceneButton.setButtonText(">");
    nextSceneButton.setTooltip("Cargar escena siguiente");
    nextSceneButton.onClick = [this] { stepRigScene(+1); };
    rigWorkspace.addAndMakeVisible(nextSceneButton);

    openMySoundsQuickButton.setButtonText("Gestionar...");
    openMySoundsQuickButton.setTooltip("Abrir biblioteca completa Mis sonidos (Ctrl+2)");
    openMySoundsQuickButton.onClick = [this] { selectModule(kModSounds); };
    rigWorkspace.addAndMakeVisible(openMySoundsQuickButton);

    inputGainKnob.setValue(audioEngine.getInputGainLinear(), juce::dontSendNotification);
    inputGainKnob.setTooltip(juce::String::fromUTF8("Ganancia de entrada DI hacia AmpliTube 5 (doble clic para 1.00x)."));
    inputGainKnob.onValueChanged = [this](double v) { audioEngine.setInputGainLinear(static_cast<float>(v)); };
    rigWorkspace.addAndMakeVisible(inputGainKnob);

    outputGainKnob.setValue(audioEngine.getOutputGainLinear(), juce::dontSendNotification);
    outputGainKnob.setTooltip(juce::String::fromUTF8("Ganancia master de salida estéreo (doble clic para 0.25x seguro)."));
    outputGainKnob.onValueChanged = [this](double v) { audioEngine.setOutputGainLinear(static_cast<float>(v)); };
    rigWorkspace.addAndMakeVisible(outputGainKnob);

    selectedRigEngine = AmpliTubeLocator::engineFromKey(settingsData.preferredRigEngine);
    if (!ampliTubeStatus.isVst3Found(selectedRigEngine))
    {
        const auto other = (selectedRigEngine == RigEngineKind::tonex) ? RigEngineKind::ampliTube5 : RigEngineKind::tonex;
        if (ampliTubeStatus.isVst3Found(other))
            selectedRigEngine = other;
    }

    rigEngineLabel.setText("Motor VST3:", juce::dontSendNotification);
    rigEngineLabel.setFont(ds::monoFont(11.0f, true));
    rigEngineLabel.setColour(juce::Label::textColourId, ds::color::kTextSecondary);
    rigWorkspace.addAndMakeVisible(rigEngineLabel);

    rigEngineBox.addItem(ampliTubeStatus.vst3Found ? "AmpliTube 5" : "AmpliTube 5 (no detectado)", 1);
    rigEngineBox.addItem(ampliTubeStatus.tonexVst3Found ? "TONEX" : "TONEX (no detectado)", 2);
    rigEngineBox.setSelectedId(selectedRigEngine == RigEngineKind::tonex ? 2 : 1, juce::dontSendNotification);
    rigEngineBox.setTooltip(juce::String::fromUTF8(
        "Elige el motor VST3 del Rig (AmpliTube 5 o TONEX, 1 plugin activo a la vez). Las escenas cambian automáticamente de motor."));
    rigEngineBox.onChange = [this]
    {
        const auto chosen = (rigEngineBox.getSelectedId() == 2) ? RigEngineKind::tonex : RigEngineKind::ampliTube5;
        if (chosen == selectedRigEngine)
            return;
        selectedRigEngine = chosen;
        settingsData.preferredRigEngine = AmpliTubeLocator::engineKey(selectedRigEngine);
        (void) appSettings.save(settingsData);
        const auto engineName = AmpliTubeLocator::engineDisplayName(selectedRigEngine);
        if (audioEngine.isPluginLoaded())
        {
            const auto loadedEngine = AmpliTubeLocator::inferEngineFromPluginId(audioEngine.getTelemetrySnapshot().pluginName);
            if (loadedEngine != selectedRigEngine)
                rigStatusMessage = "Motor seleccionado: " + engineName + ". Pulsa 'Cambiar a " + engineName + " VST3' o carga una escena.";
        }
        else
        {
            rigStatusMessage = ampliTubeStatus.isVst3Found(selectedRigEngine)
                ? ("Motor listo: " + engineName + ". Pulsa 'Cargar " + engineName + " VST3' o elige una escena.")
                : (engineName + ".vst3 no detectado en el equipo.");
        }
        updateControlStates();
    };
    rigWorkspace.addAndMakeVisible(rigEngineBox);

    loadVst3Button.setButtonText("Cargar " + AmpliTubeLocator::engineDisplayName(selectedRigEngine) + " VST3");
    loadVst3Button.setColour(juce::TextButton::buttonColourId, ds::color::kSelection);
    loadVst3Button.onClick = [this] { handleLoadAmpliTubeVst3(); };
    rigWorkspace.addAndMakeVisible(loadVst3Button);

    openEditorButton.setButtonText("Abrir editor " + AmpliTubeLocator::engineDisplayName(selectedRigEngine) + " (F2)");
    openEditorButton.onClick = [this] { handleOpenPluginEditor(); };
    rigWorkspace.addAndMakeVisible(openEditorButton);

    unloadVst3Button.setButtonText("Descargar VST3");
    unloadVst3Button.onClick = [this] { handleUnloadAmpliTubeVst3(); };
    rigWorkspace.addAndMakeVisible(unloadVst3Button);

    bypassVst3Toggle.setButtonText("Bypass VST3");
    bypassVst3Toggle.onClick = [this] { audioEngine.setPluginBypassed(bypassVst3Toggle.getToggleState()); };
    rigWorkspace.addAndMakeVisible(bypassVst3Toggle);

    restoreSnapshotButton.setButtonText(juce::String::fromUTF8("Restaurar último validado"));
    restoreSnapshotButton.onClick = [this] { handleRestoreLastValidated(); };
    rigWorkspace.addAndMakeVisible(restoreSnapshotButton);

    rigStatusLabel.setFont(ds::uiFont(12.5f, false));
    rigStatusLabel.setColour(juce::Label::textColourId, ds::color::kTextPrimary);
    rigWorkspace.addAndMakeVisible(rigStatusLabel);

    audioDeviceInfoLabel.setFont(ds::monoFont(11.5f, false));
    audioDeviceInfoLabel.setColour(juce::Label::textColourId, ds::color::kTextSecondary);
    rigWorkspace.addAndMakeVisible(audioDeviceInfoLabel);

    ampliTubeStatusLabel.setFont(ds::monoFont(11.0f, false));
    ampliTubeStatusLabel.setColour(juce::Label::textColourId, ds::color::kTextMuted);
    rigWorkspace.addAndMakeVisible(ampliTubeStatusLabel);

    // -----------------------------------------------------------------------
    // 4. Collapsible Right Contextual Inspector (on Rig)
    // -----------------------------------------------------------------------
    inspectorHeaderLabel.setText("GUARDAR SONIDO EN OMNITUBE", juce::dontSendNotification);
    inspectorHeaderLabel.setFont(ds::monoFont(11.0f, true));
    inspectorHeaderLabel.setColour(juce::Label::textColourId, ds::color::kAccentCopper);
    rigInspector.addAndMakeVisible(inspectorHeaderLabel);

    sceneNameInput.setTextToShowWhenEmpty("Nombre de la escena (ej. Strat Clean)", ds::color::kTextMuted);
    rigInspector.addAndMakeVisible(sceneNameInput);

    const char* categories[] { "Clean", "Crunch", "Lead", "Blues", "Rock", "Metal", "Ambient", "Custom" };
    int catId = 1;
    for (const auto* cat : categories)
        sceneCategoryBox.addItem(cat, catId++);
    sceneCategoryBox.setSelectedId(1, juce::dontSendNotification);
    rigInspector.addAndMakeVisible(sceneCategoryBox);

    sceneTuningBox.addItem("E Standard", 1);
    sceneTuningBox.addItem("Eb Standard", 2);
    sceneTuningBox.addItem("Drop D", 3);
    sceneTuningBox.addItem("D Standard", 4);
    sceneTuningBox.addItem("Drop C", 5);
    sceneTuningBox.addItem("Open G", 6);
    sceneTuningBox.addItem("DADGAD", 7);
    sceneTuningBox.setSelectedId(1, juce::dontSendNotification);
    rigInspector.addAndMakeVisible(sceneTuningBox);

    presetHintInput.setTextToShowWhenEmpty("Preset original AmpliTube (opcional)", ds::color::kTextMuted);
    rigInspector.addAndMakeVisible(presetHintInput);

    sceneNotesInput.setMultiLine(true);
    sceneNotesInput.setTextToShowWhenEmpty("Notas, pastilla HSS o etiquetas...", ds::color::kTextMuted);
    rigInspector.addAndMakeVisible(sceneNotesInput);

    saveSoundButton.setButtonText("Guardar sonido en OmniTube");
    saveSoundButton.setColour(juce::TextButton::buttonColourId, ds::color::kAccentCopper);
    saveSoundButton.setColour(juce::TextButton::textColourOffId, ds::color::kBgInset);
    saveSoundButton.onClick = [this] { handleSaveSoundAsScene(); };
    rigInspector.addAndMakeVisible(saveSoundButton);

    autoRestoreLastSceneToggle.setButtonText(juce::String::fromUTF8("Auto-restaurar última escena (MUTE)"));
    autoRestoreLastSceneToggle.setToggleState(settingsData.autoLoadLastSceneOnStartup, juce::dontSendNotification);
    autoRestoreLastSceneToggle.onClick = [this]
    {
        settingsData.autoLoadLastSceneOnStartup = autoRestoreLastSceneToggle.getToggleState();
        (void) appSettings.save(settingsData);
    };
    rigInspector.addAndMakeVisible(autoRestoreLastSceneToggle);

    standaloneHeaderLabel.setText("STANDALONE Y RUTAS (IK MULTIMEDIA)", juce::dontSendNotification);
    standaloneHeaderLabel.setFont(ds::monoFont(11.0f, true));
    standaloneHeaderLabel.setColour(juce::Label::textColourId, ds::color::kTextSecondary);
    rigInspector.addAndMakeVisible(standaloneHeaderLabel);

    launchStandaloneButton.setButtonText("Abrir " + AmpliTubeLocator::engineDisplayName(selectedRigEngine) + " Standalone");
    launchStandaloneButton.onClick = [this] { handleLaunchStandalone(); };
    rigInspector.addAndMakeVisible(launchStandaloneButton);

    reclaimAudioButton.setButtonText("Recuperar audio");
    reclaimAudioButton.onClick = [this] { handleReclaimAudio(); };
    rigInspector.addAndMakeVisible(reclaimAudioButton);

    openInstallFolderButton.setButtonText(juce::String::fromUTF8("Carpeta instalación"));
    openInstallFolderButton.onClick = [this]
    {
        if (ampliTubeStatus.isStandaloneFound(selectedRigEngine))
            ampliTubeStatus.getStandaloneExe(selectedRigEngine).getParentDirectory().revealToUser();
    };
    rigInspector.addAndMakeVisible(openInstallFolderButton);

    openPresetsFolderButton.setButtonText("Presets (solo lectura)");
    openPresetsFolderButton.onClick = [this]
    {
        if (ampliTubeStatus.presetsDirectoryFound)
            ampliTubeStatus.presetsDirectory.revealToUser();
    };
    rigInspector.addAndMakeVisible(openPresetsFolderButton);

    addAndMakeVisible(rigInspector);

    // -----------------------------------------------------------------------
    // 5. Persistent Bottom Audio Strip (52 px)
    // -----------------------------------------------------------------------
    guitarInputLabel.setText("DI:", juce::dontSendNotification);
    guitarInputLabel.setFont(ds::monoFont(11.5f, true));
    guitarInputLabel.setColour(juce::Label::textColourId, ds::color::kAccentCopper);
    addAndMakeVisible(guitarInputLabel);

    guitarInputBox.setTooltip(
        juce::String::fromUTF8("Aísla el canal físico de tu guitarra para evitar cruce con micrófonos en la UMC204HD."));
    guitarInputBox.onChange = [this]
    {
        const int idx = guitarInputBox.getSelectedId() - 1;
        if (idx >= 0)
            handleGuitarInputChannelSelected(idx);
    };
    addAndMakeVisible(guitarInputBox);

    diMeter.onClipResetClicked = [this] { audioEngine.resetClipIndicators(); };
    outMeter.onClipResetClicked = [this] { audioEngine.resetClipIndicators(); };
    addAndMakeVisible(diMeter);
    addAndMakeVisible(outMeter);

    quickBypassButton.setButtonText("Bypass");
    quickBypassButton.setTooltip("Activa o desactiva Bypass del plugin VST3.");
    quickBypassButton.onClick = [this]
    {
        const bool next = !audioEngine.isPluginBypassed();
        audioEngine.setPluginBypassed(next);
        bypassVst3Toggle.setToggleState(next, juce::dontSendNotification);
        updateControlStates();
    };
    addAndMakeVisible(quickBypassButton);

    emergencyMuteButton.setButtonText("MUTE ACTIVO");
    emergencyMuteButton.setTitle("Mute de emergencia");
    emergencyMuteButton.setTooltip(juce::String::fromUTF8("Silencia inmediatamente toda salida de audio (Ctrl+M o F12)."));
    emergencyMuteButton.onClick = [this]
    {
        audioEngine.setEmergencyMute(!audioEngine.isEmergencyMuted());
        updateMuteVisualState();
    };
    addAndMakeVisible(emergencyMuteButton);

    monitorToggle.setButtonText("Mon. SW");
    monitorToggle.setTooltip(juce::String::fromUTF8("Monitorización por software (mantén MIX en PB en tu UMC204HD)."));
    monitorToggle.setToggleState(audioEngine.isSoftwareMonitoringEnabled(), juce::dontSendNotification);
    monitorToggle.onClick = [this] { audioEngine.setSoftwareMonitoringEnabled(monitorToggle.getToggleState()); };
    addAndMakeVisible(monitorToggle);

    compactTunerButton.setButtonText("OmniTune: --");
    compactTunerButton.setTooltip("Clic para abrir el afinador OmniTune (Ctrl+3).");
    compactTunerButton.onClick = [this] { selectModule(kModTuner); };
    addAndMakeVisible(compactTunerButton);

    // -----------------------------------------------------------------------
    // Register & wire all 8 modules
    // -----------------------------------------------------------------------
    moduleComponents = {
        &rigWorkspace,
        &mySoundsComponent,
        &omniTuneComponent,
        &dashboardComponent,
        &practiceComponent,
        &toneLabComponent,
        &studioAndTheoryComponent,
        &settingsComponent,
        &omniTabsComponent
    };
    for (auto* comp : moduleComponents)
        addChildComponent(comp);

    omniTabsComponent.onLoadSceneRequested = [this](const juce::String& sceneId)
    {
        handleLoadSceneById(sceneId);
    };

    dashboardComponent.onOpenAudioSettingsRequested = [this] { openAudioSettingsDialog(); };
    dashboardComponent.onOpenRigTabRequested = [this] { selectModule(kModRig); };
    dashboardComponent.onOpenMySoundsTabRequested = [this] { selectModule(kModSounds); };
    dashboardComponent.onOpenTunerTabRequested = [this] { selectModule(kModTuner); };
    dashboardComponent.onOpenPluginEditorRequested = [this] { handleOpenPluginEditor(); };

    mySoundsComponent.onLoadSceneRequested = [this](const juce::String& sceneId)
    {
        selectModule(kModRig);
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
        selectModule(kModRig);
        handleLoadSceneById(sceneId);
    };

    settingsComponent.onGuitarInputChannelSelected = [this](int idx) { handleGuitarInputChannelSelected(idx); };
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

    ampliTubeStatusLabel.setText(
        "Deteccion local (solo lectura): AmpliTube 5 [VST3=" + juce::String(ampliTubeStatus.vst3Found ? "OK" : "No")
        + " App=" + juce::String(ampliTubeStatus.standaloneFound ? "OK" : "No")
        + "] | TONEX [VST3=" + juce::String(ampliTubeStatus.tonexVst3Found ? "OK" : "No")
        + " App=" + juce::String(ampliTubeStatus.tonexStandaloneFound ? "OK" : "No")
        + "] | Presets=" + juce::String(ampliTubeStatus.presetsDirectoryFound ? "OK" : "No")
        + " | v" + kVersionString + (kAsioCompiledIn ? " (WASAPI+ASIO)" : " (WASAPI)"),
        juce::dontSendNotification);

    const auto initEngineName = AmpliTubeLocator::engineDisplayName(selectedRigEngine);
    rigStatusMessage = ampliTubeStatus.isVst3Found(selectedRigEngine)
        ? juce::String::fromUTF8("Listo. Pulsa 'Cargar ") + initEngineName
          + juce::String::fromUTF8(" VST3' o selecciona una escena en 'Mis sonidos'.")
        : juce::String::fromUTF8("No se detectó ") + initEngineName
          + juce::String::fromUTF8(".vst3. Selecciona otro motor o verifica tu instalación.");

    refreshGuitarInputSelector();
    refreshRigSceneSelector();
    updateMuteVisualState();
    selectModule(std::clamp(settingsData.lastActiveModule, 0, kModCount - 1), false);
    updateControlStates();
    setSize(1360, 820);
    applyVisualModeSettings();

    if (startupDecision.mode == StartupMode::normal
        && settingsData.autoLoadLastSceneOnStartup
        && settingsData.lastUsedSceneId.isNotEmpty()
        && ampliTubeStatus.anyVst3Found())
    {
        const auto sceneToRestore = settingsData.lastUsedSceneId;
        juce::MessageManager::callAsync([this, sceneToRestore] { handleLoadSceneById(sceneToRestore); });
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

void MainComponent::selectModule(int index, bool persist, bool headlessCapture)
{
    const int previousModule = activeModuleIndex;
    activeModuleIndex = std::clamp(index, 0, kModCount - 1);
    sidebarNav.setSelectedIndex(activeModuleIndex);
    for (int i = 0; i < kModCount; ++i)
        moduleComponents[static_cast<size_t>(i)]->setVisible(i == activeModuleIndex);

    if (previousModule == kModOmniTabs && activeModuleIndex != kModOmniTabs)
        omniTabsComponent.onModuleDeactivated();
    if (activeModuleIndex == kModOmniTabs)
        omniTabsComponent.onModuleActivated(headlessCapture);

    if (persist && settingsData.lastActiveModule != activeModuleIndex)
    {
        settingsData.lastActiveModule = activeModuleIndex;
        (void) appSettings.save(settingsData);
    }

    if (activeModuleIndex == kModRig)
        refreshRigSceneSelector();
    else if (activeModuleIndex == kModSounds)
        mySoundsComponent.ensureLoaded();

    // Immediate refresh for newly exposed Settings tab
    if (activeModuleIndex == kModSettings)
    {
        settingsSyncTickCounter = 0;
        settingsComponent.syncFromState(settingsData,
                                        audioEngine.getAvailableInputChannelNames(),
                                        audioEngine.getGuitarInputChannel(),
                                        latestTelemetry,
                                        audioEngine.getCallbackTimingStats());
    }

    resized();
    repaint();
}

juce::File MainComponent::findScanWorkerExecutable() const
{
    return juce::File::getSpecialLocation(juce::File::currentExecutableFile)
        .getParentDirectory()
        .getChildFile("OmniTube5ScanWorker.exe");
}

void MainComponent::closePluginEditorWindow()
{
    editorWindow.reset();
}

void MainComponent::handleLoadAmpliTubeVst3()
{
    (void) handleLoadRigEngineVst3(selectedRigEngine);
}

bool MainComponent::handleLoadRigEngineVst3(RigEngineKind targetEngine)
{
    const auto engineName = AmpliTubeLocator::engineDisplayName(targetEngine);
    if (!ampliTubeStatus.isVst3Found(targetEngine))
    {
        rigStatusMessage = "No se ha detectado " + engineName + ".vst3 en el equipo.";
        updateControlStates();
        return false;
    }

    if (audioEngine.isSuspendedForExternalApp())
    {
        rigStatusMessage = "Recupera primero el dispositivo de audio antes de cargar el VST3.";
        updateControlStates();
        return false;
    }

    closePluginEditorWindow();
    if (audioEngine.isPluginLoaded())
    {
        audioEngine.unloadVst3Plugin();
        awaitingPluginValidation = false;
        pendingValidationSceneId.clear();
        activeSceneId.clear();
        activeSceneName = "Ninguna";
    }

    std::vector<juce::PluginDescription> descriptions;
    juce::String err;
    const auto workerExe = findScanWorkerExecutable();
    const auto bundlePath = ampliTubeStatus.getVst3Bundle(targetEngine);

    bool scanned = false;
    if (workerExe.existsAsFile())
        scanned = Vst3PluginHost::scanVst3InSubprocess(workerExe, bundlePath, descriptions, err);
    else
    {
        Vst3PluginHost fallbackScanner;
        scanned = fallbackScanner.scanVst3File(bundlePath, descriptions, err);
    }

    if (!scanned || descriptions.empty())
    {
        rigStatusMessage = "Error en escaneo VST3 (" + engineName + "): " + err;
        updateControlStates();
        return false;
    }

    const auto& desc = descriptions.front();
    const juce::String sceneId = (targetEngine == RigEngineKind::tonex)
        ? juce::String("tonex-active-session")
        : juce::String("amplitube-active-session");

    (void) recoveryJournal.beginCandidateAttempt(sceneId, desc.name, desc.version, "loadPlugin");

    if (!audioEngine.loadVst3Plugin(desc, err))
    {
        (void) recoveryJournal.recordAttemptFailure(err);
        rigStatusMessage = "Error al cargar " + engineName + " VST3: " + err;
        updateControlStates();
        return false;
    }

    selectedRigEngine = targetEngine;
    rigEngineBox.setSelectedId(selectedRigEngine == RigEngineKind::tonex ? 2 : 1, juce::dontSendNotification);
    if (settingsData.preferredRigEngine != AmpliTubeLocator::engineKey(selectedRigEngine))
    {
        settingsData.preferredRigEngine = AmpliTubeLocator::engineKey(selectedRigEngine);
        (void) appSettings.save(settingsData);
    }

    (void) recoveryJournal.updateAttemptStage("stabilizing");
    awaitingPluginValidation = true;
    pendingValidationSceneId = sceneId;
    rigStatusMessage = engineName + " cargado (" + desc.version
                     + juce::String::fromUTF8(") — esperando estabilización de audio...");
    updateControlStates();
    return true;
}

void MainComponent::handleUnloadAmpliTubeVst3()
{
    closePluginEditorWindow();
    audioEngine.unloadVst3Plugin();
    awaitingPluginValidation = false;
    pendingValidationSceneId.clear();
    activeSceneId.clear();
    activeSceneName = "Ninguna";
    rigStatusMessage = "Plugin VST3 descargado de forma segura.";
    refreshRigSceneSelector();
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

    const auto activeName = audioEngine.getTelemetrySnapshot().pluginName;
    const auto titlePrefix = activeName.isNotEmpty()
        ? activeName
        : AmpliTubeLocator::engineDisplayName(selectedRigEngine);
    editorWindow = std::make_unique<PluginEditorWindow>(
        titlePrefix + juce::String::fromUTF8(" — Editor nativo (OmniTube 5)"),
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

    activeSceneId = rec.sceneId;
    activeSceneName = rec.name;
    settingsData.lastUsedSceneId = rec.sceneId;
    (void) appSettings.save(settingsData);
    if (mySoundsComponent.isLoaded())
        mySoundsComponent.refreshScenes();
    refreshRigSceneSelector();

    rigStatusMessage = "Escena '" + rec.name + "' guardada ("
                     + juce::String(static_cast<int>(stateBytes.getSize())) + " bytes, SHA-256 OK).";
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

    const auto requiredEngine = AmpliTubeLocator::inferEngineFromPluginId(rec.pluginId);
    const auto requiredEngineName = AmpliTubeLocator::engineDisplayName(requiredEngine);
    if (!ampliTubeStatus.isVst3Found(requiredEngine))
    {
        rigStatusMessage = "Esta escena requiere " + requiredEngineName + ".vst3 (no detectado en el equipo).";
        updateControlStates();
        return;
    }

    const auto currentSnap = audioEngine.getTelemetrySnapshot();
    const bool needsEngineSwitch = !audioEngine.isPluginLoaded()
        || (AmpliTubeLocator::inferEngineFromPluginId(currentSnap.pluginName) != requiredEngine);
    if (needsEngineSwitch)
    {
        if (!handleLoadRigEngineVst3(requiredEngine))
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
    inputGainKnob.setValue(rec.inputGainLinear, juce::dontSendNotification);
    outputGainKnob.setValue(rec.outputGainLinear, juce::dontSendNotification);

    (void) recoveryJournal.updateAttemptStage("stabilizing");
    awaitingPluginValidation = true;
    pendingValidationSceneId = rec.sceneId;
    activeSceneId = rec.sceneId;
    activeSceneName = rec.name;

    (void) sceneManager.touchLastUsed(rec.sceneId);
    settingsData.lastUsedSceneId = rec.sceneId;
    (void) appSettings.save(settingsData);
    if (mySoundsComponent.isLoaded())
        mySoundsComponent.refreshScenes();
    refreshRigSceneSelector();

    rigStatusMessage = "Escena '" + rec.name + "' restaurada (" + juce::String(static_cast<int>(stateBytes.getSize()))
                     + (versionMismatch ? " bytes — aviso: cambio de version de plugin)." : " bytes).");
    updateControlStates();
}

void MainComponent::handleRestoreLastValidated()
{
    juce::MemoryBlock stateBytes;
    SceneSnapshotMetadata meta;
    juce::String err;

    if (!recoveryJournal.loadLastKnownGoodPayload(stateBytes, meta, err))
    {
        rigStatusMessage = "No hay estado validado recuperable: " + err;
        updateControlStates();
        return;
    }

    const auto requiredEngine = AmpliTubeLocator::inferEngineFromPluginId(meta.pluginId);
    const auto currentSnap = audioEngine.getTelemetrySnapshot();
    const bool needsEngineSwitch = !audioEngine.isPluginLoaded()
        || (AmpliTubeLocator::inferEngineFromPluginId(currentSnap.pluginName) != requiredEngine);
    if (needsEngineSwitch)
    {
        if (!handleLoadRigEngineVst3(requiredEngine))
            return;
    }

    (void) recoveryJournal.beginCandidateAttempt(meta.sceneId, meta.pluginId, meta.pluginVersion, "restoreLastValidated");
    if (!audioEngine.restorePluginState(stateBytes, err))
    {
        (void) recoveryJournal.recordAttemptFailure(err);
        rigStatusMessage = "Error al restaurar estado validado: " + err;
        updateControlStates();
        return;
    }

    (void) recoveryJournal.updateAttemptStage("stabilizing");
    awaitingPluginValidation = true;
    pendingValidationSceneId = meta.sceneId;
    activeSceneId = meta.sceneId;
    activeSceneName = meta.sceneName.isNotEmpty() ? meta.sceneName : meta.sceneId;
    rigStatusMessage = "Estado validado restaurado (" + juce::String(static_cast<int>(stateBytes.getSize()))
                     + juce::String::fromUTF8(" bytes) — verificando estabilidad...");
    refreshRigSceneSelector();
    updateControlStates();
}

void MainComponent::handleLaunchStandalone()
{
    const auto engineName = AmpliTubeLocator::engineDisplayName(selectedRigEngine);
    if (!ampliTubeStatus.isStandaloneFound(selectedRigEngine))
    {
        rigStatusMessage = engineName + " Standalone no detectado en el equipo.";
        updateControlStates();
        return;
    }

    closePluginEditorWindow();
    if (audioEngine.isPluginLoaded())
        audioEngine.unloadVst3Plugin();
    audioEngine.suspendForExternalApp();

    juce::String err;
    if (!StandaloneLauncher::launchStandalone(ampliTubeStatus.getStandaloneExe(selectedRigEngine), err))
        rigStatusMessage = "Error al abrir " + engineName + " Standalone: " + err;
    else
        rigStatusMessage = "Audio liberado y " + engineName + " Standalone lanzado. Al volver, pulsa 'Recuperar audio'.";
    updateControlStates();
}

void MainComponent::handleReclaimAudio()
{
    audioEngine.resumeAfterExternalApp();
    rigStatusMessage = "Dispositivo de audio recuperado (MUTE activo por seguridad).";
    updateMuteVisualState();
    updateControlStates();
}

void MainComponent::updateMuteVisualState()
{
    const bool muted = audioEngine.isEmergencyMuted();
    if (lastRenderedMuted.has_value() && *lastRenderedMuted == muted)
        return;

    lastRenderedMuted = muted;
    emergencyMuteButton.setButtonText(muted ? "MUTE ACTIVO" : "MUTE");
    emergencyMuteButton.setColour(juce::TextButton::buttonColourId,
                                  muted ? ds::color::kErrorRed : ds::color::kBgElevated);
    emergencyMuteButton.setColour(juce::TextButton::textColourOffId,
                                  muted ? ds::color::kBgInset : ds::color::kTextPrimary);
}

void MainComponent::updateControlStates()
{
    const bool loaded = audioEngine.isPluginLoaded();
    const bool suspended = audioEngine.isSuspendedForExternalApp();
    const bool bypassed = audioEngine.isPluginBypassed();
    const bool canRestore = startupDecision.hasLastKnownGood || startupDecision.hasPreviousValidated;
    const juce::String loadedPluginName = loaded ? audioEngine.getTelemetrySnapshot().pluginName : juce::String();

    if (controlStatesInitialized
        && loaded == lastCtrlLoaded
        && suspended == lastCtrlSuspended
        && bypassed == lastCtrlBypassed
        && safeModeBannerVisible == lastCtrlSafeBanner
        && canRestore == lastCtrlCanRestore
        && selectedRigEngine == lastCtrlSelectedEngine
        && loadedPluginName == lastCtrlLoadedPluginName
        && rigStatusMessage == lastCtrlStatusMsg)
    {
        return;
    }

    controlStatesInitialized = true;
    lastCtrlLoaded = loaded;
    lastCtrlSuspended = suspended;
    lastCtrlBypassed = bypassed;
    lastCtrlSafeBanner = safeModeBannerVisible;
    lastCtrlCanRestore = canRestore;
    lastCtrlSelectedEngine = selectedRigEngine;
    lastCtrlLoadedPluginName = loadedPluginName;
    lastCtrlStatusMsg = rigStatusMessage;

    const auto selectedName = AmpliTubeLocator::engineDisplayName(selectedRigEngine);
    const auto loadedEngine = AmpliTubeLocator::inferEngineFromPluginId(loadedPluginName);
    const auto activeEditorName = (loaded && loadedPluginName.isNotEmpty()) ? loadedPluginName : selectedName;
    const bool canLoadOrSwitch = !suspended
                              && ampliTubeStatus.isVst3Found(selectedRigEngine)
                              && (!loaded || loadedEngine != selectedRigEngine);

    safeModeBanner.setVisible(safeModeBannerVisible);
    safeModeRestoreButton.setVisible(safeModeBannerVisible);
    safeModeContinueButton.setVisible(safeModeBannerVisible);
    safeModeRestoreButton.setEnabled(canRestore);

    if (!loaded)
        loadVst3Button.setButtonText("Cargar " + selectedName + " VST3");
    else if (loadedEngine != selectedRigEngine)
        loadVst3Button.setButtonText("Cambiar a " + selectedName + " VST3");
    else
        loadVst3Button.setButtonText(selectedName + " cargado");

    loadVst3Button.setEnabled(canLoadOrSwitch);
    openEditorButton.setButtonText("Abrir editor " + activeEditorName + " (F2)");
    unloadVst3Button.setEnabled(loaded);
    openEditorButton.setEnabled(loaded);
    bypassVst3Toggle.setEnabled(loaded);
    saveSoundButton.setEnabled(loaded);
    restoreSnapshotButton.setEnabled(!suspended && ampliTubeStatus.anyVst3Found());

    quickBypassButton.setEnabled(loaded);
    quickBypassButton.setColour(juce::TextButton::buttonColourId,
                                (loaded && bypassed) ? ds::color::kWarnAmber : ds::color::kBgElevated);
    quickBypassButton.setColour(juce::TextButton::textColourOffId,
                                (loaded && bypassed) ? ds::color::kBgInset : ds::color::kTextPrimary);

    launchStandaloneButton.setButtonText("Abrir " + selectedName + " Standalone");
    launchStandaloneButton.setEnabled(ampliTubeStatus.isStandaloneFound(selectedRigEngine));
    reclaimAudioButton.setEnabled(suspended);
    openInstallFolderButton.setEnabled(ampliTubeStatus.isStandaloneFound(selectedRigEngine));
    openPresetsFolderButton.setEnabled(ampliTubeStatus.presetsDirectoryFound);

    if (rigStatusLabel.getText() != rigStatusMessage)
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
    options.dialogBackgroundColour = ds::color::kBgPanel;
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
    // Performance optimization (§13.1): skip UI work when minimized or hidden (RT audio unaffected)
    if (auto* topWin = dynamic_cast<juce::DocumentWindow*>(getTopLevelComponent()))
    {
        if (topWin->isMinimised())
            return;
    }

    latestTelemetry = audioEngine.getTelemetrySnapshot();
    if (latestTelemetry.deviceName != lastKnownDeviceName
        || latestTelemetry.deviceOpen != lastKnownDeviceOpen
        || latestTelemetry.selectedGuitarInputChannel != lastKnownInputChannel)
    {
        lastKnownDeviceName = latestTelemetry.deviceName;
        lastKnownDeviceOpen = latestTelemetry.deviceOpen;
        lastKnownInputChannel = latestTelemetry.selectedGuitarInputChannel;
        refreshGuitarInputSelector();
    }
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
                const auto validatedName = latestTelemetry.pluginName.isNotEmpty()
                    ? latestTelemetry.pluginName
                    : AmpliTubeLocator::engineDisplayName(selectedRigEngine);
                rigStatusMessage = validatedName + " (" + latestTelemetry.pluginVersion
                                 + ") validado | Escena: " + activeSceneName
                                 + " | Latencia plugin: " + juce::String(latestTelemetry.pluginLatencySamples) + " muestras.";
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
            rigStatusMessage = juce::String::fromUTF8("Alerta: salida no finita detectada (MUTE activo).");
            audioEngine.setEmergencyMute(true);
        }
    }

    // 1. Update Top Utility Bar pills (dirty-checked internally)
    scenePill.setStatus("Escena: " + activeSceneName,
                        activeSceneName != "Ninguna" ? StatusPill::State::ok : StatusPill::State::neutral,
                        juce::String::fromUTF8("Clic para cambiar de escena en 1 clic o abrir Mis sonidos"));

    if (latestTelemetry.suspendedForStandalone)
    {
        audioPill.setStatus("Audio: Cedido a Standalone", StatusPill::State::warning,
                            "Dispositivo liberado para AmpliTube Standalone.");
    }
    else if (latestTelemetry.deviceOpen)
    {
        const double latMs = latestTelemetry.sampleRate > 0.0
            ? (1000.0 * (latestTelemetry.reportedInputLatencySamples + latestTelemetry.reportedOutputLatencySamples) / latestTelemetry.sampleRate)
            : 0.0;
        audioPill.setStatus(
            latestTelemetry.audioApiName + " | "
            + juce::String(static_cast<int>(latestTelemetry.sampleRate / 1000.0)) + "k/"
            + juce::String(latestTelemetry.bufferSize) + " (" + juce::String(latMs, 1) + " ms)",
            latestTelemetry.xrunCount > 0 ? StatusPill::State::warning : StatusPill::State::ok,
            latestTelemetry.deviceName + " — clic para abrir Ajustes de audio");
    }
    else
    {
        audioPill.setStatus("Audio: Sin dispositivo", StatusPill::State::warning,
                            "Clic para abrir Ajustes de audio (ASIO / WASAPI)");
    }

    if (latestTelemetry.pluginLoaded)
    {
        const auto activePlugName = latestTelemetry.pluginName.isNotEmpty()
            ? latestTelemetry.pluginName
            : AmpliTubeLocator::engineDisplayName(selectedRigEngine);
        pluginPill.setStatus(
            latestTelemetry.pluginBypassed ? (activePlugName + ": BYPASS") : (activePlugName + ": ACTIVO"),
            latestTelemetry.pluginBypassed ? StatusPill::State::warning : StatusPill::State::ok,
            "Clic para abrir el editor nativo de " + activePlugName + " (F2)");
    }
    else
    {
        const auto selectedName = AmpliTubeLocator::engineDisplayName(selectedRigEngine);
        pluginPill.setStatus(selectedName + ": Cargar VST3", StatusPill::State::neutral,
                             "Clic para cargar " + selectedName + " VST3");
    }

    const auto metroTel = audioEngine.getMetronomeTelemetry();
    metroPill.setStatus(
        juce::String(metroTel.running ? "Click: ON (" : "Click: OFF (")
        + juce::String(static_cast<int>(std::round(metroTel.currentBpm))) + " BPM)",
        metroTel.running ? StatusPill::State::ok : StatusPill::State::neutral,
        "Clic para iniciar o detener el metrónomo");

    // 2. Update Persistent Bottom Audio Strip LED meters
    diMeter.updateLevel(latestTelemetry.diRms, latestTelemetry.diPeak, latestTelemetry.diClipped);
    outMeter.updateLevel(latestTelemetry.outRms, latestTelemetry.outPeak, latestTelemetry.outClipped);

    // 3. Poll OmniTune (skip ring-copy + biquads on silence when hidden on non-tuner tabs)
    const bool activeTabNeedsTuner = (activeModuleIndex == kModTuner
                                   || activeModuleIndex == kModHome
                                   || activeModuleIndex == kModToneLab
                                   || activeModuleIndex == kModStudio);
    tuner::TunerReading tunerReading;
    if (activeTabNeedsTuner
        || latestTelemetry.diPeak >= 0.0005f
        || lastCompactTunerText != "OmniTune: --")
    {
        tunerReading = omniTuneEngine.pollFromAudioEngine(
            audioEngine, settingsData.lowPowerVisualMode ? 0.1 : (1.0 / 30.0));
    }

    if (tunerReading.hasPitch)
    {
        std::ostringstream toss;
        toss << tunerReading.fullNoteName.toStdString()
             << " " << (tunerReading.smoothedCents >= 0.0 ? "+" : "")
             << std::fixed << std::setprecision(1) << tunerReading.smoothedCents << "ct"
             << (tunerReading.inTune ? " [OK]" : "");
        const auto txt = juce::String(toss.str());
        const auto col = tunerReading.inTune ? ds::color::kOkGreen : ds::color::kAccentCopperHi;
        if (lastCompactTunerText != txt)
        {
            lastCompactTunerText = txt;
            compactTunerButton.setButtonText(txt);
        }
        if (lastCompactTunerColour != col)
        {
            lastCompactTunerColour = col;
            compactTunerButton.setColour(juce::TextButton::textColourOffId, col);
        }
    }
    else
    {
        static const juce::String kEmptyTuner { "OmniTune: --" };
        if (lastCompactTunerText != kEmptyTuner)
        {
            lastCompactTunerText = kEmptyTuner;
            compactTunerButton.setButtonText(kEmptyTuner);
        }
        if (lastCompactTunerColour != ds::color::kTextSecondary)
        {
            lastCompactTunerColour = ds::color::kTextSecondary;
            compactTunerButton.setColour(juce::TextButton::textColourOffId, ds::color::kTextSecondary);
        }
    }

    // 4. Update ONLY the active visible module (§13.1 zero wasted CPU on hidden tabs!)
    switch (activeModuleIndex)
    {
        case kModRig:
        {
            SignalChainWidget::ChainState cs;
            cs.inputLabel = "CH " + juce::String(latestTelemetry.selectedGuitarInputChannel + 1)
                          + (latestTelemetry.selectedGuitarInputName.isNotEmpty()
                                 ? (juce::String::fromUTF8(" — ") + latestTelemetry.selectedGuitarInputName)
                                 : juce::String());
            cs.diPeakDb = static_cast<float>(math::linearToDbfs(latestTelemetry.diPeak));
            cs.pluginLoaded = latestTelemetry.pluginLoaded;
            cs.pluginBypassed = latestTelemetry.pluginBypassed;
            cs.pluginName = latestTelemetry.pluginName.isNotEmpty()
                ? latestTelemetry.pluginName
                : (AmpliTubeLocator::engineDisplayName(selectedRigEngine) + " VST3");
            cs.pluginVersion = latestTelemetry.pluginVersion;
            cs.pluginLatencySamples = latestTelemetry.pluginLatencySamples;
            cs.activeSceneName = activeSceneName;
            cs.emergencyMuted = latestTelemetry.emergencyMuted;
            cs.softwareMonitoring = latestTelemetry.softwareMonitoringEnabled;
            cs.outPeakDb = static_cast<float>(math::linearToDbfs(latestTelemetry.outPeak));
            signalChainWidget.setState(cs);

            juce::String devText;
            if (latestTelemetry.suspendedForStandalone)
                devText = "Audio liberado para AmpliTube 5 Standalone. Pulsa 'Recuperar audio' al volver.";
            else if (latestTelemetry.deviceOpen)
            {
                const double latIn = latestTelemetry.sampleRate > 0.0 ? (1000.0 * latestTelemetry.reportedInputLatencySamples / latestTelemetry.sampleRate) : 0.0;
                const double latOut = latestTelemetry.sampleRate > 0.0 ? (1000.0 * latestTelemetry.reportedOutputLatencySamples / latestTelemetry.sampleRate) : 0.0;
                devText << latestTelemetry.deviceName << " (" << latestTelemetry.audioApiName << ") | "
                        << juce::String(latestTelemetry.sampleRate, 0) << " Hz | Buffer: " << latestTelemetry.bufferSize
                        << " | Latencia E/S: " << juce::String(latIn, 1) << "/" << juce::String(latOut, 1)
                        << " ms | CPU: " << juce::String(latestTelemetry.cpuUsagePercent, 1)
                        << "% | XRuns: " << latestTelemetry.xrunCount;
            }
            else
                devText = juce::String::fromUTF8("Sin dispositivo de audio abierto — haz clic en la pastilla de Audio arriba para seleccionar ASIO/WASAPI.");

            if (audioDeviceInfoLabel.getText() != devText)
                audioDeviceInfoLabel.setText(devText, juce::dontSendNotification);
            break;
        }
        case kModTuner:
            omniTuneComponent.setReading(tunerReading);
            break;
        case kModHome:
            dashboardComponent.updateLiveState(latestTelemetry, tunerReading, activeSceneName, settingsData.defaultGuitarName);
            break;
        case kModPractice:
            practiceComponent.updateLiveState(latestTelemetry, settingsData.lastUsedSceneId, activeSceneName, settingsData.defaultGuitarName);
            break;
        case kModToneLab:
            toneLabComponent.updateLiveState(latestTelemetry, tunerReading);
            break;
        case kModStudio:
            studioAndTheoryComponent.updateLiveState(latestTelemetry, tunerReading);
            break;
        case kModSettings:
            if (++settingsSyncTickCounter >= 6)
            {
                settingsSyncTickCounter = 0;
                settingsComponent.syncFromState(settingsData,
                                                audioEngine.getAvailableInputChannelNames(),
                                                audioEngine.getGuitarInputChannel(),
                                                latestTelemetry,
                                                audioEngine.getCallbackTimingStats());
            }
            break;
        default:
            break;
    }

    updateControlStates();
}

void MainComponent::applyVisualModeSettings()
{
    compactToggleButton.setColour(juce::TextButton::buttonColourId,
                                  settingsData.compactMode ? ds::color::kSelection : ds::color::kBgElevated);
    startTimerHz(settingsData.lowPowerVisualMode ? 10 : 30);
    resized();
    repaint();
}

bool MainComponent::keyPressed(const juce::KeyPress& key)
{
    const auto mods = key.getModifiers();

    if (key.getKeyCode() == juce::KeyPress::F12Key
        || (mods.isCommandDown() && !mods.isShiftDown() && (key.getKeyCode() == 'M' || key.getKeyCode() == 'm')))
    {
        audioEngine.setEmergencyMute(!audioEngine.isEmergencyMuted());
        updateMuteVisualState();
        return true;
    }

    if (key.getKeyCode() == juce::KeyPress::F2Key)
    {
        if (audioEngine.isPluginLoaded())
            handleOpenPluginEditor();
        return true;
    }

    if (mods.isCommandDown() && !mods.isShiftDown() && (key.getKeyCode() == 'I' || key.getKeyCode() == 'i'))
    {
        settingsData.inspectorVisible = !settingsData.inspectorVisible;
        (void) appSettings.save(settingsData);
        resized();
        return true;
    }

    if (mods.isCommandDown() && !mods.isShiftDown() && (key.getKeyCode() == 'B' || key.getKeyCode() == 'b'))
    {
        settingsData.sidebarCollapsed = !settingsData.sidebarCollapsed;
        sidebarNav.setCollapsed(settingsData.sidebarCollapsed);
        (void) appSettings.save(settingsData);
        resized();
        return true;
    }

    if (mods.isCommandDown() && mods.isShiftDown() && (key.getKeyCode() == 'C' || key.getKeyCode() == 'c'))
    {
        settingsData.compactMode = !settingsData.compactMode;
        (void) appSettings.save(settingsData);
        applyVisualModeSettings();
        return true;
    }

    if (mods.isCommandDown() && mods.isShiftDown() && (key.getKeyCode() == 'L' || key.getKeyCode() == 'l'))
    {
        settingsData.lowPowerVisualMode = !settingsData.lowPowerVisualMode;
        (void) appSettings.save(settingsData);
        applyVisualModeSettings();
        return true;
    }

    if (mods.isCommandDown() && !mods.isShiftDown() && !mods.isAltDown())
    {
        const int code = key.getKeyCode();
        if (code >= '1' && code <= '9')
        {
            selectModule(code - '1');
            return true;
        }
    }

    return false;
}

void MainComponent::paint(juce::Graphics& g)
{
    g.fillAll(ds::color::kBgMain);

    const int topH = settingsData.compactMode ? 32 : ds::metrics::kTopBarH;
    const int botH = ds::metrics::kBottomBarH;

    // Top Utility Bar background
    g.setColour(ds::color::kBgToolbar);
    g.fillRect(0, 0, getWidth(), topH);
    g.setColour(ds::color::kBorder);
    g.drawHorizontalLine(topH - 1, 0.0f, static_cast<float>(getWidth()));

    // Bottom Persistent Audio Strip background
    const int botY = getHeight() - botH;
    g.setColour(ds::color::kBgPanel);
    g.fillRect(0, botY, getWidth(), botH);
    g.setColour(ds::color::kBorder);
    g.drawHorizontalLine(botY, 0.0f, static_cast<float>(getWidth()));

    // Right Inspector background when visible on Rig
    if (rigInspector.isVisible())
    {
        const auto ir = rigInspector.getBounds();
        g.setColour(ds::color::kBgPanel);
        g.fillRect(ir);
        g.setColour(ds::color::kBorder);
        g.drawVerticalLine(ir.getX(), static_cast<float>(ir.getY()), static_cast<float>(ir.getBottom()));
    }
}

void MainComponent::refreshRigSceneSelector()
{
    if (quickSceneBox.isPopupActive())
        return;

    cachedRigScenes = sceneManager.listScenes();
    quickSceneBox.clear(juce::dontSendNotification);

    for (auto& btn : favoriteSceneButtons)
        rigWorkspace.removeChildComponent(btn.get());
    favoriteSceneButtons.clear();

    if (cachedRigScenes.empty())
    {
        quickSceneBox.addItem(juce::String::fromUTF8("Sin escenas guardadas (abre editor AmpliTube → Guardar sonido)"), 1);
        quickSceneBox.setSelectedId(1, juce::dontSendNotification);
        quickSceneBox.setEnabled(false);
        prevSceneButton.setEnabled(false);
        nextSceneButton.setEnabled(false);
    }
    else
    {
        quickSceneBox.setEnabled(true);
        prevSceneButton.setEnabled(cachedRigScenes.size() > 1);
        nextSceneButton.setEnabled(cachedRigScenes.size() > 1);

        int selectedIdx = -1;
        for (size_t i = 0; i < cachedRigScenes.size(); ++i)
        {
            const auto& sc = cachedRigScenes[i];
            const bool isTonex = (AmpliTubeLocator::inferEngineFromPluginId(sc.pluginId) == RigEngineKind::tonex);
            juce::String label = (sc.favorite ? juce::String::fromUTF8("★ ") : juce::String())
                               + sc.name + "  [" + sc.category + (isTonex ? " | TONEX]" : "]");
            quickSceneBox.addItem(label, static_cast<int>(i) + 1);
            if (sc.sceneId == activeSceneId)
                selectedIdx = static_cast<int>(i);
        }

        if (selectedIdx >= 0)
            quickSceneBox.setSelectedId(selectedIdx + 1, juce::dontSendNotification);
        else
            quickSceneBox.setTextWhenNothingSelected(juce::String::fromUTF8("Elegir sonido guardado..."));

        // Populate up to 6 quick-access buttons (favorites first, fallback to recent scenes)
        std::vector<SceneRecord> quickList;
        for (const auto& sc : cachedRigScenes)
        {
            if (sc.favorite && quickList.size() < 6)
                quickList.push_back(sc);
        }
        if (quickList.empty())
        {
            for (const auto& sc : cachedRigScenes)
            {
                if (quickList.size() < 6)
                    quickList.push_back(sc);
            }
        }

        for (const auto& sc : quickList)
        {
            auto btn = std::make_unique<juce::TextButton>(
                (sc.favorite ? juce::String::fromUTF8("★ ") : juce::String()) + sc.name);
            const bool isActive = (sc.sceneId == activeSceneId);
            btn->setColour(juce::TextButton::buttonColourId, isActive ? ds::color::kSelection : ds::color::kBgPanel);
            btn->setColour(juce::TextButton::textColourOffId, isActive ? ds::color::kAccentCopperHi : ds::color::kTextPrimary);
            btn->setTooltip("Cargar escena '" + sc.name + "' (" + sc.category + ") en 1 clic");
            const auto targetId = sc.sceneId;
            juce::Component::SafePointer<MainComponent> safeThis(this);
            btn->onClick = [safeThis, targetId]
            {
                juce::MessageManager::callAsync([safeThis, targetId]
                {
                    if (safeThis != nullptr)
                        safeThis->handleLoadSceneById(targetId);
                });
            };
            rigWorkspace.addAndMakeVisible(*btn);
            favoriteSceneButtons.push_back(std::move(btn));
        }
    }

    layoutRigWorkspace();
}

void MainComponent::stepRigScene(int delta)
{
    if (cachedRigScenes.empty())
        return;

    int cur = -1;
    for (size_t i = 0; i < cachedRigScenes.size(); ++i)
    {
        if (cachedRigScenes[i].sceneId == activeSceneId)
        {
            cur = static_cast<int>(i);
            break;
        }
    }

    const int n = static_cast<int>(cachedRigScenes.size());
    int next = (cur < 0) ? 0 : ((cur + delta) % n + n) % n;
    handleLoadSceneById(cachedRigScenes[static_cast<size_t>(next)].sceneId);
}

void MainComponent::showQuickScenePopupMenu()
{
    const auto scenes = sceneManager.listScenes();
    juce::PopupMenu menu;

    if (scenes.empty())
    {
        menu.addItem(1, juce::String::fromUTF8("Sin escenas guardadas (abre editor AmpliTube y guarda una)"), false, false);
    }
    else
    {
        int itemId = 100;
        for (const auto& sc : scenes)
        {
            if (sc.favorite)
            {
                const bool isTonex = (AmpliTubeLocator::inferEngineFromPluginId(sc.pluginId) == RigEngineKind::tonex);
                menu.addItem(itemId,
                             juce::String::fromUTF8("★ ") + sc.name + "  [" + sc.category + (isTonex ? " | TONEX]" : "]"),
                             true,
                             sc.sceneId == activeSceneId);
            }
            ++itemId;
        }

        bool hadFavs = false;
        for (const auto& sc : scenes)
            if (sc.favorite) { hadFavs = true; break; }
        if (hadFavs)
            menu.addSeparator();

        itemId = 100;
        for (const auto& sc : scenes)
        {
            if (!sc.favorite)
            {
                const bool isTonex = (AmpliTubeLocator::inferEngineFromPluginId(sc.pluginId) == RigEngineKind::tonex);
                menu.addItem(itemId,
                             sc.name + "  [" + sc.category + (isTonex ? " | TONEX]" : "]"),
                             true,
                             sc.sceneId == activeSceneId);
            }
            ++itemId;
        }
    }

    menu.addSeparator();
    menu.addItem(999, "Abrir biblioteca Mis sonidos (Ctrl+2)");

    juce::Component::SafePointer<MainComponent> safeThis(this);
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&scenePill),
                       [safeThis, scenes](int chosen)
                       {
                           if (safeThis == nullptr || chosen == 0)
                               return;
                           if (chosen == 999)
                           {
                               safeThis->selectModule(kModSounds);
                               return;
                           }
                           const int idx = chosen - 100;
                           if (idx >= 0 && idx < static_cast<int>(scenes.size()))
                               safeThis->handleLoadSceneById(scenes[static_cast<size_t>(idx)].sceneId);
                       });
}

void MainComponent::layoutRigWorkspace()
{
    auto b = rigWorkspace.getLocalBounds().reduced(16);

    // Signal Chain Hero Visualizer (scales proportionally, fills top cleanly)
    const int chainH = std::clamp(b.getHeight() / 4, 112, 162);
    signalChainWidget.setBounds(b.removeFromTop(chainH));
    b.removeFromTop(12);

    // 1-Click Quick Scene Selector Row
    auto sceneRow = b.removeFromTop(30);
    quickSceneLabel.setBounds(sceneRow.removeFromLeft(116));
    prevSceneButton.setBounds(sceneRow.removeFromLeft(30));
    sceneRow.removeFromLeft(4);
    const int boxW = std::clamp(sceneRow.getWidth() - 150, 220, 420);
    quickSceneBox.setBounds(sceneRow.removeFromLeft(boxW));
    sceneRow.removeFromLeft(4);
    nextSceneButton.setBounds(sceneRow.removeFromLeft(30));
    sceneRow.removeFromLeft(8);
    openMySoundsQuickButton.setBounds(sceneRow.removeFromLeft(105));

    // Quick Favorites Strip (shown whenever user has at least 1 saved scene)
    if (!favoriteSceneButtons.empty())
    {
        b.removeFromTop(8);
        auto favRow = b.removeFromTop(28);
        const int n = static_cast<int>(favoriteSceneButtons.size());
        const int gap = 6;
        const int btnW = std::min(180, (favRow.getWidth() - gap * (n - 1)) / n);
        for (auto& btn : favoriteSceneButtons)
        {
            btn->setBounds(favRow.removeFromLeft(btnW));
            favRow.removeFromLeft(gap);
        }
    }

    b.removeFromTop(12);

    // Primary VST3 Engine Selector & Action Toolbar (2 compact rows — zero clipping at 1024..2560 px)
    auto engineRow = b.removeFromTop(32);
    rigEngineLabel.setBounds(engineRow.removeFromLeft(82));
    rigEngineBox.setBounds(engineRow.removeFromLeft(175));
    engineRow.removeFromLeft(8);
    loadVst3Button.setBounds(engineRow.removeFromLeft(195));
    engineRow.removeFromLeft(8);
    openEditorButton.setBounds(engineRow.removeFromLeft(195));

    b.removeFromTop(8);
    auto actionRow = b.removeFromTop(30);
    unloadVst3Button.setBounds(actionRow.removeFromLeft(125));
    actionRow.removeFromLeft(8);
    bypassVst3Toggle.setBounds(actionRow.removeFromLeft(110));
    actionRow.removeFromLeft(8);
    restoreSnapshotButton.setBounds(actionRow.removeFromLeft(190));

    b.removeFromTop(16);

    // Tactile Studio Gain Knobs Row
    auto knobArea = b.removeFromTop(124);
    inputGainKnob.setBounds(knobArea.removeFromLeft(130));
    knobArea.removeFromLeft(24);
    outputGainKnob.setBounds(knobArea.removeFromLeft(130));

    b.removeFromTop(14);
    rigStatusLabel.setBounds(b.removeFromTop(24));
    b.removeFromTop(6);
    audioDeviceInfoLabel.setBounds(b.removeFromTop(22));
    b.removeFromTop(4);
    ampliTubeStatusLabel.setBounds(b.removeFromTop(20));
}

void MainComponent::layoutRigInspector()
{
    auto b = rigInspector.getLocalBounds().reduced(14);

    inspectorHeaderLabel.setBounds(b.removeFromTop(20));
    b.removeFromTop(8);

    sceneNameInput.setBounds(b.removeFromTop(28));
    b.removeFromTop(8);

    auto metaRow = b.removeFromTop(28);
    const int halfW = (metaRow.getWidth() - 6) / 2;
    sceneCategoryBox.setBounds(metaRow.removeFromLeft(halfW));
    metaRow.removeFromLeft(6);
    sceneTuningBox.setBounds(metaRow);

    b.removeFromTop(8);
    presetHintInput.setBounds(b.removeFromTop(28));
    b.removeFromTop(8);
    sceneNotesInput.setBounds(b.removeFromTop(72));
    b.removeFromTop(10);
    saveSoundButton.setBounds(b.removeFromTop(32));
    b.removeFromTop(10);
    autoRestoreLastSceneToggle.setBounds(b.removeFromTop(24));

    b.removeFromTop(20);
    standaloneHeaderLabel.setBounds(b.removeFromTop(20));
    b.removeFromTop(8);
    launchStandaloneButton.setBounds(b.removeFromTop(30));
    b.removeFromTop(6);
    reclaimAudioButton.setBounds(b.removeFromTop(28));
    b.removeFromTop(6);
    auto folderRow = b.removeFromTop(28);
    const int fw = (folderRow.getWidth() - 6) / 2;
    openInstallFolderButton.setBounds(folderRow.removeFromLeft(fw));
    folderRow.removeFromLeft(6);
    openPresetsFolderButton.setBounds(folderRow);
}

void MainComponent::resized()
{
    auto area = getLocalBounds();

    // 1. Top Utility Bar
    const int topH = settingsData.compactMode ? 32 : ds::metrics::kTopBarH;
    auto topBar = area.removeFromTop(topH).reduced(10, 4);
    brandWidget.setBounds(topBar.removeFromLeft(126));
    topBar.removeFromLeft(8);

    inspectorToggleButton.setBounds(topBar.removeFromRight(80));
    topBar.removeFromRight(6);
    compactToggleButton.setBounds(topBar.removeFromRight(80));
    topBar.removeFromRight(10);

    const int availW = topBar.getWidth();
    const int pillW = std::max(145, (availW - 24) / 4);
    scenePill.setBounds(topBar.removeFromLeft(pillW));
    topBar.removeFromLeft(8);
    audioPill.setBounds(topBar.removeFromLeft(pillW + 24));
    topBar.removeFromLeft(8);
    pluginPill.setBounds(topBar.removeFromLeft(pillW));
    topBar.removeFromLeft(8);
    metroPill.setBounds(topBar);

    // Optional Safe Mode banner
    if (safeModeBannerVisible)
    {
        auto safeRow = area.removeFromTop(42).reduced(8, 4);
        safeModeContinueButton.setBounds(safeRow.removeFromRight(145).reduced(2, 0));
        safeModeRestoreButton.setBounds(safeRow.removeFromRight(175).reduced(2, 0));
        safeModeBanner.setBounds(safeRow);
    }

    // 5. Persistent Bottom Audio Strip
    auto botBar = area.removeFromBottom(ds::metrics::kBottomBarH).reduced(10, 8);
    guitarInputLabel.setBounds(botBar.removeFromLeft(24));
    guitarInputBox.setBounds(botBar.removeFromLeft(168));
    botBar.removeFromLeft(10);

    compactTunerButton.setBounds(botBar.removeFromRight(138));
    botBar.removeFromRight(8);
    monitorToggle.setBounds(botBar.removeFromRight(84));
    botBar.removeFromRight(8);
    emergencyMuteButton.setBounds(botBar.removeFromRight(120));
    botBar.removeFromRight(8);
    quickBypassButton.setBounds(botBar.removeFromRight(72));
    botBar.removeFromRight(10);

    const int meterW = std::max(130, (botBar.getWidth() - 10) / 2);
    diMeter.setBounds(botBar.removeFromLeft(meterW));
    botBar.removeFromLeft(10);
    outMeter.setBounds(botBar);

    // 2. Left Navigation Rail
    const int sideW = sidebarNav.isCollapsed() ? ds::metrics::kSidebarSlimW : ds::metrics::kSidebarW;
    sidebarNav.setBounds(area.removeFromLeft(sideW));

    // 4. Collapsible Right Contextual Inspector (shown on Rig when enabled & width permits)
    const bool showInspector = (activeModuleIndex == kModRig) && settingsData.inspectorVisible && (area.getWidth() > 760);
    rigInspector.setVisible(showInspector);
    inspectorToggleButton.setVisible(activeModuleIndex == kModRig);
    if (showInspector)
    {
        rigInspector.setBounds(area.removeFromRight(ds::metrics::kInspectorW));
        layoutRigInspector();
    }

    // 3. Central Active Module Workspace
    for (auto* comp : moduleComponents)
        comp->setBounds(area);

    layoutRigWorkspace();
}

void MainComponent::captureAllModulesToDirectory(const juce::File& outputDir, int width, int height)
{
    (void) outputDir.createDirectory();
    setBounds(0, 0, width, height);
    resized();

    const char* fileNames[kModCount] {
        "01_rig.png",
        "02_mis_sonidos.png",
        "03_omnitune.png",
        "04_inicio.png",
        "05_practica.png",
        "06_tonelab.png",
        "07_estudio_teoria.png",
        "08_ajustes.png",
        "09_omnitabs.png"
    };

    for (int i = 0; i < kModCount; ++i)
    {
        selectModule(i, false, true);
        resized();
        timerCallback();
        auto img = createComponentSnapshot(getLocalBounds(), true, 1.0f);
        const auto target = outputDir.getChildFile(fileNames[i]);
        (void) target.deleteFile();
        if (auto stream = target.createOutputStream())
        {
            juce::PNGImageFormat png;
            png.writeImageToStream(img, *stream);
        }
    }
}
} // namespace omnitube::ui
