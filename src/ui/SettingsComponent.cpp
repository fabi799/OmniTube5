#include "ui/SettingsComponent.h"
#include "OmniTubeVersion.h"

namespace omnitube::ui
{
SettingsComponent::SettingsComponent(const AppPaths& paths,
                                     const AmpliTubeInstallationInfo& info)
    : appPaths(paths),
      ampliTubeInfo(info),
      updateManager(paths),
      localModelManager(paths)
{
    // -----------------------------------------------------------------------
    // Sub-tab 1: General y Diagnóstico
    // -----------------------------------------------------------------------
    inputSectionLabel.setText(
        juce::String::fromUTF8("Entrada de Guitarra y Aislamiento de Micrófono"),
        juce::dontSendNotification);
    inputSectionLabel.setFont(juce::FontOptions(15.0f, juce::Font::bold));
    inputSectionLabel.setColour(juce::Label::textColourId, colors::kAmber);
    generalTab.addAndMakeVisible(inputSectionLabel);

    inputHintLabel.setText(
        juce::String::fromUTF8(
            "Si tienes guitarra y micrófono conectados en la misma interfaz (p. ej. Behringer UMC204HD), "
            "elige aquí (o en la barra superior) únicamente el canal físico de la guitarra. "
            "Tanto OmniTune como AmpliTube 5 VST3 recibirán solo ese canal."),
        juce::dontSendNotification);
    inputHintLabel.setFont(juce::FontOptions(12.5f));
    inputHintLabel.setColour(juce::Label::textColourId, colors::kTextSecondary);
    generalTab.addAndMakeVisible(inputHintLabel);

    guitarInputLabel.setText("Canal de Guitarra (DI):", juce::dontSendNotification);
    guitarInputLabel.setColour(juce::Label::textColourId, colors::kTextPrimary);
    generalTab.addAndMakeVisible(guitarInputLabel);

    guitarInputBox.onChange = [this]
    {
        const int idx = guitarInputBox.getSelectedId() - 1;
        if (idx >= 0 && onGuitarInputChannelSelected)
            onGuitarInputChannelSelected(idx);
    };
    generalTab.addAndMakeVisible(guitarInputBox);

    openAudioSettingsButton.setButtonText("Ajustes de dispositivo de audio...");
    openAudioSettingsButton.onClick = [this]
    {
        if (onOpenAudioSettingsRequested)
            onOpenAudioSettingsRequested();
    };
    generalTab.addAndMakeVisible(openAudioSettingsButton);

    profileSectionLabel.setText("Perfil y Arranque Seguro", juce::dontSendNotification);
    profileSectionLabel.setFont(juce::FontOptions(15.0f, juce::Font::bold));
    profileSectionLabel.setColour(juce::Label::textColourId, colors::kCopper);
    generalTab.addAndMakeVisible(profileSectionLabel);

    guitarNameLabel.setText("Guitarra activa:", juce::dontSendNotification);
    guitarNameLabel.setColour(juce::Label::textColourId, colors::kTextPrimary);
    generalTab.addAndMakeVisible(guitarNameLabel);

    guitarNameEditor.setTextToShowWhenEmpty("Ej. Squier Affinity Stratocaster HSS", colors::kTextSecondary);
    generalTab.addAndMakeVisible(guitarNameEditor);

    saveGuitarNameButton.setButtonText("Guardar perfil");
    saveGuitarNameButton.onClick = [this]
    {
        if (onGuitarNameChanged)
            onGuitarNameChanged(guitarNameEditor.getText().trim());
    };
    generalTab.addAndMakeVisible(saveGuitarNameButton);

    autoRestoreToggle.setButtonText(
        juce::String::fromUTF8("Cargar última escena validada al iniciar (siempre en MUTE seguro)"));
    autoRestoreToggle.onClick = [this]
    {
        if (onAutoRestoreChanged)
            onAutoRestoreChanged(autoRestoreToggle.getToggleState());
    };
    generalTab.addAndMakeVisible(autoRestoreToggle);

    diagnosticsSectionLabel.setText(juce::String::fromUTF8("Diagnóstico real y rutas del sistema"),
                                    juce::dontSendNotification);
    diagnosticsSectionLabel.setFont(juce::FontOptions(15.0f, juce::Font::bold));
    diagnosticsSectionLabel.setColour(juce::Label::textColourId, colors::kAmber);
    generalTab.addAndMakeVisible(diagnosticsSectionLabel);

    diagnosticsBox.setMultiLine(true);
    diagnosticsBox.setReadOnly(true);
    diagnosticsBox.setScrollbarsShown(true);
    diagnosticsBox.setFont(juce::FontOptions(12.5f));
    generalTab.addAndMakeVisible(diagnosticsBox);

    copyDiagnosticsButton.setButtonText(juce::String::fromUTF8("Copiar diagnóstico"));
    copyDiagnosticsButton.onClick = [this]
    {
        juce::SystemClipboard::copyTextToClipboard(diagnosticsBox.getText());
        copyFeedbackLabel.setText(juce::String::fromUTF8("Diagnóstico copiado al portapapeles."),
                                  juce::dontSendNotification);
    };
    generalTab.addAndMakeVisible(copyDiagnosticsButton);

    copyFeedbackLabel.setFont(juce::FontOptions(12.5f));
    copyFeedbackLabel.setColour(juce::Label::textColourId, colors::kOkGreen);
    generalTab.addAndMakeVisible(copyFeedbackLabel);

    // -----------------------------------------------------------------------
    // Sub-tab 2: Actualizaciones y Rendimiento Visual (§19, §27.11)
    // -----------------------------------------------------------------------
    visualSectionLabel.setText(juce::String::fromUTF8("Rendimiento Visual y Accesibilidad"),
                               juce::dontSendNotification);
    visualSectionLabel.setFont(juce::FontOptions(14.5f, juce::Font::bold));
    visualSectionLabel.setColour(juce::Label::textColourId, colors::kAmber);
    updatesTab.addAndMakeVisible(visualSectionLabel);

    lowPowerModeToggle.setButtonText(juce::String::fromUTF8("Modo bajo consumo visual (refresco UI 10 Hz)"));
    lowPowerModeToggle.setTooltip(juce::String::fromUTF8("Reduce el consumo gráfico/CPU de la interfaz sin afectar al hilo de audio."));
    lowPowerModeToggle.onClick = [this]
    {
        if (onLowPowerVisualModeChanged)
            onLowPowerVisualModeChanged(lowPowerModeToggle.getToggleState());
    };
    updatesTab.addAndMakeVisible(lowPowerModeToggle);

    compactModeToggle.setButtonText(juce::String::fromUTF8("Modo compacto (oculta cabecera superior)"));
    compactModeToggle.setTooltip(juce::String::fromUTF8("Aprovecha más espacio vertical en pantallas pequeñas (Ctrl+Shift+C)."));
    compactModeToggle.onClick = [this]
    {
        if (onCompactModeChanged)
            onCompactModeChanged(compactModeToggle.getToggleState());
    };
    updatesTab.addAndMakeVisible(compactModeToggle);

    shortcutsHintLabel.setText(
        juce::String::fromUTF8("Atajos globales: Ctrl+M / F12 = Mute de emergencia | Ctrl+1..8 = Pestañas | F2 = Editor AmpliTube | Ctrl+Shift+C = Compacto | Ctrl+Shift+L = Bajo consumo"),
        juce::dontSendNotification);
    shortcutsHintLabel.setFont(juce::FontOptions(12.0f));
    shortcutsHintLabel.setColour(juce::Label::textColourId, colors::kTextSecondary);
    updatesTab.addAndMakeVisible(shortcutsHintLabel);

    updatesSectionLabel.setText(juce::String::fromUTF8("Actualizaciones Seguras (HTTPS + ECDSA P-256 + SHA-256)"),
                                juce::dontSendNotification);
    updatesSectionLabel.setFont(juce::FontOptions(14.5f, juce::Font::bold));
    updatesSectionLabel.setColour(juce::Label::textColourId, colors::kCopper);
    updatesTab.addAndMakeVisible(updatesSectionLabel);

    installedVersionLabel.setText(juce::String::fromUTF8("Versión instalada: v") + kVersionString,
                                  juce::dontSendNotification);
    installedVersionLabel.setColour(juce::Label::textColourId, colors::kTextPrimary);
    updatesTab.addAndMakeVisible(installedVersionLabel);

    latestVersionLabel.setText(juce::String::fromUTF8("Última disponible: Sin comprobar (modo offline OK)"),
                               juce::dontSendNotification);
    latestVersionLabel.setColour(juce::Label::textColourId, colors::kTextSecondary);
    updatesTab.addAndMakeVisible(latestVersionLabel);

    lastCheckLabel.setText(juce::String::fromUTF8("Última comprobación: Nunca"), juce::dontSendNotification);
    lastCheckLabel.setColour(juce::Label::textColourId, colors::kTextSecondary);
    updatesTab.addAndMakeVisible(lastCheckLabel);

    channelLabel.setText("Canal:", juce::dontSendNotification);
    channelLabel.setColour(juce::Label::textColourId, colors::kTextPrimary);
    updatesTab.addAndMakeVisible(channelLabel);

    channelBox.addItem("Stable (recomendado)", 1);
    channelBox.addItem("Beta", 2);
    channelBox.addItem("Development", 3);
    channelBox.setSelectedId(1, juce::dontSendNotification);
    channelBox.onChange = [this] { emitUpdateSettings(); };
    updatesTab.addAndMakeVisible(channelBox);

    checkOnStartupToggle.setButtonText(juce::String::fromUTF8("Comprobar al iniciar"));
    checkOnStartupToggle.onClick = [this] { emitUpdateSettings(); };
    updatesTab.addAndMakeVisible(checkOnStartupToggle);

    installOnExitToggle.setButtonText(juce::String::fromUTF8("Instalar al cerrar (protege audio/grabación)"));
    installOnExitToggle.setToggleState(true, juce::dontSendNotification);
    installOnExitToggle.onClick = [this] { emitUpdateSettings(); };
    updatesTab.addAndMakeVisible(installOnExitToggle);

    manifestUrlLabel.setText("URL Manifiesto HTTPS:", juce::dontSendNotification);
    manifestUrlLabel.setColour(juce::Label::textColourId, colors::kTextPrimary);
    updatesTab.addAndMakeVisible(manifestUrlLabel);

    manifestUrlEditor.setTextToShowWhenEmpty("https://... (opcional; funciona 100% sin Internet)", colors::kTextSecondary);
    updatesTab.addAndMakeVisible(manifestUrlEditor);

    saveManifestUrlButton.setButtonText("Guardar URL");
    saveManifestUrlButton.onClick = [this] { emitUpdateSettings(); };
    updatesTab.addAndMakeVisible(saveManifestUrlButton);

    tokenLabel.setText("Token solo lectura (repo privado):", juce::dontSendNotification);
    tokenLabel.setColour(juce::Label::textColourId, colors::kTextPrimary);
    updatesTab.addAndMakeVisible(tokenLabel);

    tokenInputEditor.setPasswordCharacter(0x2022);
    tokenInputEditor.setTextToShowWhenEmpty("Guardado en Windows Credential Manager (nunca en disco/Git)", colors::kTextSecondary);
    updatesTab.addAndMakeVisible(tokenInputEditor);

    saveTokenButton.setButtonText("Guardar token");
    saveTokenButton.onClick = [this]
    {
        juce::String err;
        if (updater::CredentialStore::saveReadOnlyToken(tokenInputEditor.getText(), err))
        {
            tokenInputEditor.clear();
            errorStatusLabel.setText({}, juce::dontSendNotification);
        }
        else
        {
            errorStatusLabel.setText("Error credencial: " + err, juce::dontSendNotification);
        }
        refreshTokenStatusLabel();
    };
    updatesTab.addAndMakeVisible(saveTokenButton);

    clearTokenButton.setButtonText("Eliminar token");
    clearTokenButton.onClick = [this]
    {
        (void) updater::CredentialStore::deleteReadOnlyToken();
        refreshTokenStatusLabel();
    };
    updatesTab.addAndMakeVisible(clearTokenButton);

    tokenStatusLabel.setFont(juce::FontOptions(12.0f));
    updatesTab.addAndMakeVisible(tokenStatusLabel);
    refreshTokenStatusLabel();

    checkUpdatesButton.setButtonText("Buscar actualizaciones");
    checkUpdatesButton.onClick = [this] { handleCheckUpdatesAsync(); };
    updatesTab.addAndMakeVisible(checkUpdatesButton);

    verifyLocalButton.setButtonText("Verificar paquete local...");
    verifyLocalButton.setTooltip(juce::String::fromUTF8("Verifica offline un archivo update-manifest.json y su paquete ZIP con ECDSA P-256 + SHA-256."));
    verifyLocalButton.onClick = [this] { handleVerifyLocalPackage(); };
    updatesTab.addAndMakeVisible(verifyLocalButton);

    downloadButton.setButtonText("Descargar");
    downloadButton.setEnabled(false);
    downloadButton.onClick = [this] { handleDownloadUpdateAsync(); };
    updatesTab.addAndMakeVisible(downloadButton);

    cancelButton.setButtonText("Cancelar");
    cancelButton.setEnabled(false);
    cancelButton.onClick = [this] { cancelFlag.store(true); };
    updatesTab.addAndMakeVisible(cancelButton);

    installRestartButton.setButtonText("Instalar y reiniciar");
    installRestartButton.setEnabled(false);
    installRestartButton.onClick = [this] { handleInstallAndRestart(); };
    updatesTab.addAndMakeVisible(installRestartButton);

    rollbackLabel.setText(juce::String::fromUTF8("Versiones anteriores (rollback):"), juce::dontSendNotification);
    rollbackLabel.setColour(juce::Label::textColourId, colors::kTextPrimary);
    updatesTab.addAndMakeVisible(rollbackLabel);

    updatesTab.addAndMakeVisible(rollbackBox);

    rollbackButton.setButtonText(juce::String::fromUTF8("Restaurar versión"));
    rollbackButton.onClick = [this] { handleRestoreRollback(); };
    updatesTab.addAndMakeVisible(rollbackButton);

    progressStatusLabel.setText("Estado: Listo (funciona 100% sin Internet).", juce::dontSendNotification);
    progressStatusLabel.setColour(juce::Label::textColourId, colors::kTextPrimary);
    updatesTab.addAndMakeVisible(progressStatusLabel);

    verificationStatusLabel.setText(juce::String::fromUTF8("Verificación criptográfica: Sin paquete cargado."), juce::dontSendNotification);
    verificationStatusLabel.setColour(juce::Label::textColourId, colors::kTextSecondary);
    updatesTab.addAndMakeVisible(verificationStatusLabel);

    errorStatusLabel.setColour(juce::Label::textColourId, colors::kErrorRed);
    updatesTab.addAndMakeVisible(errorStatusLabel);

    releaseNotesBox.setMultiLine(true);
    releaseNotesBox.setReadOnly(true);
    releaseNotesBox.setScrollbarsShown(true);
    releaseNotesBox.setText(juce::String::fromUTF8(
        "Notas de lanzamiento: sin actualización pendiente.\n"
        "• Los datos de usuario (%LOCALAPPDATA%\\OmniTube5\\) y los presets originales de AmpliTube 5 nunca se sobrescriben al actualizar ni al desinstalar.\n"
        "• Ninguna actualización reinicia OmniTube mientras grabas, usas el Looper o hay audio activo sin MUTE."));
    updatesTab.addAndMakeVisible(releaseNotesBox);

    refreshRollbackList();

    // =========================================================================
    // Sub-tab 3: IA Local (00_LOCAL_FIRST.md)
    // =========================================================================
    aiSectionLabel.setText(juce::String::fromUTF8("INFRAESTRUCTURA IA LOCAL (100 % OFFLINE, OPT-IN, CERO SUBIDA DE AUDIO)"), juce::dontSendNotification);
    aiSectionLabel.setFont(juce::FontOptions(14.0f, juce::Font::bold));
    aiSectionLabel.setColour(juce::Label::textColourId, colors::kAmber);
    aiTab.addAndMakeVisible(aiSectionLabel);

    aiStorageLabel.setText(juce::String::fromUTF8("Carpeta de modelos y cachés IA (compatible con SSD secundario):"), juce::dontSendNotification);
    aiTab.addAndMakeVisible(aiStorageLabel);

    aiStorageEditor.setReadOnly(true);
    aiStorageEditor.setTextToShowWhenEmpty(appPaths.getDefaultAiRootDir().getFullPathName(), colors::kTextSecondary);
    aiTab.addAndMakeVisible(aiStorageEditor);

    aiBrowseStorageButton.setButtonText("Elegir carpeta...");
    aiBrowseStorageButton.onClick = [this]
    {
        activeChooser = std::make_unique<juce::FileChooser>(
            juce::String::fromUTF8("Elegir carpeta de almacenamiento para modelos y caché IA"),
            localModelManager.getAiRootDir());
        activeChooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                                   [this](const juce::FileChooser& fc)
        {
            const auto dir = fc.getResult();
            if (dir == juce::File()) return;
            aiStorageEditor.setText(dir.getFullPathName(), juce::dontSendNotification);
            localModelManager.setCustomAiRootDir(dir);
            emitAiSettings();
            refreshAiStatusAndModels();
        });
    };
    aiTab.addAndMakeVisible(aiBrowseStorageButton);

