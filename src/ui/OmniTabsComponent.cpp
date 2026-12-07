#include "ui/OmniTabsComponent.h"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <sstream>

namespace omnitube::ui
{
namespace
{
juce::String guessMimeType(const juce::String& path)
{
    const auto lower = path.toLowerCase();
    if (lower.endsWith(".html")) return "text/html; charset=utf-8";
    if (lower.endsWith(".css"))  return "text/css; charset=utf-8";
    if (lower.endsWith(".js") || lower.endsWith(".mjs")) return "application/javascript; charset=utf-8";
    if (lower.endsWith(".json")) return "application/json; charset=utf-8";
    if (lower.endsWith(".woff2")) return "font/woff2";
    if (lower.endsWith(".woff"))  return "font/woff";
    if (lower.endsWith(".otf"))   return "font/otf";
    if (lower.endsWith(".svg"))   return "image/svg+xml";
    if (lower.endsWith(".sf2") || lower.endsWith(".sf3")) return "application/octet-stream";
    if (lower.endsWith(".musicxml") || lower.endsWith(".xml")) return "application/xml; charset=utf-8";
    return "application/octet-stream";
}

juce::String formatTimeMs(double ms)
{
    const int totalSec = std::max(0, static_cast<int>(std::floor(ms / 1000.0)));
    const int mins = totalSec / 60;
    const int secs = totalSec % 60;
    std::ostringstream oss;
    oss << std::setw(2) << std::setfill('0') << mins << ":"
        << std::setw(2) << std::setfill('0') << secs;
    return juce::String(oss.str());
}

juce::String jsQuoted(const juce::String& raw)
{
    return juce::JSON::toString(juce::var(raw));
}
} // namespace

OmniTabsComponent::OmniTabsComponent(const AppPaths& paths,
                                     AudioEngine& engine,
                                     SceneManager& scenes)
    : appPaths(paths),
      audioEngine(engine),
      sceneManager(scenes),
      library(paths)
{
    library.load();

    // Top bar
    searchBox.setTextToShowWhenEmpty(juce::String::fromUTF8("Buscar canción en biblioteca o artista..."), ds::color::kTextMuted);
    searchBox.onTextChange = [this] { refreshLibraryView(); };
    addAndMakeVisible(searchBox);

    importTabButton.setButtonText("+ Importar Tab");
    importTabButton.setTooltip(juce::String::fromUTF8("Importar archivo .gp, .gpx, .gp5, .gp4, .gp3, .musicxml, .xml o .mxl (original intacto)"));
    importTabButton.onClick = [this] { importScoreViaChooser(); };
    addAndMakeVisible(importTabButton);

    loadDemoButton.setButtonText("Cargar Demo");
    loadDemoButton.setTooltip(juce::String::fromUTF8("Cargar riff original multi-pista incluido (Lead Guitar + Bass)"));
    loadDemoButton.onClick = [this] { loadDemoFixture(); };
    addAndMakeVisible(loadDemoButton);

    trackBox.setTextWhenNothingSelected(juce::String::fromUTF8("Pista: —"));
    trackBox.onChange = [this]
    {
        const int idx = trackBox.getSelectedItemIndex();
        if (idx >= 0)
        {
            evalJs("window.OmniTabsBridge && window.OmniTabsBridge.setTrack(" + juce::String(idx) + ");");
            if (currentSong.has_value())
            {
                currentSong->preferredTrackIndex = idx;
                library.upsertEntry(*currentSong);
            }
        }
    };
    addAndMakeVisible(trackBox);

    layoutToggleButton.setButtonText(juce::String::fromUTF8("Página"));
    layoutToggleButton.setTooltip(juce::String::fromUTF8("Alternar vista Página / Horizontal"));
    layoutToggleButton.onClick = [this]
    {
        isHorizontalLayout = !isHorizontalLayout;
        layoutToggleButton.setButtonText(isHorizontalLayout ? "Horizontal" : juce::String::fromUTF8("Página"));
        evalJs("window.OmniTabsBridge && window.OmniTabsBridge.setLayout("
               + jsQuoted(isHorizontalLayout ? "horizontal" : "page") + ");");
    };
    addAndMakeVisible(layoutToggleButton);

    themeToggleButton.setButtonText("Oscuro");
    themeToggleButton.setTooltip(juce::String::fromUTF8("Alternar lienzo de partitura Oscuro / Claro"));
    themeToggleButton.onClick = [this]
    {
        isDarkScoreTheme = !isDarkScoreTheme;
        themeToggleButton.setButtonText(isDarkScoreTheme ? "Oscuro" : "Claro");
        evalJs("window.OmniTabsBridge && window.OmniTabsBridge.setTheme("
               + jsQuoted(isDarkScoreTheme ? "dark" : "light") + ");");
    };
    addAndMakeVisible(themeToggleButton);

    zoomOutButton.setButtonText("-");
    zoomOutButton.onClick = [this]
    {
        currentZoom = std::clamp(currentZoom - 0.1, 0.6, 1.6);
        zoomLabel.setText(juce::String(static_cast<int>(std::round(currentZoom * 100.0))) + "%", juce::dontSendNotification);
        evalJs("window.OmniTabsBridge && window.OmniTabsBridge.setZoom(" + juce::String(currentZoom, 2) + ");");
    };
    addAndMakeVisible(zoomOutButton);

    zoomLabel.setText("100%", juce::dontSendNotification);
    zoomLabel.setFont(ds::monoFont(11.0f, true));
    zoomLabel.setJustificationType(juce::Justification::centred);
    addAndMakeVisible(zoomLabel);

    zoomInButton.setButtonText("+");
    zoomInButton.onClick = [this]
    {
        currentZoom = std::clamp(currentZoom + 0.1, 0.6, 1.6);
        zoomLabel.setText(juce::String(static_cast<int>(std::round(currentZoom * 100.0))) + "%", juce::dontSendNotification);
        evalJs("window.OmniTabsBridge && window.OmniTabsBridge.setZoom(" + juce::String(currentZoom, 2) + ");");
    };
    addAndMakeVisible(zoomInButton);

    toggleSyncPanelButton.setButtonText("Sync / Fuente");
    toggleSyncPanelButton.onClick = [this]
    {
        showRightPanel = !showRightPanel;
        resized();
    };
    addAndMakeVisible(toggleSyncPanelButton);

    // Left sidebar
    libraryHeaderLabel.setText("BIBLIOTECA OMNITABS", juce::dontSendNotification);
    libraryHeaderLabel.setFont(ds::monoFont(11.0f, true));
    libraryHeaderLabel.setColour(juce::Label::textColourId, ds::color::kAccentCopper);
    addAndMakeVisible(libraryHeaderLabel);

    favoritesOnlyToggle.setButtonText("Solo favoritas");
    favoritesOnlyToggle.onClick = [this] { refreshLibraryView(); };
    addAndMakeVisible(favoritesOnlyToggle);

    libraryListBox.setModel(this);
    libraryListBox.setRowHeight(42);
    libraryListBox.setColour(juce::ListBox::backgroundColourId, ds::color::kBgPanel);
    libraryListBox.setColour(juce::ListBox::outlineColourId, ds::color::kBorderSubtle);
    libraryListBox.setOutlineThickness(1);
    addAndMakeVisible(libraryListBox);

    favSongButton.setButtonText("Favorita");
    favSongButton.onClick = [this]
    {
        const int row = libraryListBox.getSelectedRow();
        if (row >= 0 && row < static_cast<int>(filteredEntries.size()))
        {
            library.toggleFavorite(filteredEntries[static_cast<size_t>(row)].id);
            refreshLibraryView();
        }
    };
    addAndMakeVisible(favSongButton);

    removeSongButton.setButtonText("Quitar");
    removeSongButton.setTooltip(juce::String::fromUTF8("Elimina la copia interna de OmniTabs; el archivo original del usuario nunca se borra."));
    removeSongButton.onClick = [this]
    {
        const int row = libraryListBox.getSelectedRow();
        if (row >= 0 && row < static_cast<int>(filteredEntries.size()))
        {
            const auto id = filteredEntries[static_cast<size_t>(row)].id;
            library.removeEntry(id, true);
            if (currentSong.has_value() && currentSong->id == id)
                currentSong.reset();
            refreshLibraryView();
            updateStatus(juce::String::fromUTF8("Canción eliminada de la biblioteca (original preservado)."));
        }
    };
    addAndMakeVisible(removeSongButton);

    externalLinksHeader.setText("BUSCAR EN WEB (SIN SCRAPING)", juce::dontSendNotification);
    externalLinksHeader.setFont(ds::monoFont(10.0f, true));
    externalLinksHeader.setColour(juce::Label::textColourId, ds::color::kTextMuted);
    addAndMakeVisible(externalLinksHeader);

    auto openExternal = [this](size_t linkIdx)
    {
        const auto links = omnitabs::TabSearchProviders::buildAuthorizedExternalLinks(searchBox.getText());
        if (linkIdx < links.size())
            juce::URL(links[linkIdx].url).launchInDefaultBrowser();
    };

    songsterrLinkButton.setButtonText("Songsterr");
    songsterrLinkButton.onClick = [openExternal] { openExternal(0); };
    addAndMakeVisible(songsterrLinkButton);

    ugLinkButton.setButtonText("Ultimate Guitar");
    ugLinkButton.onClick = [openExternal] { openExternal(1); };
    addAndMakeVisible(ugLinkButton);

    youtubeSearchLinkButton.setButtonText("YouTube");
    youtubeSearchLinkButton.onClick = [openExternal] { openExternal(2); };
    addAndMakeVisible(youtubeSearchLinkButton);

    // Right Source & Sync panel
    sourceHeaderLabel.setText("FUENTE DE REPRODUCCION", juce::dontSendNotification);
    sourceHeaderLabel.setFont(ds::monoFont(11.0f, true));
    sourceHeaderLabel.setColour(juce::Label::textColourId, ds::color::kAccentCopper);
    addAndMakeVisible(sourceHeaderLabel);

    clockModeBox.addItem("Sintetizador alphaTab (Offline)", 1);
    clockModeBox.addItem("Audio Local (Post-VST3 + AmpliTube)", 2);
    clockModeBox.addItem("YouTube IFrame Oficial (Visible)", 3);
    clockModeBox.setSelectedId(1, juce::dontSendNotification);
    clockModeBox.onChange = [this]
    {
        const int id = clockModeBox.getSelectedId();
        if (id == 1) setClockMode(omnitabs::SyncClockMode::alphaTabSynth);
        else if (id == 2) setClockMode(omnitabs::SyncClockMode::localAudioNative);
        else if (id == 3) setClockMode(omnitabs::SyncClockMode::youtubeIframe);
    };
    addAndMakeVisible(clockModeBox);

    loadLocalAudioButton.setButtonText("Cargar Audio Local...");
    loadLocalAudioButton.onClick = [this] { selectLocalAudioViaChooser(); };
    addAndMakeVisible(loadLocalAudioButton);

    alignAudioButton.setButtonText("Alinear (DTW)");
    alignAudioButton.setTooltip(juce::String::fromUTF8("Propone SyncPoints heurísticos fuera del hilo RT para revisión manual."));
    alignAudioButton.onClick = [this] { runAssistedLocalAlignment(); };
    addAndMakeVisible(alignAudioButton);

    youtubeUrlBox.setTextToShowWhenEmpty("URL o ID de YouTube (11 chars)...", ds::color::kTextMuted);
    addAndMakeVisible(youtubeUrlBox);

    loadYouTubeButton.setButtonText("Cargar YouTube");
    loadYouTubeButton.onClick = [this] { applyYouTubeUrlOrId(); };
    addAndMakeVisible(loadYouTubeButton);

    syncHeaderLabel.setText("EDITOR SYNC MAP", juce::dontSendNotification);
    syncHeaderLabel.setFont(ds::monoFont(11.0f, true));
    syncHeaderLabel.setColour(juce::Label::textColourId, ds::color::kAccentCopper);
    addAndMakeVisible(syncHeaderLabel);

    addSyncPointButton.setButtonText("+ Anclar compas");
    addSyncPointButton.onClick = [this] { addSyncPointAtCurrentPosition(); };
    addAndMakeVisible(addSyncPointButton);

    undoSyncButton.setButtonText("Undo");
    undoSyncButton.onClick = [this]
    {
        if (activeSyncMap.undo())
        {
            pushSyncMapToWeb();
            refreshSyncPointsLabel();
        }
    };
    addAndMakeVisible(undoSyncButton);

    redoSyncButton.setButtonText("Redo");
    redoSyncButton.onClick = [this]
    {
        if (activeSyncMap.redo())
        {
            pushSyncMapToWeb();
            refreshSyncPointsLabel();
        }
    };
    addAndMakeVisible(redoSyncButton);

    saveSyncButton.setButtonText("Guardar Sync");
    saveSyncButton.onClick = [this]
    {
        if (!currentSong.has_value())
        {
            updateStatus(juce::String::fromUTF8("Carga primero una canción para guardar su SyncMap."));
            return;
        }
        activeSyncMap.songId = currentSong->id;
        if (library.saveSyncMap(activeSyncMap))
            updateStatus(juce::String::fromUTF8("SyncMap guardado correctamente."));
        else
            updateStatus(juce::String::fromUTF8("Error guardando SyncMap (revisa que los tiempos sean crecientes)."));
    };
    addAndMakeVisible(saveSyncButton);

    leadInLabel.setText("Lead-in (ms):", juce::dontSendNotification);
    leadInLabel.setFont(ds::uiFont(11.5f));
    addAndMakeVisible(leadInLabel);

    leadInSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    leadInSlider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 58, 20);
    leadInSlider.setRange(-5000.0, 15000.0, 10.0);
    leadInSlider.setValue(0.0, juce::dontSendNotification);
    leadInSlider.onValueChange = [this]
    {
        activeSyncMap.setLeadInOffsetMs(leadInSlider.getValue());
        pushSyncMapToWeb();
    };
    addAndMakeVisible(leadInSlider);