    aiResetStorageButton.setButtonText("Por defecto");
    aiResetStorageButton.onClick = [this]
    {
        aiStorageEditor.clear();
        localModelManager.setCustomAiRootDir({});
        emitAiSettings();
        refreshAiStatusAndModels();
    };
    aiTab.addAndMakeVisible(aiResetStorageButton);

    aiStorageHealthLabel.setFont(juce::FontOptions(12.0f));
    aiStorageHealthLabel.setColour(juce::Label::textColourId, colors::kTextSecondary);
    aiTab.addAndMakeVisible(aiStorageHealthLabel);

    aiDeviceLabel.setText("Dispositivo preferido:", juce::dontSendNotification);
    aiTab.addAndMakeVisible(aiDeviceLabel);

    aiDeviceBox.addItem("Auto (GPU RTX / CPU fallback)", 1);
    aiDeviceBox.addItem("Solo GPU (CUDA Blackwell sm_120)", 2);
    aiDeviceBox.addItem("Solo CPU (fallback seguro)", 3);
    aiDeviceBox.setSelectedId(1, juce::dontSendNotification);
    aiDeviceBox.onChange = [this] { emitAiSettings(); };
    aiTab.addAndMakeVisible(aiDeviceBox);

    aiThreadsLabel.setText("Hilos CPU:", juce::dontSendNotification);
    aiTab.addAndMakeVisible(aiThreadsLabel);