    syncPointsPreview.setMultiLine(true);
    syncPointsPreview.setReadOnly(true);
    syncPointsPreview.setFont(ds::monoFont(11.0f));
    syncPointsPreview.setColour(juce::TextEditor::backgroundColourId, ds::color::kBgPanel);
    addAndMakeVisible(syncPointsPreview);

    rigAssocHeaderLabel.setText("ESCENA AMPLI / RIG", juce::dontSendNotification);
    rigAssocHeaderLabel.setFont(ds::monoFont(11.0f, true));
    rigAssocHeaderLabel.setColour(juce::Label::textColourId, ds::color::kAccentCopper);
    addAndMakeVisible(rigAssocHeaderLabel);

    linkedSceneBox.setTextWhenNothingSelected("Sin escena asociada");
    linkedSceneBox.onChange = [this]
    {
        if (!currentSong.has_value()) return;
        const int idx = linkedSceneBox.getSelectedItemIndex();
        if (idx <= 0)
            currentSong->linkedSceneId.clear();
        else if (idx - 1 < static_cast<int>(cachedScenes.size()))
            currentSong->linkedSceneId = cachedScenes[static_cast<size_t>(idx - 1)].sceneId;
        library.upsertEntry(*currentSong);
    };
    addAndMakeVisible(linkedSceneBox);

    loadLinkedSceneButton.setButtonText("Cargar Escena");
    loadLinkedSceneButton.onClick = [this]
    {
        if (currentSong.has_value() && currentSong->linkedSceneId.isNotEmpty() && onLoadSceneRequested)
            onLoadSceneRequested(currentSong->linkedSceneId);
    };
    addAndMakeVisible(loadLinkedSceneButton);

    // Bottom transport bar
    playPauseButton.setButtonText("Play");
    playPauseButton.onClick = [this] { togglePlayPause(); };
    addAndMakeVisible(playPauseButton);

    stopButton.setButtonText("Stop");
    stopButton.onClick = [this] { stopPlayback(); };
    addAndMakeVisible(stopButton);

    speedLabel.setText("Vel:", juce::dontSendNotification);
    speedLabel.setFont(ds::monoFont(11.0f, true));
    addAndMakeVisible(speedLabel);

    speedSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    speedSlider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 48, 22);
    speedSlider.setRange(0.5, 1.5, 0.05);
    speedSlider.setValue(1.0, juce::dontSendNotification);
    speedSlider.onValueChange = [this] { applySpeedToEngine(speedSlider.getValue()); };
    addAndMakeVisible(speedSlider);

    loopToggle.setButtonText("Bucle A-B");
    loopToggle.onClick = [this] { applyLoopToEngine(); };
    addAndMakeVisible(loopToggle);

    loopALabel.setText("A:", juce::dontSendNotification);
    loopALabel.setFont(ds::monoFont(11.0f));
    addAndMakeVisible(loopALabel);
    loopAEditor.setText("1", juce::dontSendNotification);
    loopAEditor.setInputRestrictions(4, "0123456789");
    loopAEditor.onFocusLost = [this] { applyLoopToEngine(); };
    addAndMakeVisible(loopAEditor);

    loopBLabel.setText("B:", juce::dontSendNotification);
    loopBLabel.setFont(ds::monoFont(11.0f));
    addAndMakeVisible(loopBLabel);
    loopBEditor.setText("4", juce::dontSendNotification);
    loopBEditor.setInputRestrictions(4, "0123456789");
    loopBEditor.onFocusLost = [this] { applyLoopToEngine(); };
    addAndMakeVisible(loopBEditor);

    speedTrainerToggle.setButtonText("Speed Trainer");
    speedTrainerToggle.setTooltip(juce::String::fromUTF8("Incrementa +5% la velocidad cada 2 bucles completos."));
    speedTrainerToggle.onClick = [this]
    {
        omnitabs::SpeedTrainerSettings st;
        st.enabled = speedTrainerToggle.getToggleState();
        st.startSpeed = speedSlider.getValue();
        st.targetSpeed = 1.0;
        st.stepPercent = 0.05;
        st.loopsPerStep = 2;
        transport.setSpeedTrainer(st);
    };
    addAndMakeVisible(speedTrainerToggle);

    timeReadoutLabel.setText("00:00 | Compas 1", juce::dontSendNotification);
    timeReadoutLabel.setFont(ds::monoFont(12.0f, true));
    timeReadoutLabel.setColour(juce::Label::textColourId, ds::color::kTextPrimary);
    addAndMakeVisible(timeReadoutLabel);

    statusLabel.setText(juce::String::fromUTF8("OmniTabs listo. Importa una tablatura (.gp/.gpx/.gp5/.musicxml) o carga el riff Demo."), juce::dontSendNotification);
    statusLabel.setFont(ds::uiFont(11.5f));
    statusLabel.setColour(juce::Label::textColourId, ds::color::kTextMuted);
    addAndMakeVisible(statusLabel);

    refreshLibraryView();
    refreshSceneAssociations();
    refreshSyncPointsLabel();
}

OmniTabsComponent::~OmniTabsComponent()
{
    stopTimer();
    cancelAlignmentIfRunning();
    if (transport.getSnapshot().mode == omnitabs::SyncClockMode::localAudioNative)
        audioEngine.getBackingTrackPlayer().setPlaying(false);
}

void OmniTabsComponent::onModuleActivated(bool headlessCaptureMode)
{
    moduleActive = true;
    refreshSceneAssociations();
    if (!headlessCaptureMode)
        ensureWebViewCreated();
    startTimerHz(20);
}

void OmniTabsComponent::onModuleDeactivated()
{
    moduleActive = false;
    stopTimer();
}

juce::File OmniTabsComponent::locateOmniTabsAssetsDir() const
{
    const auto exeDir = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory();
    const juce::File candidates[] {
        exeDir.getChildFile("omnitabs_assets"),
        exeDir.getParentDirectory().getChildFile("omnitabs_assets"),
        juce::File::getCurrentWorkingDirectory().getChildFile("assets").getChildFile("omnitabs")
    };
    for (const auto& c : candidates)
    {
        if (c.getChildFile("index.html").existsAsFile())
            return c;
    }
    return exeDir.getChildFile("omnitabs_assets");
}

void OmniTabsComponent::ensureWebViewCreated()
{
    if (webViewInitialized)
        return;
    webViewInitialized = true;

    const auto profileDir = appPaths.getOmniTabsDir().getChildFile("webview2_profile");
    (void) profileDir.createDirectory();

    auto options = juce::WebBrowserComponent::Options{}
        .withBackend(juce::WebBrowserComponent::Options::Backend::webview2)
        .withWinWebView2Options(
            juce::WebBrowserComponent::Options::WinWebView2{}
                .withUserDataFolder(profileDir)
                .withBackgroundColour(ds::color::kBgMain)
                .withStatusBarDisabled())
        .withNativeIntegrationEnabled()
        .withResourceProvider(
            [this](const juce::String& path) { return handleWebResourceRequest(path); })
        .withEventListener(
            "omnitabsEvent",
            [this](const juce::var& payload) { handleWebEvent(payload); });

    webView = std::make_unique<juce::WebBrowserComponent>(options);
    addAndMakeVisible(*webView);
    webView->goToURL(juce::WebBrowserComponent::getResourceProviderRoot());
    resized();
}