    for (int t : { 1, 2, 4, 6, 8, 12, 16 })
        aiThreadsBox.addItem(juce::String(t) + " hilos", t);
    aiThreadsBox.setSelectedId(4, juce::dontSendNotification);
    aiThreadsBox.onChange = [this] { emitAiSettings(); };
    aiTab.addAndMakeVisible(aiThreadsBox);

    aiProbeButton.setButtonText("Diagnosticar GPU / Runtime");
    aiProbeButton.onClick = [this] { refreshAiStatusAndModels(); };
    aiTab.addAndMakeVisible(aiProbeButton);

    aiModelSelectBox.setTextWhenNothingSelected("Catálogo de modelos...");
    aiTab.addAndMakeVisible(aiModelSelectBox);

    aiImportModelButton.setButtonText("Importar modelo local...");
    aiImportModelButton.onClick = [this]
    {
        const auto& cat = localModelManager.getCatalog();
        const int idx = aiModelSelectBox.getSelectedItemIndex();
        if (idx < 0 || idx >= static_cast<int>(cat.size()))
            return;
        const auto modelId = cat[static_cast<size_t>(idx)].id;
        activeChooser = std::make_unique<juce::FileChooser>(
            juce::String::fromUTF8("Importar archivo de pesos local para ") + modelId,
            juce::File::getSpecialLocation(juce::File::userDocumentsDirectory));
        activeChooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                                   [this, modelId](const juce::FileChooser& fc)
        {
            const auto f = fc.getResult();
            if (!f.existsAsFile()) return;
            juce::String err;
            const bool ok = localModelManager.importLocalModelFile(modelId, f, {}, err);
            refreshAiStatusAndModels();
            if (!ok)
                aiStorageHealthLabel.setText("Error importando modelo: " + err, juce::dontSendNotification);
        });
    };
    aiTab.addAndMakeVisible(aiImportModelButton);

    aiClearCacheButton.setButtonText(juce::String::fromUTF8("Limpiar caché IA"));
    aiClearCacheButton.onClick = [this]
    {
        int64_t freed = 0;
        (void) localModelManager.cleanupIncompleteDownloads();
        (void) localModelManager.clearCache(freed);
        refreshAiStatusAndModels();
        aiStorageHealthLabel.setText(juce::String::fromUTF8("Caché IA limpiada (")
                                     + juce::String(static_cast<double>(freed) / (1024.0 * 1024.0), 2) + " MB liberados).",
                                     juce::dontSendNotification);
    };
    aiTab.addAndMakeVisible(aiClearCacheButton);

    aiDiagnosticsBox.setMultiLine(true);
    aiDiagnosticsBox.setReadOnly(true);
    aiDiagnosticsBox.setFont(juce::FontOptions(juce::Font::getDefaultMonospacedFontName(), 12.0f, juce::Font::plain));
    aiTab.addAndMakeVisible(aiDiagnosticsBox);

    subTabs.setTabBarDepth(28);
    subTabs.addTab(juce::String::fromUTF8("General y Diagnóstico"), colors::kBackground, &generalTab, false);
    subTabs.addTab(juce::String::fromUTF8("Actualizaciones y Rendimiento"), colors::kBackground, &updatesTab, false);
    subTabs.addTab("IA Local", colors::kBackground, &aiTab, false);
    addAndMakeVisible(subTabs);

    refreshAiStatusAndModels();
}