std::optional<juce::WebBrowserComponent::Resource> OmniTabsComponent::handleWebResourceRequest(const juce::String& urlPath)
{
    auto cleanPath = urlPath.trim();
    if (cleanPath.startsWithChar('/'))
        cleanPath = cleanPath.substring(1);
    const int qIdx = cleanPath.indexOfChar('?');
    if (qIdx >= 0)
        cleanPath = cleanPath.substring(0, qIdx);
    if (cleanPath.isEmpty())
        cleanPath = "index.html";

    // Strict path traversal guard
    if (cleanPath.contains("..") || cleanPath.contains(":") || cleanPath.startsWithChar('\\'))
        return std::nullopt;

    // Serve the active score directly as raw binary (zero Base64 overhead or atob encoding issues)
    if (cleanPath == "__active_score")
    {
        std::vector<std::byte> copy;
        {
            std::lock_guard<std::mutex> lock(activeScoreMutex);
            copy = activeScoreBytes;
        }
        if (copy.empty())
            return std::nullopt;
        return juce::WebBrowserComponent::Resource { std::move(copy), "application/octet-stream" };
    }

    const auto rootDir = locateOmniTabsAssetsDir();
    const auto targetFile = rootDir.getChildFile(cleanPath);
    if (!targetFile.existsAsFile())
        return std::nullopt;

    juce::MemoryBlock mb;
    if (!targetFile.loadFileAsData(mb))
        return std::nullopt;

    std::vector<std::byte> bytes(mb.getSize());
    if (mb.getSize() > 0)
        std::memcpy(bytes.data(), mb.getData(), mb.getSize());

    return juce::WebBrowserComponent::Resource { std::move(bytes), guessMimeType(cleanPath).toStdString() };
}

void OmniTabsComponent::handleWebEvent(const juce::var& payload)
{
    auto* obj = payload.getDynamicObject();
    if (obj == nullptr)
        return;

    const auto type = obj->getProperty("type").toString();
    if (type == "ready")
    {
        webPageReady = true;
        if (pendingScoreLoad)
        {
            pendingScoreLoad = false;
            evalJs("window.OmniTabsBridge && window.OmniTabsBridge.loadScoreUrl('./__active_score?v="
                   + juce::String(activeScoreNonce) + "');");
        }
        else if (!currentSong.has_value())
        {
            loadDemoFixture();
        }
    }
    else if (type == "scoreLoaded")
    {
        trackBox.clear(juce::dontSendNotification);
        if (auto* tracks = obj->getProperty("tracks").getArray())
        {
            int id = 1;
            for (const auto& t : *tracks)
            {
                if (auto* to = t.getDynamicObject())
                    trackBox.addItem(to->getProperty("name").toString(), id++);
            }
        }
        if (trackBox.getNumItems() > 0)
        {
            const int pref = currentSong.has_value()
                ? std::clamp(currentSong->preferredTrackIndex, 0, trackBox.getNumItems() - 1) : 0;
            trackBox.setSelectedItemIndex(pref, juce::dontSendNotification);
        }
        const int bars = static_cast<int>(obj->getProperty("barCount"));
        const double tempo = static_cast<double>(obj->getProperty("tempo"));
        if (tempo >= 20.0 && tempo <= 400.0)
            activeSyncMap.defaultTempoBpm = tempo;
        if (bars > 0)
            loopBEditor.setText(juce::String(std::min(4, bars)), juce::dontSendNotification);
        pushSyncMapToWeb();
        updateStatus(juce::String::fromUTF8("Partitura cargada: ")
                     + obj->getProperty("title").toString()
                     + " (" + juce::String(bars) + " compases, " + juce::String(static_cast<int>(std::round(tempo))) + " BPM)");
    }
    else if (type == "positionChanged")
    {
        lastWebMediaTimeMs = static_cast<double>(obj->getProperty("currentTimeMs"));
        double seekBack = -1.0;
        transport.onClockTimeUpdate(transport.getSessionGeneration(), lastWebMediaTimeMs, activeSyncMap, seekBack);
        const auto snap = transport.getSnapshot();
        timeReadoutLabel.setText(formatTimeMs(snap.mediaTimeMs) + " | Compas " + juce::String(snap.currentBarIndex + 1),
                                 juce::dontSendNotification);
    }
    else if (type == "stateChanged")
    {
        const bool playing = static_cast<bool>(obj->getProperty("playing"));
        transport.setState(playing ? omnitabs::TransportState::playing : omnitabs::TransportState::paused);
        playPauseButton.setButtonText(playing ? "Pausa" : "Play");
    }
    else if (type == "beatClicked")
    {
        lastClickedBarIndex = std::max(0, static_cast<int>(obj->getProperty("barIndex")));
        lastClickedBarPosition = std::clamp(static_cast<double>(obj->getProperty("barPosition")), 0.0, 0.999);
        const auto mode = transport.getSnapshot().mode;
        if (mode == omnitabs::SyncClockMode::localAudioNative)
        {
            const double targetMs = transport.computeSeekMediaMsForBar(
                static_cast<double>(lastClickedBarIndex) + lastClickedBarPosition, activeSyncMap);
            audioEngine.getBackingTrackPlayer().seekSeconds(targetMs / 1000.0);
        }
        else if (mode == omnitabs::SyncClockMode::youtubeIframe)
        {
            const double targetMs = transport.computeSeekMediaMsForBar(
                static_cast<double>(lastClickedBarIndex) + lastClickedBarPosition, activeSyncMap);
            evalJs("window.OmniTabsBridge && window.OmniTabsBridge.seekMs(" + juce::String(targetMs, 1) + ");");
        }
    }
    else if (type == "youtubeState")
    {
        const auto st = obj->getProperty("state").toString();
        if (st == "playing")
        {
            transport.setState(omnitabs::TransportState::playing);
            playPauseButton.setButtonText("Pausa");
        }
        else if (st == "paused" || st == "ended")
        {
            transport.setState(omnitabs::TransportState::paused);
            playPauseButton.setButtonText("Play");
        }
        else if (st == "buffering")
        {
            transport.setState(omnitabs::TransportState::buffering);
        }
        else if (st == "error")
        {
            transport.setState(omnitabs::TransportState::error);
            updateStatus(juce::String::fromUTF8("Error de YouTube IFrame (verifica red o si el vídeo permite inserción)."));
        }
    }
    else if (type == "youtubePosition")
    {
        lastWebMediaTimeMs = static_cast<double>(obj->getProperty("currentTimeMs"));
        double seekBack = -1.0;
        if (transport.onClockTimeUpdate(transport.getSessionGeneration(), lastWebMediaTimeMs, activeSyncMap, seekBack))
        {
            if (seekBack >= 0.0)
            {
                evalJs("window.OmniTabsBridge && window.OmniTabsBridge.seekMs(" + juce::String(seekBack, 1) + ");");
                const double newSpd = transport.getSnapshot().playbackSpeed;
                speedSlider.setValue(newSpd, juce::dontSendNotification);
                evalJs("window.OmniTabsBridge && window.OmniTabsBridge.setSpeed(" + juce::String(newSpd, 2) + ");");
            }
            const auto snap = transport.getSnapshot();
            timeReadoutLabel.setText(formatTimeMs(snap.mediaTimeMs) + " | Compas " + juce::String(snap.currentBarIndex + 1),
                                     juce::dontSendNotification);
        }
    }
    else if (type == "error")
    {
        updateStatus("alphaTab: " + obj->getProperty("message").toString());
    }
}