SettingsComponent::~SettingsComponent()
{
    joinWorkerThread();
}

void SettingsComponent::joinWorkerThread()
{
    cancelFlag.store(true);
    if (workerThread.joinable())
        workerThread.join();
    workerBusy.store(false);
}

void SettingsComponent::refreshTokenStatusLabel()
{
    const bool hasTok = updater::CredentialStore::hasReadOnlyToken();
    tokenStatusLabel.setText(
        hasTok ? "Credencial: Configurada en Windows Credential Manager"
               : juce::String::fromUTF8("Credencial: Sin token (modo offline / público)"),
        juce::dontSendNotification);
    tokenStatusLabel.setColour(juce::Label::textColourId, hasTok ? colors::kOkGreen : colors::kTextSecondary);
}

void SettingsComponent::refreshRollbackList()
{
    rollbackBox.clear(juce::dontSendNotification);
    const auto installDir = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory();
    const auto versions = updater::UpdateManager::listAvailableRollbackVersions(installDir);
    if (versions.isEmpty())
    {
        rollbackBox.addItem("Sin copias de rollback locales", 1);
        rollbackBox.setSelectedId(1, juce::dontSendNotification);
        rollbackButton.setEnabled(false);
    }
    else
    {
        for (int i = 0; i < versions.size(); ++i)
            rollbackBox.addItem(versions[i], i + 1);
        rollbackBox.setSelectedId(1, juce::dontSendNotification);
        rollbackButton.setEnabled(true);
    }
}