void OmniTabsComponent::evalJs(const juce::String& script)
{
    if (webView != nullptr)
        webView->evaluateJavascript(script);
}

void OmniTabsComponent::timerCallback()
{
    if (!moduleActive)
        return;

    const auto snap = transport.getSnapshot();
    if (snap.mode == omnitabs::SyncClockMode::localAudioNative)
    {
        const auto bt = audioEngine.getBackingTrackPlayer().getTelemetry();
        if (bt.loaded)
        {
            const double posMs = bt.positionSeconds * 1000.0;
            lastWebMediaTimeMs = posMs;
            double seekBack = -1.0;
            if (transport.onClockTimeUpdate(snap.sessionGeneration, posMs, activeSyncMap, seekBack))
            {
                if (seekBack >= 0.0)
                {
                    audioEngine.getBackingTrackPlayer().seekSeconds(seekBack / 1000.0);
                    const double newSpd = transport.getSnapshot().playbackSpeed;
                    audioEngine.getBackingTrackPlayer().setPlaybackSpeed(newSpd);
                    speedSlider.setValue(newSpd, juce::dontSendNotification);
                }
                evalJs("window.OmniTabsBridge && window.OmniTabsBridge.updateExternalPositionMs(" + juce::String(posMs, 1) + ");");
                const auto updated = transport.getSnapshot();
                timeReadoutLabel.setText(formatTimeMs(updated.mediaTimeMs) + " | Compas " + juce::String(updated.currentBarIndex + 1),
                                         juce::dontSendNotification);
            }
            playPauseButton.setButtonText(bt.playing ? "Pausa" : "Play");
        }
    }
}

void OmniTabsComponent::refreshLibraryView()
{
    filteredEntries = library.search(searchBox.getText(), favoritesOnlyToggle.getToggleState());
    libraryListBox.updateContent();
    libraryListBox.repaint();
}

void OmniTabsComponent::refreshSceneAssociations()
{
    cachedScenes = sceneManager.listScenes();
    linkedSceneBox.clear(juce::dontSendNotification);
    linkedSceneBox.addItem("Sin escena asociada", 1);
    int selectedId = 1;
    for (size_t i = 0; i < cachedScenes.size(); ++i)
    {
        const int id = static_cast<int>(i) + 2;
        linkedSceneBox.addItem(cachedScenes[i].name, id);
        if (currentSong.has_value() && cachedScenes[i].sceneId == currentSong->linkedSceneId)
            selectedId = id;
    }
    linkedSceneBox.setSelectedId(selectedId, juce::dontSendNotification);
}

void OmniTabsComponent::loadSongEntry(const omnitabs::SongLibraryEntry& entry)
{
    const juce::File scoreFile(entry.managedScorePath);
    if (!scoreFile.existsAsFile())
    {
        updateStatus(juce::String::fromUTF8("No se encuentra la copia interna de la partitura."));
        return;
    }

    if (library.hasManagedScoreHashChanged(entry))
        updateStatus(juce::String::fromUTF8("Aviso: el archivo de partitura cambió su SHA-256 desde la importación."));

    juce::MemoryBlock mb;
    if (!scoreFile.loadFileAsData(mb))
    {
        updateStatus(juce::String::fromUTF8("No se pudo leer la partitura desde disco."));
        return;
    }

    currentSong = entry;
    library.touchLastOpened(entry.id);
    transport.beginNewSession(transport.getSnapshot().mode, entry.preferredSpeed);

    // Load associated SyncMap if any
    omnitabs::SyncMap loadedMap;
    if (library.loadSyncMap(entry.id, loadedMap))
    {
        activeSyncMap = std::move(loadedMap);
    }
    else
    {
        activeSyncMap = {};
        activeSyncMap.songId = entry.id;
        activeSyncMap.defaultTempoBpm = entry.initialTempoBpm > 20.0 ? entry.initialTempoBpm : 120.0;
    }
    leadInSlider.setValue(activeSyncMap.leadInOffsetMs, juce::dontSendNotification);
    refreshSyncPointsLabel();
    refreshSceneAssociations();

    if (entry.linkedYouTubeVideoId.isNotEmpty())
        youtubeUrlBox.setText(entry.linkedYouTubeVideoId, juce::dontSendNotification);

    {
        std::lock_guard<std::mutex> lock(activeScoreMutex);
        activeScoreBytes.resize(mb.getSize());
        if (mb.getSize() > 0)
            std::memcpy(activeScoreBytes.data(), mb.getData(), mb.getSize());
        ++activeScoreNonce;
    }

    if (webPageReady && webView != nullptr)
    {
        evalJs("window.OmniTabsBridge && window.OmniTabsBridge.loadScoreUrl('./__active_score?v="
               + juce::String(activeScoreNonce) + "');");
    }
    else
    {
        pendingScoreLoad = true;
    }
}

void OmniTabsComponent::loadDemoFixture()
{
    const auto demoFile = locateOmniTabsAssetsDir().getChildFile("fixtures").getChildFile("omnitube_demo_riff.musicxml");
    if (!demoFile.existsAsFile())
    {
        updateStatus(juce::String::fromUTF8("Fixture demo no encontrado en omnitabs_assets/fixtures/."));
        return;
    }
    importScoreFile(demoFile);
}

void OmniTabsComponent::importScoreViaChooser()
{
    activeChooser = std::make_unique<juce::FileChooser>(
        juce::String::fromUTF8("Importar partitura Guitar Pro o MusicXML"),
        juce::File::getSpecialLocation(juce::File::userDocumentsDirectory),
        "*.gp;*.gpx;*.gp5;*.gp4;*.gp3;*.musicxml;*.xml;*.mxl");

    auto flags = juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles;
    activeChooser->launchAsync(flags, [this](const juce::FileChooser& fc)
    {
        const auto file = fc.getResult();
        if (file.existsAsFile())
            importScoreFile(file);
    });
}

void OmniTabsComponent::importScoreFile(const juce::File& file)
{
    omnitabs::SongLibraryEntry entry;
    const auto res = library.importAndAddScore(file, entry);
    if (!res.ok)
    {
        updateStatus("Error importando: " + res.errorMessage);
        return;
    }
    refreshLibraryView();
    loadSongEntry(entry);
}

void OmniTabsComponent::selectLocalAudioViaChooser()
{
    activeChooser = std::make_unique<juce::FileChooser>(
        juce::String::fromUTF8("Seleccionar audio local autorizado (WAV, FLAC, MP3, OGG)"),
        juce::File::getSpecialLocation(juce::File::userMusicDirectory),
        "*.wav;*.flac;*.mp3;*.ogg");

    auto flags = juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles;
    activeChooser->launchAsync(flags, [this](const juce::FileChooser& fc)
    {
        const auto file = fc.getResult();
        if (!file.existsAsFile())
            return;

        juce::String err;
        if (!audioEngine.loadBackingTrackFile(file, err))
        {
            updateStatus("Error cargando audio local: " + err);
            return;
        }
        if (currentSong.has_value())
        {
            currentSong->linkedLocalAudioPath = file.getFullPathName();
            library.upsertEntry(*currentSong);
        }
        clockModeBox.setSelectedId(2, juce::dontSendNotification);
        setClockMode(omnitabs::SyncClockMode::localAudioNative);
        updateStatus("Audio local cargado en bus post-VST3 (AmpliTube activo): " + file.getFileName());
    });
}

void OmniTabsComponent::applyYouTubeUrlOrId()
{
    const auto vid = omnitabs::TabSearchProviders::extractYouTubeVideoId(youtubeUrlBox.getText());
    if (vid.isEmpty())
    {
        updateStatus(juce::String::fromUTF8("URL o ID de YouTube no válido (se requieren 11 caracteres o URL oficial)."));
        return;
    }

    if (currentSong.has_value())
    {
        currentSong->linkedYouTubeVideoId = vid;
        library.upsertEntry(*currentSong);
    }

    clockModeBox.setSelectedId(3, juce::dontSendNotification);
    setClockMode(omnitabs::SyncClockMode::youtubeIframe);
    evalJs("window.OmniTabsBridge && window.OmniTabsBridge.loadYouTubeVideo(" + jsQuoted(vid) + ");");
    updateStatus("YouTube IFrame oficial cargado: " + vid);
}

void OmniTabsComponent::cancelAlignmentIfRunning()
{
    alignCancelFlag.store(true, std::memory_order_relaxed);
    if (alignThread != nullptr && alignThread->joinable())
        alignThread->join();
    alignThread.reset();
    alignRunning.store(false, std::memory_order_relaxed);
}

void OmniTabsComponent::runAssistedLocalAlignment()
{
    if (alignRunning.load(std::memory_order_relaxed))
    {
        cancelAlignmentIfRunning();
        alignAudioButton.setButtonText("Alinear (DTW)");
        updateStatus(juce::String::fromUTF8("Alineación cancelada."));
        return;
    }

    if (!currentSong.has_value() || currentSong->linkedLocalAudioPath.isEmpty())
    {
        updateStatus(juce::String::fromUTF8("Carga primero una canción y un archivo de audio local para alinear."));
        return;
    }

    omnitabs::AlignmentRequest req;
    req.localAudioFile = juce::File(currentSong->linkedLocalAudioPath);
    req.barCount = std::max(1, currentSong->barCount > 0 ? currentSong->barCount : 16);
    req.nominalTempoBpm = activeSyncMap.defaultTempoBpm;
    req.beatsPerBar = activeSyncMap.beatsPerBar;
    req.anchorEveryNBars = 1;

    alignCancelFlag.store(false, std::memory_order_relaxed);
    alignRunning.store(true, std::memory_order_relaxed);
    alignAudioButton.setButtonText("Cancelar DTW");
    updateStatus(juce::String::fromUTF8("Analizando transitorios de audio local fuera del hilo RT..."));

    juce::Component::SafePointer<OmniTabsComponent> safeThis(this);
    alignThread = std::make_unique<std::thread>([safeThis, req]()
    {
        const auto res = omnitabs::LocalAudioAligner::alignAudioFile(req, safeThis != nullptr ? &safeThis->alignCancelFlag : nullptr);
        juce::MessageManager::callAsync([safeThis, res]()
        {
            if (safeThis == nullptr)
                return;
            safeThis->alignRunning.store(false, std::memory_order_relaxed);
            safeThis->alignAudioButton.setButtonText("Alinear (DTW)");
            if (res.ok && !res.candidatePoints.empty())
            {
                juce::String err;
                if (safeThis->activeSyncMap.setPoints(res.candidatePoints, &err))
                {
                    safeThis->pushSyncMapToWeb();
                    safeThis->refreshSyncPointsLabel();
                }
            }
            safeThis->updateStatus(res.statusMessage);
        });
    });
}

void OmniTabsComponent::setClockMode(omnitabs::SyncClockMode mode)
{
    stopPlayback();
    transport.setClockMode(mode);

    juce::String modeStr = "alphaTabSynth";
    if (mode == omnitabs::SyncClockMode::localAudioNative) modeStr = "localAudioNative";
    else if (mode == omnitabs::SyncClockMode::youtubeIframe) modeStr = "youtubeIframe";

    evalJs("window.OmniTabsBridge && window.OmniTabsBridge.setMode(" + jsQuoted(modeStr) + ");");
}

void OmniTabsComponent::togglePlayPause()
{
    const auto snap = transport.getSnapshot();
    const bool isPlaying = (snap.state == omnitabs::TransportState::playing);

    if (snap.mode == omnitabs::SyncClockMode::alphaTabSynth)
    {
        evalJs(isPlaying
            ? "window.OmniTabsBridge && window.OmniTabsBridge.pause();"
            : "window.OmniTabsBridge && window.OmniTabsBridge.play();");
    }
    else if (snap.mode == omnitabs::SyncClockMode::localAudioNative)
    {
        const bool nextPlay = !audioEngine.getBackingTrackPlayer().getTelemetry().playing;
        audioEngine.getBackingTrackPlayer().setPlaying(nextPlay);
        transport.setState(nextPlay ? omnitabs::TransportState::playing : omnitabs::TransportState::paused);
        playPauseButton.setButtonText(nextPlay ? "Pausa" : "Play");
    }
    else if (snap.mode == omnitabs::SyncClockMode::youtubeIframe)
    {
        evalJs(isPlaying
            ? "window.OmniTabsBridge && window.OmniTabsBridge.pause();"
            : "window.OmniTabsBridge && window.OmniTabsBridge.play();");
    }
}

void OmniTabsComponent::stopPlayback()
{
    audioEngine.getBackingTrackPlayer().setPlaying(false);
    audioEngine.getBackingTrackPlayer().seekSeconds(0.0);
    evalJs("window.OmniTabsBridge && window.OmniTabsBridge.stop();");
    transport.setState(omnitabs::TransportState::stopped);
    playPauseButton.setButtonText("Play");
}

void OmniTabsComponent::applyLoopToEngine()
{
    omnitabs::LoopRangeBars lr;
    lr.enabled = loopToggle.getToggleState();
    lr.startBar = std::max(0, loopAEditor.getText().getIntValue() - 1);
    lr.endBar = std::max(lr.startBar, loopBEditor.getText().getIntValue() - 1);
    transport.setLoopRange(lr);

    evalJs("window.OmniTabsBridge && window.OmniTabsBridge.setLoopRangeTicks("
           + juce::String(lr.enabled ? "true" : "false") + ", "
           + juce::String(lr.startBar) + ", " + juce::String(lr.endBar) + ");");
}