void SettingsComponent::emitUpdateSettings()
{
    if (!onUpdateSettingsChanged)
        return;

    juce::String ch = "stable";
    if (channelBox.getSelectedId() == 2) ch = "beta";
    else if (channelBox.getSelectedId() == 3) ch = "development";

    onUpdateSettingsChanged(ch,
                            checkOnStartupToggle.getToggleState(),
                            installOnExitToggle.getToggleState(),
                            manifestUrlEditor.getText().trim());
}

void SettingsComponent::handleCheckUpdatesAsync()
{
    if (workerBusy.load())
        return;

    const auto url = manifestUrlEditor.getText().trim();
    if (!updater::UpdateManager::isAllowedRemoteUrl(url))
    {
        errorStatusLabel.setText(
            juce::String::fromUTF8("Configura una URL HTTPS válida de manifiesto o usa 'Verificar paquete local...' en modo offline."),
            juce::dontSendNotification);
        return;
    }

    joinWorkerThread();
    cancelFlag.store(false);
    workerBusy.store(true);
    checkUpdatesButton.setEnabled(false);
    cancelButton.setEnabled(true);
    errorStatusLabel.setText({}, juce::dontSendNotification);
    progressStatusLabel.setText("Estado: Comprobando manifiesto firmado por HTTPS...", juce::dontSendNotification);

    const auto channel = channelBox.getSelectedId() == 2
        ? updater::UpdateChannel::beta
        : (channelBox.getSelectedId() == 3 ? updater::UpdateChannel::development : updater::UpdateChannel::stable);
    juce::Component::SafePointer<SettingsComponent> safeThis(this);

    workerThread = std::thread([safeThis, this, url, channel]()
    {
        updater::UpdateManifest manifest;
        juce::String err;
        const bool ok = updateManager.checkRemoteManifestSync(url, kVersionString, channel, manifest, err);
        const auto nowUtc = juce::Time::getCurrentTime().toISO8601(true);

        juce::MessageManager::callAsync([safeThis, ok, manifest, err, nowUtc]()
        {
            if (safeThis == nullptr)
                return;
            safeThis->workerBusy.store(false);
            safeThis->checkUpdatesButton.setEnabled(true);
            safeThis->cancelButton.setEnabled(false);
            safeThis->lastCheckLabel.setText(juce::String::fromUTF8("Última comprobación: ") + nowUtc,
                                             juce::dontSendNotification);

            if (ok)
            {
                safeThis->hasDetectedManifest = true;
                safeThis->detectedManifest = manifest;
                safeThis->latestVersionLabel.setText(
                    juce::String::fromUTF8("Última disponible: v") + manifest.version + " (" + updater::channelToString(manifest.channel) + ")",
                    juce::dontSendNotification);
                safeThis->latestVersionLabel.setColour(juce::Label::textColourId, colors::kOkGreen);
                safeThis->verificationStatusLabel.setText(
                    juce::String::fromUTF8("Verificación: Firma ECDSA P-256 válida."),
                    juce::dontSendNotification);
                safeThis->verificationStatusLabel.setColour(juce::Label::textColourId, colors::kOkGreen);
                safeThis->releaseNotesBox.setText(manifest.releaseNotes.isNotEmpty()
                                                      ? manifest.releaseNotes
                                                      : juce::String::fromUTF8("Sin notas adicionales."),
                                                  false);
                safeThis->progressStatusLabel.setText("Estado: Actualización lista para descargar.", juce::dontSendNotification);
                safeThis->downloadButton.setEnabled(true);
            }
            else
            {
                safeThis->progressStatusLabel.setText("Estado: Comprobación finalizada sin actualización aplicable.", juce::dontSendNotification);
                safeThis->errorStatusLabel.setText(err, juce::dontSendNotification);
            }
        });
    });
}

void SettingsComponent::handleVerifyLocalPackage()
{
    activeChooser = std::make_unique<juce::FileChooser>(
        juce::String::fromUTF8("Selecciona update-manifest.json (junto al paquete ZIP)"),
        appPaths.getUpdatesDir(),
        "*.json");

    activeChooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                               [this](const juce::FileChooser& fc)
                               {
                                   const auto manifestFile = fc.getResult();
                                   if (!manifestFile.existsAsFile())
                                       return;

                                   updater::UpdateManifest m;
                                   juce::String parseErr;
                                   if (!updater::UpdateManifest::parseJson(manifestFile.loadFileAsString(), m, parseErr))
                                   {
                                       errorStatusLabel.setText(parseErr, juce::dontSendNotification);
                                       return;
                                   }

                                   const auto zipFile = manifestFile.getSiblingFile(m.packageFileName);
                                   const auto channel = channelBox.getSelectedId() == 2
                                       ? updater::UpdateChannel::beta
                                       : (channelBox.getSelectedId() == 3 ? updater::UpdateChannel::development : updater::UpdateChannel::stable);
                                   const auto vr = updateManager.verifyLocalPackageAndManifest(manifestFile, zipFile, kVersionString, channel, false);

                                   if (vr.ok)
                                   {
                                       hasDetectedManifest = true;
                                       detectedManifest = m;
                                       verifiedPackageZip = zipFile;
                                       latestVersionLabel.setText(juce::String::fromUTF8("Última disponible: v") + m.version, juce::dontSendNotification);
                                       verificationStatusLabel.setText(vr.summary, juce::dontSendNotification);
                                       verificationStatusLabel.setColour(juce::Label::textColourId, colors::kOkGreen);
                                       errorStatusLabel.setText({}, juce::dontSendNotification);
                                       releaseNotesBox.setText(m.releaseNotes, false);
                                       installRestartButton.setEnabled(true);

                                       juce::String stageErr;
                                       if (installOnExitToggle.getToggleState()
                                           && updateManager.stageVerifiedUpdateForInstallOnExit(m, zipFile, stageErr))
                                       {
                                           progressStatusLabel.setText(
                                               juce::String::fromUTF8("Estado: Paquete verificado y preparado para 'Instalar al cerrar'."),
                                               juce::dontSendNotification);
                                       }
                                   }
                                   else
                                   {
                                       verificationStatusLabel.setText(juce::String::fromUTF8("Verificación RECHAZADA"), juce::dontSendNotification);
                                       verificationStatusLabel.setColour(juce::Label::textColourId, colors::kErrorRed);
                                       errorStatusLabel.setText(vr.error, juce::dontSendNotification);
                                   }
                               });
}