void OmniTabsComponent::applySpeedToEngine(double speed)
{
    transport.setPlaybackSpeed(speed);
    const double clamped = transport.getSnapshot().playbackSpeed;
    audioEngine.getBackingTrackPlayer().setPlaybackSpeed(clamped);
    evalJs("window.OmniTabsBridge && window.OmniTabsBridge.setSpeed(" + juce::String(clamped, 2) + ");");
}

void OmniTabsComponent::pushSyncMapToWeb()
{
    const auto json = activeSyncMap.toAlphaTabFlatSyncPointsJson();
    evalJs("window.OmniTabsBridge && window.OmniTabsBridge.applySyncPoints(" + jsQuoted(json) + ");");
}

void OmniTabsComponent::addSyncPointAtCurrentPosition()
{
    omnitabs::SyncPoint pt;
    pt.barIndex = lastClickedBarIndex;
    pt.barPosition = lastClickedBarPosition;
    pt.barOccurrence = 0;
    pt.mediaTimeMs = std::max(0.0, lastWebMediaTimeMs);
    pt.source = omnitabs::SyncPointSource::manual;
    pt.confidence = 1.0;

    juce::String err;
    if (!activeSyncMap.upsertPoint(pt, &err))
    {
        updateStatus("SyncMap: " + err);
        return;
    }
    pushSyncMapToWeb();
    refreshSyncPointsLabel();
    updateStatus("Punto anclado: Compas " + juce::String(pt.barIndex + 1) + " -> " + formatTimeMs(pt.mediaTimeMs));
}

void OmniTabsComponent::refreshSyncPointsLabel()
{
    juce::String text;
    const auto& pts = activeSyncMap.getPoints();
    if (pts.empty())
    {
        text = juce::String::fromUTF8("Sin puntos manuales.\nHaz clic en un compás y pulsa '+ Anclar compas' o usa 'Alinear (DTW)'.");
    }
    else
    {
        for (size_t i = 0; i < pts.size(); ++i)
        {
            const auto& p = pts[i];
            text += "Bar " + juce::String(p.barIndex + 1)
                 + " -> " + juce::String(p.mediaTimeMs / 1000.0, 2) + "s"
                 + (p.source == omnitabs::SyncPointSource::assistedAligner ? " [DTW]\n" : " [Man]\n");
        }
    }
    syncPointsPreview.setText(text, false);
}

void OmniTabsComponent::updateStatus(const juce::String& msg)
{
    statusMessage = msg;
    statusLabel.setText(msg, juce::dontSendNotification);
}

bool OmniTabsComponent::isInterestedInFileDrag(const juce::StringArray& files)
{
    for (const auto& f : files)
    {
        if (omnitabs::ScoreImporter::isSupportedExtension(juce::File(f).getFileExtension()))
            return true;
    }
    return false;
}

void OmniTabsComponent::filesDropped(const juce::StringArray& files, int, int)
{
    for (const auto& f : files)
    {
        const juce::File file(f);
        if (omnitabs::ScoreImporter::isSupportedExtension(file.getFileExtension()))
        {
            importScoreFile(file);
            break;
        }
    }
}

int OmniTabsComponent::getNumRows()
{
    return static_cast<int>(filteredEntries.size());
}

void OmniTabsComponent::paintListBoxItem(int rowNumber, juce::Graphics& g, int width, int height, bool rowIsSelected)
{
    if (rowNumber < 0 || rowNumber >= static_cast<int>(filteredEntries.size()))
        return;

    const auto& e = filteredEntries[static_cast<size_t>(rowNumber)];
    g.fillAll(rowIsSelected ? ds::color::kSelection : ((rowNumber % 2 == 0) ? ds::color::kBgPanel : ds::color::kBgElevated));
    if (rowIsSelected)
    {
        g.setColour(ds::color::kAccentCopper);
        g.fillRect(0, 0, 3, height);
    }

    g.setColour(ds::color::kTextPrimary);
    g.setFont(ds::uiFont(12.5f, true));
    const auto titleStr = (e.isFavorite ? "* " : "") + (e.title.isNotEmpty() ? e.title : "Sin titulo");
    g.drawText(titleStr, 8, 4, width - 16, 18, juce::Justification::centredLeft, true);

    g.setColour(ds::color::kTextMuted);
    g.setFont(ds::monoFont(10.5f));
    const auto sub = (e.artist.isNotEmpty() ? e.artist + " | " : "")
                   + e.format.toUpperCase() + " | " + juce::String(static_cast<int>(std::round(e.initialTempoBpm))) + " BPM";
    g.drawText(sub, 8, 22, width - 16, 16, juce::Justification::centredLeft, true);
}

void OmniTabsComponent::listBoxItemClicked(int row, const juce::MouseEvent&)
{
    if (row >= 0 && row < static_cast<int>(filteredEntries.size()))
        loadSongEntry(filteredEntries[static_cast<size_t>(row)]);
}

void OmniTabsComponent::listBoxItemDoubleClicked(int row, const juce::MouseEvent& e)
{
    listBoxItemClicked(row, e);
}

void OmniTabsComponent::paint(juce::Graphics& g)
{
    g.fillAll(ds::color::kBgMain);

    // Draw clean placeholder stage when WebView2 is deferred (e.g. headless --capture-ui)
    if (webView == nullptr)
    {
        auto area = getLocalBounds();
        area.removeFromTop(42);
        area.removeFromBottom(48);
        area.removeFromLeft(236);
        if (showRightPanel && getWidth() > 960)
            area.removeFromRight(276);
        auto stage = area.reduced(10);

        g.setColour(ds::color::kBgPanel);
        g.fillRoundedRectangle(stage.toFloat(), 4.0f);
        g.setColour(ds::color::kBorderSubtle);
        g.drawRoundedRectangle(stage.toFloat(), 4.0f, 1.0f);

        g.setColour(ds::color::kAccentCopper);
        g.setFont(ds::uiFont(16.0f, true));
        g.drawText(juce::String::fromUTF8("OmniTabs — Motor interactivo alphaTab 1.9.0 (WebView2 diferido)"),
                   stage.reduced(24).removeFromTop(40), juce::Justification::centredLeft);

        g.setColour(ds::color::kTextSecondary);
        g.setFont(ds::uiFont(12.5f));
        g.drawFittedText(
            juce::String::fromUTF8("Arrastra aquí partituras Guitar Pro (.gp/.gpx/.gp5/.gp4/.gp3) o MusicXML (.musicxml/.xml/.mxl), "
                                   "o pulsa 'Cargar Demo' para abrir el riff multi-pista incluido.\n\n"
                                   "Sincronización disponible:\n"
                                   "• Sintetizador alphaTab offline (Bravura SMuFL + Sonivox SF2)\n"
                                   "• Audio local post-VST3 (coexiste en tiempo real con AmpliTube 5 VST3)\n"
                                   "• YouTube IFrame Player oficial visible + SyncMap editable por compás"),
            stage.reduced(24).withTrimmedTop(48), juce::Justification::topLeft, 8);
    }
}