void SettingsComponent::handleDownloadUpdateAsync()
{
    if (workerBusy.load() || !hasDetectedManifest)
        return;

    joinWorkerThread();
    cancelFlag.store(false);
    workerBusy.store(true);
    downloadButton.setEnabled(false);
    cancelButton.setEnabled(true);
    errorStatusLabel.setText({}, juce::dontSendNotification);

    const auto manifestCopy = detectedManifest;
    const auto destZip = appPaths.getUpdatesDir().getChildFile("downloads").getChildFile(manifestCopy.packageFileName);
    juce::Component::SafePointer<SettingsComponent> safeThis(this);

    workerThread = std::thread([safeThis, this, manifestCopy, destZip]()
    {
        juce::String err;
        const bool ok = updateManager.downloadPackageSync(
            manifestCopy,
            destZip,
            cancelFlag,
            [safeThis](double frac)
            {
                juce::MessageManager::callAsync([safeThis, frac]()
                {
                    if (safeThis != nullptr)
                    {
                        safeThis->progressStatusLabel.setText(
                            "Descargando: " + juce::String(static_cast<int>(frac * 100.0)) + " %",
                            juce::dontSendNotification);
                    }
                });
            },
            err);

        juce::MessageManager::callAsync([safeThis, ok, manifestCopy, destZip, err]()
        {
            if (safeThis == nullptr)
                return;
            safeThis->workerBusy.store(false);
            safeThis->cancelButton.setEnabled(false);
            safeThis->downloadButton.setEnabled(!ok);

            if (ok)
            {
                safeThis->verifiedPackageZip = destZip;
                safeThis->verificationStatusLabel.setText(
                    juce::String::fromUTF8("Verificación OK: Firma ECDSA P-256 + SHA-256 confirmados."),
                    juce::dontSendNotification);
                safeThis->verificationStatusLabel.setColour(juce::Label::textColourId, colors::kOkGreen);
                safeThis->installRestartButton.setEnabled(true);

                juce::String stageErr;
                if (safeThis->installOnExitToggle.getToggleState()
                    && safeThis->updateManager.stageVerifiedUpdateForInstallOnExit(manifestCopy, destZip, stageErr))
                {
                    safeThis->progressStatusLabel.setText(
                        juce::String::fromUTF8("Estado: Descargado y listo para instalar al cerrar (o pulsa 'Instalar y reiniciar')."),
                        juce::dontSendNotification);
                }
            }
            else
            {
                safeThis->progressStatusLabel.setText("Estado: Descarga fallida o cancelada.", juce::dontSendNotification);
                safeThis->errorStatusLabel.setText(err, juce::dontSendNotification);
            }
        });
    });
}

void SettingsComponent::handleInstallAndRestart()
{
    if (!hasDetectedManifest || !verifiedPackageZip.existsAsFile())
    {
        errorStatusLabel.setText(juce::String::fromUTF8("No hay un paquete verificado listo para instalar."), juce::dontSendNotification);
        return;
    }

    // §27.8 Audio & recording protection guard
    updater::UpdateSafetyGuard::ActivitySnapshot snap;
    if (onQueryUpdateActivity)
        snap = onQueryUpdateActivity();

    const auto decision = updater::UpdateSafetyGuard::evaluate(snap);
    if (!decision.canRestartNow)
    {
        errorStatusLabel.setText(decision.blockReason, juce::dontSendNotification);
        return;
    }

    juce::String err;
    if (!updateManager.stageVerifiedUpdateForInstallOnExit(detectedManifest, verifiedPackageZip, err))
    {
        errorStatusLabel.setText(err, juce::dontSendNotification);
        return;
    }

    errorStatusLabel.setText({}, juce::dontSendNotification);
    progressStatusLabel.setText(
        juce::String::fromUTF8("Estado: Cerrando audio y VST3 de forma segura para aplicar actualización..."),
        juce::dontSendNotification);
    if (onRequestRestartForUpdate)
        onRequestRestartForUpdate();
}

void SettingsComponent::handleRestoreRollback()
{
    updater::UpdateSafetyGuard::ActivitySnapshot snap;
    if (onQueryUpdateActivity)
        snap = onQueryUpdateActivity();
    const auto decision = updater::UpdateSafetyGuard::evaluate(snap);
    if (!decision.canRestartNow)
    {
        errorStatusLabel.setText(decision.blockReason, juce::dontSendNotification);
        return;
    }

    const auto ver = rollbackBox.getText().trim();
    const auto installDir = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory();
    juce::String err;
    if (updater::UpdateManager::restoreRollbackVersion(installDir, ver, err))
    {
        errorStatusLabel.setText({}, juce::dontSendNotification);
        progressStatusLabel.setText(juce::String::fromUTF8("Rollback restaurado a ") + ver + ". Reinicia OmniTube 5.",
                                    juce::dontSendNotification);
    }
    else
    {
        errorStatusLabel.setText(err, juce::dontSendNotification);
    }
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
                guitarInputBox.addItem("IN " + juce::String(i + 1) + juce::String::fromUTF8(" — ") + inputChannelNames[i], i + 1);
        }
    }

    const int desiredId = std::clamp(selectedInputChannel + 1, 1, std::max(1, guitarInputBox.getNumItems()));
    if (guitarInputBox.getSelectedId() != desiredId)
        guitarInputBox.setSelectedId(desiredId, juce::dontSendNotification);

    if (!guitarNameEditor.hasKeyboardFocus(true) && guitarNameEditor.getText() != settings.defaultGuitarName)
        guitarNameEditor.setText(settings.defaultGuitarName, juce::dontSendNotification);

    if (autoRestoreToggle.getToggleState() != settings.autoLoadLastSceneOnStartup)
        autoRestoreToggle.setToggleState(settings.autoLoadLastSceneOnStartup, juce::dontSendNotification);

    if (lowPowerModeToggle.getToggleState() != settings.lowPowerVisualMode)
        lowPowerModeToggle.setToggleState(settings.lowPowerVisualMode, juce::dontSendNotification);

    if (compactModeToggle.getToggleState() != settings.compactMode)
        compactModeToggle.setToggleState(settings.compactMode, juce::dontSendNotification);

    const int desiredChannelId = settings.updateChannel == "beta" ? 2 : (settings.updateChannel == "development" ? 3 : 1);
    if (channelBox.getSelectedId() != desiredChannelId)
        channelBox.setSelectedId(desiredChannelId, juce::dontSendNotification);

    if (checkOnStartupToggle.getToggleState() != settings.checkUpdatesOnStartup)
        checkOnStartupToggle.setToggleState(settings.checkUpdatesOnStartup, juce::dontSendNotification);

    if (aiStorageEditor.getText() != settings.customAiStorageDir)
    {
        aiStorageEditor.setText(settings.customAiStorageDir, juce::dontSendNotification);
        localModelManager.setCustomAiRootDir(
            settings.customAiStorageDir.isNotEmpty() ? juce::File(settings.customAiStorageDir) : juce::File());
    }
    const int desiredDevId = std::clamp(settings.aiDevicePreference + 1, 1, 3);
    if (aiDeviceBox.getSelectedId() != desiredDevId)
        aiDeviceBox.setSelectedId(desiredDevId, juce::dontSendNotification);
    if (aiThreadsBox.getSelectedId() != settings.aiMaxCpuThreads)
        aiThreadsBox.setSelectedId(settings.aiMaxCpuThreads, juce::dontSendNotification);

    if (installOnExitToggle.getToggleState() != settings.installUpdatesOnExit)
        installOnExitToggle.setToggleState(settings.installUpdatesOnExit, juce::dontSendNotification);

    if (!manifestUrlEditor.hasKeyboardFocus(true) && manifestUrlEditor.getText() != settings.customUpdateManifestUrl)
        manifestUrlEditor.setText(settings.customUpdateManifestUrl, juce::dontSendNotification);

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
         << "Carpeta de actualizaciones: " << appPaths.getUpdatesDir().getFullPathName() << "\n"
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

void SettingsComponent::layoutGeneralTab()
{
    auto b = generalTab.getLocalBounds().reduced(14);

    inputSectionLabel.setBounds(b.removeFromTop(22));
    b.removeFromTop(4);
    inputHintLabel.setBounds(b.removeFromTop(36));
    b.removeFromTop(8);

    auto inputRow = b.removeFromTop(28);
    guitarInputLabel.setBounds(inputRow.removeFromLeft(165));
    guitarInputBox.setBounds(inputRow.removeFromLeft(290));
    inputRow.removeFromLeft(12);
    openAudioSettingsButton.setBounds(inputRow.removeFromLeft(230));

    b.removeFromTop(14);
    profileSectionLabel.setBounds(b.removeFromTop(22));
    b.removeFromTop(6);

    auto profileRow = b.removeFromTop(28);
    guitarNameLabel.setBounds(profileRow.removeFromLeft(120));
    guitarNameEditor.setBounds(profileRow.removeFromLeft(280));
    profileRow.removeFromLeft(10);
    saveGuitarNameButton.setBounds(profileRow.removeFromLeft(130));

    b.removeFromTop(6);
    autoRestoreToggle.setBounds(b.removeFromTop(24));

    b.removeFromTop(14);
    diagnosticsSectionLabel.setBounds(b.removeFromTop(22));
    b.removeFromTop(6);

    auto copyRow = b.removeFromBottom(28);
    copyDiagnosticsButton.setBounds(copyRow.removeFromLeft(165));
    copyRow.removeFromLeft(12);
    copyFeedbackLabel.setBounds(copyRow);

    b.removeFromBottom(6);
    diagnosticsBox.setBounds(b);
}

void SettingsComponent::layoutUpdatesTab()
{
    auto b = updatesTab.getLocalBounds().reduced(14);

    visualSectionLabel.setBounds(b.removeFromTop(22));
    b.removeFromTop(4);
    auto visualRow = b.removeFromTop(24);
    lowPowerModeToggle.setBounds(visualRow.removeFromLeft(360));
    visualRow.removeFromLeft(12);
    compactModeToggle.setBounds(visualRow);
    b.removeFromTop(4);
    shortcutsHintLabel.setBounds(b.removeFromTop(20));

    b.removeFromTop(10);
    updatesSectionLabel.setBounds(b.removeFromTop(22));
    b.removeFromTop(4);

    auto verRow = b.removeFromTop(22);
    installedVersionLabel.setBounds(verRow.removeFromLeft(210));
    latestVersionLabel.setBounds(verRow.removeFromLeft(330));
    lastCheckLabel.setBounds(verRow);

    b.removeFromTop(6);
    auto chRow = b.removeFromTop(26);
    channelLabel.setBounds(chRow.removeFromLeft(55));
    channelBox.setBounds(chRow.removeFromLeft(180));
    chRow.removeFromLeft(12);
    checkOnStartupToggle.setBounds(chRow.removeFromLeft(175));
    chRow.removeFromLeft(10);
    installOnExitToggle.setBounds(chRow);

    b.removeFromTop(6);
    auto urlRow = b.removeFromTop(26);
    manifestUrlLabel.setBounds(urlRow.removeFromLeft(155));
    saveManifestUrlButton.setBounds(urlRow.removeFromRight(105));
    urlRow.removeFromRight(8);
    manifestUrlEditor.setBounds(urlRow);

    b.removeFromTop(6);
    auto tokRow = b.removeFromTop(26);
    tokenLabel.setBounds(tokRow.removeFromLeft(205));
    clearTokenButton.setBounds(tokRow.removeFromRight(110));
    tokRow.removeFromRight(6);
    saveTokenButton.setBounds(tokRow.removeFromRight(105));
    tokRow.removeFromRight(8);
    tokenInputEditor.setBounds(tokRow);

    b.removeFromTop(4);
    tokenStatusLabel.setBounds(b.removeFromTop(18));

    b.removeFromTop(8);
    auto btnRow = b.removeFromTop(28);
    checkUpdatesButton.setBounds(btnRow.removeFromLeft(165));
    btnRow.removeFromLeft(8);
    verifyLocalButton.setBounds(btnRow.removeFromLeft(175));
    btnRow.removeFromLeft(8);
    downloadButton.setBounds(btnRow.removeFromLeft(105));
    btnRow.removeFromLeft(8);
    cancelButton.setBounds(btnRow.removeFromLeft(90));
    btnRow.removeFromLeft(8);
    installRestartButton.setBounds(btnRow.removeFromLeft(155));

    b.removeFromTop(8);
    auto rbRow = b.removeFromTop(26);
    rollbackLabel.setBounds(rbRow.removeFromLeft(210));
    rollbackBox.setBounds(rbRow.removeFromLeft(240));
    rbRow.removeFromLeft(8);
    rollbackButton.setBounds(rbRow.removeFromLeft(150));

    b.removeFromTop(8);
    progressStatusLabel.setBounds(b.removeFromTop(20));
    verificationStatusLabel.setBounds(b.removeFromTop(20));
    errorStatusLabel.setBounds(b.removeFromTop(20));
    b.removeFromTop(4);
    releaseNotesBox.setBounds(b);
}