void OmniTabsComponent::resized()
{
    auto area = getLocalBounds();

    // 1. Top bar (42 px)
    auto topBar = area.removeFromTop(42).reduced(8, 6);
    searchBox.setBounds(topBar.removeFromLeft(224));
    topBar.removeFromLeft(6);
    importTabButton.setBounds(topBar.removeFromLeft(112));
    topBar.removeFromLeft(6);
    loadDemoButton.setBounds(topBar.removeFromLeft(98));
    topBar.removeFromLeft(8);

    toggleSyncPanelButton.setBounds(topBar.removeFromRight(106));
    topBar.removeFromRight(6);
    zoomInButton.setBounds(topBar.removeFromRight(26));
    zoomLabel.setBounds(topBar.removeFromRight(42));
    zoomOutButton.setBounds(topBar.removeFromRight(26));
    topBar.removeFromRight(6);
    themeToggleButton.setBounds(topBar.removeFromRight(66));
    topBar.removeFromRight(6);
    layoutToggleButton.setBounds(topBar.removeFromRight(76));
    topBar.removeFromRight(6);
    trackBox.setBounds(topBar);

    // 5. Bottom transport strip (48 px)
    auto botBar = area.removeFromBottom(48).reduced(8, 8);
    playPauseButton.setBounds(botBar.removeFromLeft(68));
    botBar.removeFromLeft(6);
    stopButton.setBounds(botBar.removeFromLeft(56));
    botBar.removeFromLeft(10);
    speedLabel.setBounds(botBar.removeFromLeft(30));
    speedSlider.setBounds(botBar.removeFromLeft(138));
    botBar.removeFromLeft(10);
    loopToggle.setBounds(botBar.removeFromLeft(82));
    loopALabel.setBounds(botBar.removeFromLeft(18));
    loopAEditor.setBounds(botBar.removeFromLeft(38));
    botBar.removeFromLeft(4);
    loopBLabel.setBounds(botBar.removeFromLeft(18));
    loopBEditor.setBounds(botBar.removeFromLeft(38));
    botBar.removeFromLeft(8);
    speedTrainerToggle.setBounds(botBar.removeFromLeft(106));
    botBar.removeFromLeft(10);
    timeReadoutLabel.setBounds(botBar.removeFromLeft(140));
    botBar.removeFromLeft(8);
    statusLabel.setBounds(botBar);

    // 2. Left library sidebar (236 px)
    auto leftBar = area.removeFromLeft(236).reduced(8, 6);
    libraryHeaderLabel.setBounds(leftBar.removeFromTop(18));
    favoritesOnlyToggle.setBounds(leftBar.removeFromTop(24));
    leftBar.removeFromTop(4);

    auto extArea = leftBar.removeFromBottom(82);
    externalLinksHeader.setBounds(extArea.removeFromTop(18));
    extArea.removeFromTop(4);
    auto extRow1 = extArea.removeFromTop(26);
    songsterrLinkButton.setBounds(extRow1.removeFromLeft(extRow1.getWidth() / 2 - 2));
    extRow1.removeFromLeft(4);
    ugLinkButton.setBounds(extRow1);
    extArea.removeFromTop(4);
    youtubeSearchLinkButton.setBounds(extArea.removeFromTop(26));

    leftBar.removeFromBottom(6);
    auto libActions = leftBar.removeFromBottom(26);
    favSongButton.setBounds(libActions.removeFromLeft(libActions.getWidth() / 2 - 2));
    libActions.removeFromLeft(4);
    removeSongButton.setBounds(libActions);
    leftBar.removeFromBottom(6);
    libraryListBox.setBounds(leftBar);

    // 4. Right Source & Sync panel (276 px, collapsible)
    const bool rightVisible = showRightPanel && (getWidth() > 960);
    for (auto* c : std::initializer_list<juce::Component*>{
             &sourceHeaderLabel, &clockModeBox, &loadLocalAudioButton, &alignAudioButton,
             &youtubeUrlBox, &loadYouTubeButton, &syncHeaderLabel, &addSyncPointButton,
             &undoSyncButton, &redoSyncButton, &saveSyncButton, &leadInLabel, &leadInSlider,
             &syncPointsPreview, &rigAssocHeaderLabel, &linkedSceneBox, &loadLinkedSceneButton })
    {
        c->setVisible(rightVisible);
    }

    if (rightVisible)
    {
        auto rightBar = area.removeFromRight(276).reduced(8, 6);
        sourceHeaderLabel.setBounds(rightBar.removeFromTop(18));
        rightBar.removeFromTop(4);
        clockModeBox.setBounds(rightBar.removeFromTop(26));
        rightBar.removeFromTop(6);
        auto audioRow = rightBar.removeFromTop(26);
        loadLocalAudioButton.setBounds(audioRow.removeFromLeft(audioRow.getWidth() - 96));
        audioRow.removeFromLeft(4);
        alignAudioButton.setBounds(audioRow);
        rightBar.removeFromTop(6);
        auto ytRow = rightBar.removeFromTop(26);
        youtubeUrlBox.setBounds(ytRow.removeFromLeft(ytRow.getWidth() - 102));
        ytRow.removeFromLeft(4);
        loadYouTubeButton.setBounds(ytRow);
        rightBar.removeFromTop(12);

        // Rig association pinned at bottom of right panel
        auto rigArea = rightBar.removeFromBottom(82);
        rigAssocHeaderLabel.setBounds(rigArea.removeFromTop(18));
        rigArea.removeFromTop(4);
        linkedSceneBox.setBounds(rigArea.removeFromTop(26));
        rigArea.removeFromTop(4);
        loadLinkedSceneButton.setBounds(rigArea.removeFromTop(26));
        rightBar.removeFromBottom(8);

        syncHeaderLabel.setBounds(rightBar.removeFromTop(18));
        rightBar.removeFromTop(4);
        auto syncBtns = rightBar.removeFromTop(26);
        addSyncPointButton.setBounds(syncBtns.removeFromLeft(110));
        syncBtns.removeFromLeft(4);
        undoSyncButton.setBounds(syncBtns.removeFromLeft(48));
        syncBtns.removeFromLeft(4);
        redoSyncButton.setBounds(syncBtns.removeFromLeft(48));
        rightBar.removeFromTop(4);
        saveSyncButton.setBounds(rightBar.removeFromTop(24));
        rightBar.removeFromTop(6);
        auto leadRow = rightBar.removeFromTop(24);
        leadInLabel.setBounds(leadRow.removeFromLeft(76));
        leadInSlider.setBounds(leadRow);
        rightBar.removeFromTop(6);
        syncPointsPreview.setBounds(rightBar);
    }

    // 3. Center WebView2 alphaTab stage
    if (webView != nullptr)
        webView->setBounds(area.reduced(4));
}

} // namespace omnitube::ui