void SettingsComponent::emitAiSettings()
{
    if (onAiSettingsChanged != nullptr)
    {
        const int devPref = std::clamp(aiDeviceBox.getSelectedId() - 1, 0, 2);
        const int threads = std::clamp(aiThreadsBox.getSelectedId() > 0 ? aiThreadsBox.getSelectedId() : 4, 1, 16);
        onAiSettingsChanged(aiStorageEditor.getText().trim(), devPref, threads);
    }
}

void SettingsComponent::refreshAiStatusAndModels()
{
    localModelManager.refreshCatalog();
    const auto health = localModelManager.checkCurrentStorageHealth();
    if (health.driveAvailable && health.writable)
    {
        aiStorageHealthLabel.setText(
            "Almacenamiento OK: " + health.rootDir.getFullPathName() + " ("
            + juce::String(static_cast<double>(health.freeBytes) / (1024.0 * 1024.0 * 1024.0), 1) + " GB libres)",
            juce::dontSendNotification);
    }
    else
    {
        aiStorageHealthLabel.setText("AVISO: " + health.errorMessage, juce::dontSendNotification);
    }

    const int prevSel = aiModelSelectBox.getSelectedItemIndex();
    aiModelSelectBox.clear(juce::dontSendNotification);
    const auto& cat = localModelManager.getCatalog();
    for (size_t i = 0; i < cat.size(); ++i)
        aiModelSelectBox.addItem(cat[i].displayName + " (~" + juce::String(cat[i].approxSizeMb) + " MB)", static_cast<int>(i) + 1);
    if (!cat.empty())
        aiModelSelectBox.setSelectedItemIndex(std::clamp(prevSel, 0, static_cast<int>(cat.size()) - 1), juce::dontSendNotification);

    const auto probe = ai::LocalComputeService::probeHostHardwareBasic(localModelManager.getVenvDir());
    juce::String txt = probe.summaryText;
    txt += "\n\n--- CATALOGO DE MODELOS LOCALES (OPT-IN) ---\n";
    for (const auto& m : cat)
    {
        txt += "- " + m.id + " (" + m.license + ", ~" + juce::String(m.approxSizeMb) + " MB): " + m.statusMessage + "\n";
    }
    txt += "\nPara instalar el entorno aislado PyTorch CUDA cu128 (RTX 5070 sm_120) con consentimiento:\n";
    txt += "  powershell -ExecutionPolicy Bypass -File .\\scripts\\setup-local-ai.ps1 -AiRootDir \""
         + localModelManager.getAiRootDir().getFullPathName() + "\" -AcceptDownload\n";
    aiDiagnosticsBox.setText(txt, juce::dontSendNotification);
}

void SettingsComponent::layoutAiTab()
{
    auto b = aiTab.getLocalBounds().reduced(14, 12);
    aiSectionLabel.setBounds(b.removeFromTop(20));
    b.removeFromTop(8);
    aiStorageLabel.setBounds(b.removeFromTop(18));
    b.removeFromTop(4);
    auto stRow = b.removeFromTop(26);
    aiResetStorageButton.setBounds(stRow.removeFromRight(96));
    stRow.removeFromRight(6);
    aiBrowseStorageButton.setBounds(stRow.removeFromRight(120));
    stRow.removeFromRight(6);
    aiStorageEditor.setBounds(stRow);
    b.removeFromTop(4);
    aiStorageHealthLabel.setBounds(b.removeFromTop(20));
    b.removeFromTop(10);

    auto devRow = b.removeFromTop(26);
    aiDeviceLabel.setBounds(devRow.removeFromLeft(136));
    aiDeviceBox.setBounds(devRow.removeFromLeft(230));
    devRow.removeFromLeft(14);
    aiThreadsLabel.setBounds(devRow.removeFromLeft(70));
    aiThreadsBox.setBounds(devRow.removeFromLeft(96));
    devRow.removeFromLeft(14);
    aiProbeButton.setBounds(devRow.removeFromLeft(180));
    b.removeFromTop(10);

    auto modRow = b.removeFromTop(26);
    aiModelSelectBox.setBounds(modRow.removeFromLeft(340));
    modRow.removeFromLeft(8);
    aiImportModelButton.setBounds(modRow.removeFromLeft(160));
    modRow.removeFromLeft(8);
    aiClearCacheButton.setBounds(modRow.removeFromLeft(130));
    b.removeFromTop(10);

    aiDiagnosticsBox.setBounds(b);
}

void SettingsComponent::resized()
{
    subTabs.setBounds(getLocalBounds());
    layoutGeneralTab();
    layoutUpdatesTab();
    layoutAiTab();
}
} // namespace omnitube::ui
