#include "ui/PracticeComponent.h"
#include "amplitube/StandaloneLauncher.h"

#include <algorithm>
#include <iomanip>
#include <sstream>

namespace omnitube::ui
{
namespace
{
juce::String formatTimeMmSs(double seconds)
{
    const int totalSec = std::max(0, static_cast<int>(seconds));
    const int mins = totalSec / 60;
    const int secs = totalSec % 60;
    std::ostringstream oss;
    oss << std::setw(2) << std::setfill('0') << mins << ":"
        << std::setw(2) << std::setfill('0') << secs;
    return juce::String(oss.str());
}
} // namespace

int PracticeComponent::TakesListModel::getNumRows()
{
    return static_cast<int>(owner.recordedTakes.size());
}

void PracticeComponent::TakesListModel::paintListBoxItem(int rowNumber,
                                                         juce::Graphics& g,
                                                         int width,
                                                         int height,
                                                         bool rowIsSelected)
{
    if (rowNumber < 0 || rowNumber >= static_cast<int>(owner.recordedTakes.size()))
        return;

    const auto& t = owner.recordedTakes[static_cast<size_t>(rowNumber)];
    g.fillAll(rowIsSelected ? colors::kAmber.withAlpha(0.24f)
                            : ((rowNumber % 2 == 0) ? colors::kPanel : colors::kBackground));

    g.setColour(colors::kTextPrimary);
    g.setFont(juce::FontOptions(12.5f));

    juce::String line;
    line << t.takeId
         << "  |  " << formatTimeMmSs(t.durationSeconds)
         << "  |  " << t.bitDepth << "-bit"
         << "  |  " << (t.diFilePath.isNotEmpty() ? "DI" : "")
         << (t.diFilePath.isNotEmpty() && t.wetFilePath.isNotEmpty() ? "+" : "")
         << (t.wetFilePath.isNotEmpty() ? "WET" : "")
         << "  |  Escena: " << t.sceneName;

    g.drawText(line, 8, 0, width - 16, height, juce::Justification::centredLeft, true);
}

void PracticeComponent::TakesListModel::selectedRowsChanged(int)
{
    const int row = owner.takesListBox.getSelectedRow();
    const bool valid = (row >= 0 && row < static_cast<int>(owner.recordedTakes.size()));
    owner.playDiButton.setEnabled(valid && owner.recordedTakes[static_cast<size_t>(row)].diFilePath.isNotEmpty());
    owner.playWetButton.setEnabled(valid && owner.recordedTakes[static_cast<size_t>(row)].wetFilePath.isNotEmpty());
}

PracticeComponent::PracticeComponent(const AppPaths& paths, AudioEngine& engine)
    : appPaths(paths),
      audioEngine(engine),
      trackLibrary(paths),
      sessionTracker(paths)
{
    // -----------------------------------------------------------------------
    // Section 1: Backing Tracks (§13)
    // -----------------------------------------------------------------------
    trackHeaderLabel.setText(
        juce::String::fromUTF8("Backing Tracks (WAV/FLAC/OGG/MP3 — arrastra y suelta, bucle A-B, post-AmpliTube)"),
        juce::dontSendNotification);
    trackHeaderLabel.setFont(juce::FontOptions(14.5f, juce::Font::bold));
    trackHeaderLabel.setColour(juce::Label::textColourId, colors::kAmber);
    addAndMakeVisible(trackHeaderLabel);

    openTrackButton.setButtonText("Abrir pista...");
    openTrackButton.onClick = [this] { handleOpenTrackDialog(); };
    addAndMakeVisible(openTrackButton);

    libraryBox.setTextWhenNothingSelected("Biblioteca de pistas...");
    libraryBox.onChange = [this] { handleSelectLibraryTrack(); };
    addAndMakeVisible(libraryBox);

    saveTrackButton.setButtonText("Guardar en biblioteca");
    saveTrackButton.onClick = [this] { handleSaveTrackToLibrary(); };
    addAndMakeVisible(saveTrackButton);

    loadSceneButton.setButtonText("Cargar escena asociada");
    loadSceneButton.onClick = [this]
    {
        if (currentTrackMeta.associatedSceneId.isNotEmpty() && onLoadAssociatedSceneRequested)
            onLoadAssociatedSceneRequested(currentTrackMeta.associatedSceneId);
    };
    addAndMakeVisible(loadSceneButton);

    trackStatusLabel.setText("Sin pista cargada. Abre un archivo o arrastra un WAV/FLAC/OGG/MP3.", juce::dontSendNotification);
    trackStatusLabel.setFont(juce::FontOptions(12.5f));
    trackStatusLabel.setColour(juce::Label::textColourId, colors::kTextSecondary);
    addAndMakeVisible(trackStatusLabel);

    playPauseButton.setButtonText("Play");
    playPauseButton.onClick = [this]
    {
        auto& p = audioEngine.getBackingTrackPlayer();
        p.setPlaying(!p.isPlaying());
    };
    addAndMakeVisible(playPauseButton);

    stopTrackButton.setButtonText("Stop");
    stopTrackButton.onClick = [this] { audioEngine.getBackingTrackPlayer().stopAndRewind(); };
    addAndMakeVisible(stopTrackButton);

    setAButton.setButtonText("Marcar A");
    setAButton.onClick = [this]
    {
        const auto tel = audioEngine.getBackingTrackTelemetry();
        audioEngine.getBackingTrackPlayer().setLoopRegionSeconds(tel.positionSeconds, tel.loopEndSeconds);
    };
    addAndMakeVisible(setAButton);

    setBButton.setButtonText("Marcar B");
    setBButton.onClick = [this]
    {
        const auto tel = audioEngine.getBackingTrackTelemetry();
        audioEngine.getBackingTrackPlayer().setLoopRegionSeconds(tel.loopStartSeconds, tel.positionSeconds);
    };
    addAndMakeVisible(setBButton);

    loopToggle.setButtonText("Bucle A-B");
    loopToggle.onClick = [this]
    {
        audioEngine.getBackingTrackPlayer().setLoopEnabled(loopToggle.getToggleState());
    };
    addAndMakeVisible(loopToggle);

    speedLabel.setText("Velocidad:", juce::dontSendNotification);
    speedLabel.setColour(juce::Label::textColourId, colors::kTextSecondary);
    addAndMakeVisible(speedLabel);

    speedSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    speedSlider.setRange(0.50, 1.50, 0.05);
    speedSlider.setValue(1.0, juce::dontSendNotification);
    speedSlider.setTextValueSuffix("x");
    speedSlider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 52, 22);
    speedSlider.onValueChange = [this]
    {
        audioEngine.getBackingTrackPlayer().setPlaybackSpeed(speedSlider.getValue());
    };
    addAndMakeVisible(speedSlider);

    trackVolLabel.setText("Vol:", juce::dontSendNotification);
    trackVolLabel.setColour(juce::Label::textColourId, colors::kTextSecondary);
    addAndMakeVisible(trackVolLabel);

    trackVolSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    trackVolSlider.setRange(0.0, 1.0, 0.01);
    trackVolSlider.setValue(0.70, juce::dontSendNotification);
    trackVolSlider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 48, 22);
    trackVolSlider.onValueChange = [this]
    {
        audioEngine.getBackingTrackPlayer().setVolumeLinear(static_cast<float>(trackVolSlider.getValue()));
    };
    addAndMakeVisible(trackVolSlider);

    // -----------------------------------------------------------------------
    // Section 2: Lock-Free DI + Wet Recorder (§14)
    // -----------------------------------------------------------------------
    recHeaderLabel.setText(
        juce::String::fromUTF8("Grabación rápida DI + Wet (WAV 24-bit PCM / 32-bit Float, escritura fuera del hilo RT)"),
        juce::dontSendNotification);
    recHeaderLabel.setFont(juce::FontOptions(14.5f, juce::Font::bold));
    recHeaderLabel.setColour(juce::Label::textColourId, colors::kCopper);
    addAndMakeVisible(recHeaderLabel);

    recordButton.setButtonText("Grabar");
    recordButton.onClick = [this] { handleToggleRecording(); };
    addAndMakeVisible(recordButton);

    recModeBox.addItem(juce::String::fromUTF8("DI + Wet (simultáneo)"), 1);
    recModeBox.addItem("Solo DI (limpio)", 2);
    recModeBox.addItem("Solo Wet (AmpliTube)", 3);
    recModeBox.setSelectedId(1, juce::dontSendNotification);
    addAndMakeVisible(recModeBox);

    recDepthBox.addItem("WAV 24-bit PCM", 1);
    recDepthBox.addItem("WAV 32-bit Float", 2);
    recDepthBox.setSelectedId(1, juce::dontSendNotification);
    addAndMakeVisible(recDepthBox);

    recMarkerButton.setButtonText("+ Marcador");
    recMarkerButton.onClick = [this] { handleAddRecorderMarker(); };
    addAndMakeVisible(recMarkerButton);

    recStatusLabel.setText("Listo para grabar en %LOCALAPPDATA%\\OmniTube5\\recordings\\", juce::dontSendNotification);
    recStatusLabel.setFont(juce::FontOptions(12.5f));
    recStatusLabel.setColour(juce::Label::textColourId, colors::kTextSecondary);
    addAndMakeVisible(recStatusLabel);

    takesListBox.setModel(&takesModel);
    takesListBox.setRowHeight(24);
    takesListBox.setColour(juce::ListBox::backgroundColourId, colors::kPanel);
    takesListBox.setColour(juce::ListBox::outlineColourId, colors::kPanelBorder);
    takesListBox.setOutlineThickness(1);
    addAndMakeVisible(takesListBox);

    playDiButton.setButtonText("Reproducir DI");
    playDiButton.onClick = [this] { handlePlaySelectedTake(false); };
    playDiButton.setEnabled(false);
    addAndMakeVisible(playDiButton);

    playWetButton.setButtonText("Reproducir Wet");
    playWetButton.onClick = [this] { handlePlaySelectedTake(true); };
    playWetButton.setEnabled(false);
    addAndMakeVisible(playWetButton);

    openRecFolderButton.setButtonText("Carpeta grabaciones");
    openRecFolderButton.onClick = [this] { handleOpenRecordingsFolder(); };
    addAndMakeVisible(openRecFolderButton);

    // -----------------------------------------------------------------------
    // Section 3: Speed Trainer & Manual Practice Session (§12, §18)
    // -----------------------------------------------------------------------
    practiceHeaderLabel.setText(
        juce::String::fromUTF8("Speed Trainer y Sesión de Práctica (inicio/fin manual)"),
        juce::dontSendNotification);
    practiceHeaderLabel.setFont(juce::FontOptions(14.5f, juce::Font::bold));
    practiceHeaderLabel.setColour(juce::Label::textColourId, colors::kOkGreen);
    addAndMakeVisible(practiceHeaderLabel);

    speedTrainerToggle.setButtonText("Speed Trainer");
    speedTrainerToggle.onClick = [this] { applySpeedTrainerConfig(); };
    addAndMakeVisible(speedTrainerToggle);

    auto setupSmallSlider = [this](juce::Label& lbl, const juce::String& txt,
                                   juce::Slider& s, double minV, double maxV, double defV)
    {
        lbl.setText(txt, juce::dontSendNotification);
        lbl.setColour(juce::Label::textColourId, colors::kTextSecondary);
        addAndMakeVisible(lbl);
        s.setSliderStyle(juce::Slider::LinearHorizontal);
        s.setRange(minV, maxV, 1.0);
        s.setValue(defV, juce::dontSendNotification);
        s.setTextBoxStyle(juce::Slider::TextBoxRight, false, 44, 22);
        s.onValueChange = [this] { applySpeedTrainerConfig(); };
        addAndMakeVisible(s);
    };

    setupSmallSlider(stStartLabel, "Inicio:", stStartSlider, 30.0, 260.0, 80.0);
    setupSmallSlider(stTargetLabel, "Meta:", stTargetSlider, 30.0, 260.0, 140.0);
    setupSmallSlider(stStepLabel, "+BPM:", stStepSlider, 1.0, 30.0, 5.0);
    setupSmallSlider(stBarsLabel, "Comp.:", stBarsSlider, 1.0, 32.0, 4.0);

    sessionStartStopButton.setButtonText(juce::String::fromUTF8("Iniciar sesión"));
    sessionStartStopButton.onClick = [this] { handleTogglePracticeSession(); };
    addAndMakeVisible(sessionStartStopButton);

    sessionGoalInput.setTextToShowWhenEmpty("Objetivo (ej. Alternate picking 120 BPM)...", colors::kTextSecondary);
    addAndMakeVisible(sessionGoalInput);

    sessionNotesInput.setTextToShowWhenEmpty("Notas de la sesion...", colors::kTextSecondary);
    addAndMakeVisible(sessionNotesInput);

    sessionSummaryLabel.setFont(juce::FontOptions(12.5f));
    sessionSummaryLabel.setColour(juce::Label::textColourId, colors::kTextPrimary);
    addAndMakeVisible(sessionSummaryLabel);

    refreshLibraryBox();
    refreshTakesList();
    refreshPracticeSummary();
}

PracticeComponent::~PracticeComponent()
{
    audioEngine.getSessionRecorder().stopRecordingIfActive();
}

bool PracticeComponent::isInterestedInFileDrag(const juce::StringArray& files)
{
    for (const auto& f : files)
    {
        const auto ext = juce::File(f).getFileExtension().toLowerCase();
        if (ext == ".wav" || ext == ".flac" || ext == ".ogg" || ext == ".mp3" || ext == ".aiff" || ext == ".aif")
            return true;
    }
    return false;
}

void PracticeComponent::filesDropped(const juce::StringArray& files, int, int)
{
    for (const auto& f : files)
    {
        const juce::File file(f);
        if (file.existsAsFile())
        {
            loadTrackFromFile(file);
            break;
        }
    }
}

void PracticeComponent::loadTrackFromFile(const juce::File& file)
{
    juce::String err;
    if (!audioEngine.loadBackingTrackFile(file, err))
    {
        trackStatusLabel.setText("Error cargando pista: " + err, juce::dontSendNotification);
        return;
    }

    currentTrackMeta = practice::BackingTrackMetadata {};
    currentTrackMeta.title = file.getFileNameWithoutExtension();
    currentTrackMeta.filePath = file.getFullPathName();
    currentTrackMeta.associatedSceneId = currentSceneId;
    currentTrackMeta.bpm = audioEngine.getMetronome().getBpm();
    currentTrackMeta.loopEndSeconds = audioEngine.getBackingTrackPlayer().getDurationSeconds();

    // Restore saved metadata if this file is already in library
    for (const auto& saved : libraryTracks)
    {
        if (saved.filePath.equalsIgnoreCase(currentTrackMeta.filePath))
        {
            currentTrackMeta = saved;
            audioEngine.getBackingTrackPlayer().setPlaybackSpeed(saved.playbackSpeed);
            speedSlider.setValue(saved.playbackSpeed, juce::dontSendNotification);
            audioEngine.getBackingTrackPlayer().setLoopRegionSeconds(saved.loopStartSeconds, saved.loopEndSeconds);
            audioEngine.getBackingTrackPlayer().setLoopEnabled(saved.loopEnabled);
            loopToggle.setToggleState(saved.loopEnabled, juce::dontSendNotification);
            break;
        }
    }

    trackStatusLabel.setText("Cargada: " + currentTrackMeta.title + " ("
                                 + formatTimeMmSs(audioEngine.getBackingTrackPlayer().getDurationSeconds()) + ")",
                             juce::dontSendNotification);
    repaint();
}

void PracticeComponent::handleOpenTrackDialog()
{
    activeChooser = std::make_unique<juce::FileChooser>(
        juce::String::fromUTF8("Seleccionar Backing Track (WAV, FLAC, OGG, MP3)"),
        juce::File::getSpecialLocation(juce::File::userMusicDirectory),
        "*.wav;*.flac;*.ogg;*.mp3;*.aiff;*.aif");

    activeChooser->launchAsync(
        juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
        [this](const juce::FileChooser& chooser)
        {
            const auto file = chooser.getResult();
            if (file.existsAsFile())
                loadTrackFromFile(file);
            activeChooser.reset();
        });
}

void PracticeComponent::handleSaveTrackToLibrary()
{
    if (!audioEngine.getBackingTrackPlayer().isLoaded())
        return;

    const auto tel = audioEngine.getBackingTrackTelemetry();
    currentTrackMeta.filePath = audioEngine.getBackingTrackPlayer().getLoadedFile().getFullPathName();
    if (currentTrackMeta.title.isEmpty())
        currentTrackMeta.title = audioEngine.getBackingTrackPlayer().getLoadedFile().getFileNameWithoutExtension();
    if (currentSceneId.isNotEmpty())
        currentTrackMeta.associatedSceneId = currentSceneId;
    currentTrackMeta.bpm = audioEngine.getMetronome().getBpm();
    currentTrackMeta.playbackSpeed = tel.playbackSpeed;
    currentTrackMeta.loopEnabled = tel.loopEnabled;
    currentTrackMeta.loopStartSeconds = tel.loopStartSeconds;
    currentTrackMeta.loopEndSeconds = tel.loopEndSeconds;

    if (trackLibrary.upsertTrack(currentTrackMeta))
    {
        refreshLibraryBox();
        trackStatusLabel.setText("Pista '" + currentTrackMeta.title + "' guardada en la biblioteca.",
                                 juce::dontSendNotification);
    }
}

void PracticeComponent::handleSelectLibraryTrack()
{
    const int idx = libraryBox.getSelectedId() - 1;
    if (idx < 0 || idx >= static_cast<int>(libraryTracks.size()))
        return;

    const auto& meta = libraryTracks[static_cast<size_t>(idx)];
    const juce::File f(meta.filePath);
    if (f.existsAsFile())
        loadTrackFromFile(f);
    else
        trackStatusLabel.setText("Archivo no encontrado: " + meta.filePath, juce::dontSendNotification);
}

void PracticeComponent::refreshLibraryBox()
{
    libraryTracks = trackLibrary.listTracks();
    libraryBox.clear(juce::dontSendNotification);
    for (size_t i = 0; i < libraryTracks.size(); ++i)
        libraryBox.addItem(libraryTracks[i].title, static_cast<int>(i) + 1);
}

void PracticeComponent::handleToggleRecording()
{
    auto& rec = audioEngine.getSessionRecorder();
    if (rec.isRecording())
    {
        practice::RecordingTakeRecord finished;
        if (rec.stopRecording(finished))
        {
            ++recordingsThisSession;
            recStatusLabel.setText(
                "Toma guardada: " + finished.takeId + " (" + formatTimeMmSs(finished.durationSeconds)
                    + ", " + juce::String(finished.bitDepth) + "-bit)",
                juce::dontSendNotification);
            refreshTakesList();
        }
    }
    else
    {
        const auto mode = static_cast<practice::RecordingMode>(std::clamp(recModeBox.getSelectedId() - 1, 0, 2));
        const auto depth = (recDepthBox.getSelectedId() == 2)
                               ? practice::RecordingBitDepth::float32
                               : practice::RecordingBitDepth::pcm24;
        const double sr = (latestAudioTel.sampleRate > 0.0) ? latestAudioTel.sampleRate : 48000.0;
        juce::String err;
        if (!rec.startRecording(sr,
                                mode,
                                depth,
                                currentSceneName,
                                currentGuitarName,
                                audioEngine.getMetronome().getBpm(),
                                err))
        {
            recStatusLabel.setText("Error iniciando grabacion: " + err, juce::dontSendNotification);
        }
    }
}

void PracticeComponent::handleAddRecorderMarker()
{
    audioEngine.getSessionRecorder().addMarker("Marcador");
}

void PracticeComponent::handlePlaySelectedTake(bool playWet)
{
    const int row = takesListBox.getSelectedRow();
    if (row < 0 || row >= static_cast<int>(recordedTakes.size()))
        return;

    const auto& take = recordedTakes[static_cast<size_t>(row)];
    const juce::File target(playWet ? take.wetFilePath : take.diFilePath);
    if (target.existsAsFile())
    {
        loadTrackFromFile(target);
        audioEngine.getBackingTrackPlayer().setPlaying(true);
    }
}

void PracticeComponent::handleOpenRecordingsFolder()
{
    (void) appPaths.ensureUserDirectoriesExist();
    StandaloneLauncher::revealDirectoryInExplorer(appPaths.getRecordingsDir());
}

void PracticeComponent::refreshTakesList()
{
    recordedTakes = audioEngine.getSessionRecorder().listRecordedTakes();
    takesListBox.updateContent();
    takesModel.selectedRowsChanged(takesListBox.getSelectedRow());
}

void PracticeComponent::applySpeedTrainerConfig()
{
    practice::SpeedTrainerConfig cfg;
    cfg.enabled = speedTrainerToggle.getToggleState();
    cfg.startBpm = stStartSlider.getValue();
    cfg.targetBpm = stTargetSlider.getValue();
    cfg.stepBpm = stStepSlider.getValue();
    cfg.barsPerRound = static_cast<int>(stBarsSlider.getValue());
    audioEngine.getMetronome().setSpeedTrainerConfig(cfg);
}

void PracticeComponent::handleTogglePracticeSession()
{
    if (sessionTracker.isSessionActive())
    {
        practice::PracticeSessionRecord saved;
        if (sessionTracker.stopAndSaveSession(sessionNotesInput.getText().trim(), recordingsThisSession, saved))
        {
            recordingsThisSession = 0;
            sessionStartStopButton.setButtonText(juce::String::fromUTF8("Iniciar sesión"));
            sessionStartStopButton.setColour(juce::TextButton::buttonColourId, colors::kOkGreen.darker(0.35f));
            refreshPracticeSummary();
        }
    }
    else
    {
        recordingsThisSession = 0;
        sessionTracker.startSession(currentGuitarName,
                                    currentSceneName,
                                    audioEngine.getMetronome().getBpm(),
                                    sessionGoalInput.getText().trim());
        sessionStartStopButton.setButtonText(juce::String::fromUTF8("Finalizar sesión"));
        sessionStartStopButton.setColour(juce::TextButton::buttonColourId, colors::kErrorRed);
        refreshPracticeSummary();
    }
}

void PracticeComponent::refreshPracticeSummary()
{
    const auto sessions = sessionTracker.listSessions();
    const double totalSec = sessionTracker.getTotalPracticeSeconds();
    juce::String txt;
    if (sessionTracker.isSessionActive())
    {
        txt << juce::String::fromUTF8("Sesión activa: ") << formatTimeMmSs(sessionTracker.getElapsedSeconds())
            << " | Total acumulado: " << formatTimeMmSs(totalSec)
            << " (" << static_cast<int>(sessions.size()) << " sesiones)";
    }
    else
    {
        txt << "Historial real: " << static_cast<int>(sessions.size())
            << " sesiones | Tiempo total practicado: " << formatTimeMmSs(totalSec);
    }
    sessionSummaryLabel.setText(txt, juce::dontSendNotification);
}

void PracticeComponent::updateLiveState(const AudioTelemetrySnapshot& audioTel,
                                        const juce::String& activeSceneId,
                                        const juce::String& activeSceneName,
                                        const juce::String& guitarName)
{
    latestAudioTel = audioTel;
    currentSceneId = activeSceneId;
    currentSceneName = activeSceneName;
    currentGuitarName = guitarName;

    latestTrackTel = audioEngine.getBackingTrackTelemetry();
    latestRecTel = audioEngine.getRecorderTelemetry();

    playPauseButton.setButtonText(latestTrackTel.playing ? "Pausa" : "Play");
    playPauseButton.setEnabled(latestTrackTel.loaded);
    stopTrackButton.setEnabled(latestTrackTel.loaded);
    setAButton.setEnabled(latestTrackTel.loaded);
    setBButton.setEnabled(latestTrackTel.loaded);
    saveTrackButton.setEnabled(latestTrackTel.loaded);
    loadSceneButton.setEnabled(currentTrackMeta.associatedSceneId.isNotEmpty());

    if (latestTrackTel.loaded)
    {
        juce::String st;
        st << currentTrackMeta.title << "  |  "
           << formatTimeMmSs(latestTrackTel.positionSeconds) << " / " << formatTimeMmSs(latestTrackTel.durationSeconds);
        if (latestTrackTel.loopEnabled)
        {
            st << "  |  Bucle A-B: " << formatTimeMmSs(latestTrackTel.loopStartSeconds)
               << " - " << formatTimeMmSs(latestTrackTel.loopEndSeconds);
        }
        trackStatusLabel.setText(st, juce::dontSendNotification);
    }

    recordButton.setButtonText(latestRecTel.recording ? "Detener REC" : "Grabar");
    recordButton.setColour(juce::TextButton::buttonColourId,
                           latestRecTel.recording ? colors::kErrorRed : colors::kPanel);
    recMarkerButton.setEnabled(latestRecTel.recording);
    if (latestRecTel.recording)
    {
        recStatusLabel.setText(
            "GRABANDO " + formatTimeMmSs(latestRecTel.recordedSeconds)
                + " | Frames perdidos: " + juce::String(latestRecTel.droppedFrames),
            juce::dontSendNotification);
        recStatusLabel.setColour(juce::Label::textColourId, colors::kErrorRed);
    }
    else
    {
        recStatusLabel.setColour(juce::Label::textColourId, colors::kTextSecondary);
    }

    if (sessionTracker.isSessionActive())
        refreshPracticeSummary();

    repaint();
}

void PracticeComponent::mouseDown(const juce::MouseEvent& event)
{
    if (waveformBounds.contains(event.getPosition()) && latestTrackTel.loaded && latestTrackTel.durationSeconds > 0.0)
    {
        const double normX = std::clamp(
            static_cast<double>(event.x - waveformBounds.getX()) / static_cast<double>(std::max(1, waveformBounds.getWidth())),
            0.0,
            1.0);
        audioEngine.getBackingTrackPlayer().seekSeconds(normX * latestTrackTel.durationSeconds);
    }
}

void PracticeComponent::paint(juce::Graphics& g)
{
    g.fillAll(colors::kBackground);

    auto drawPanel = [&g](const juce::Rectangle<int>& r)
    {
        g.setColour(colors::kPanel);
        g.fillRoundedRectangle(r.toFloat(), 8.0f);
        g.setColour(colors::kPanelBorder);
        g.drawRoundedRectangle(r.toFloat(), 8.0f, 1.0f);
    };

    drawPanel(trackPanelBounds);
    drawPanel(recPanelBounds);
    drawPanel(practicePanelBounds);

    // Paint clickable waveform with A-B loop shading & playhead
    if (!waveformBounds.isEmpty())
    {
        g.setColour(colors::kBackground);
        g.fillRoundedRectangle(waveformBounds.toFloat(), 5.0f);
        g.setColour(colors::kPanelBorder);
        g.drawRoundedRectangle(waveformBounds.toFloat(), 5.0f, 1.0f);

        const auto& peaks = audioEngine.getBackingTrackPlayer().getWaveformPeaks();
        if (latestTrackTel.loaded && !peaks.empty() && latestTrackTel.durationSeconds > 0.0)
        {
            // Shaded A-B loop region
            if (latestTrackTel.loopEnabled && latestTrackTel.loopEndSeconds > latestTrackTel.loopStartSeconds)
            {
                const float xA = static_cast<float>(waveformBounds.getX())
                               + static_cast<float>(latestTrackTel.loopStartSeconds / latestTrackTel.durationSeconds)
                                     * static_cast<float>(waveformBounds.getWidth());
                const float xB = static_cast<float>(waveformBounds.getX())
                               + static_cast<float>(latestTrackTel.loopEndSeconds / latestTrackTel.durationSeconds)
                                     * static_cast<float>(waveformBounds.getWidth());
                g.setColour(colors::kAmber.withAlpha(0.18f));
                g.fillRect(xA, static_cast<float>(waveformBounds.getY() + 1),
                           std::max(2.0f, xB - xA), static_cast<float>(waveformBounds.getHeight() - 2));
            }

            const float midY = static_cast<float>(waveformBounds.getCentreY());
            const float halfH = static_cast<float>(waveformBounds.getHeight()) * 0.44f;
            const float binW = static_cast<float>(waveformBounds.getWidth()) / static_cast<float>(peaks.size());

            g.setColour(colors::kCopper.brighter(0.2f));
            for (size_t i = 0; i < peaks.size(); ++i)
            {
                const float h = std::max(1.5f, peaks[i] * halfH);
                const float x = static_cast<float>(waveformBounds.getX()) + static_cast<float>(i) * binW;
                g.drawVerticalLine(static_cast<int>(x), midY - h, midY + h);
            }

            // Live playhead
            const float playX = static_cast<float>(waveformBounds.getX())
                              + static_cast<float>(std::clamp(latestTrackTel.positionSeconds / latestTrackTel.durationSeconds, 0.0, 1.0))
                                    * static_cast<float>(waveformBounds.getWidth());
            g.setColour(colors::kAmber);
            g.drawLine(playX, static_cast<float>(waveformBounds.getY()),
                       playX, static_cast<float>(waveformBounds.getBottom()), 2.0f);
        }
        else
        {
            g.setColour(colors::kTextSecondary);
            g.setFont(juce::FontOptions(12.5f));
            g.drawText("Arrastra un archivo WAV/FLAC/OGG/MP3 aqui o pulsa 'Abrir pista...'",
                       waveformBounds, juce::Justification::centred);
        }
    }
}

void PracticeComponent::resized()
{
    auto b = getLocalBounds().reduced(12);

    // 1. Backing Track Panel
    trackPanelBounds = b.removeFromTop(196);
    {
        auto inner = trackPanelBounds.reduced(10);
        trackHeaderLabel.setBounds(inner.removeFromTop(20));
        inner.removeFromTop(6);

        auto topBtns = inner.removeFromTop(28);
        openTrackButton.setBounds(topBtns.removeFromLeft(110));
        topBtns.removeFromLeft(6);
        libraryBox.setBounds(topBtns.removeFromLeft(220));
        topBtns.removeFromLeft(6);
        saveTrackButton.setBounds(topBtns.removeFromLeft(145));
        topBtns.removeFromLeft(6);
        loadSceneButton.setBounds(topBtns.removeFromLeft(155));
        topBtns.removeFromLeft(8);
        trackStatusLabel.setBounds(topBtns);

        inner.removeFromTop(6);
        waveformBounds = inner.removeFromTop(62);
        inner.removeFromTop(6);

        auto transport = inner.removeFromTop(28);
        playPauseButton.setBounds(transport.removeFromLeft(68));
        transport.removeFromLeft(6);
        stopTrackButton.setBounds(transport.removeFromLeft(56));
        transport.removeFromLeft(6);
        setAButton.setBounds(transport.removeFromLeft(74));
        transport.removeFromLeft(4);
        setBButton.setBounds(transport.removeFromLeft(74));
        transport.removeFromLeft(6);
        loopToggle.setBounds(transport.removeFromLeft(90));
        transport.removeFromLeft(8);
        speedLabel.setBounds(transport.removeFromLeft(68));
        speedSlider.setBounds(transport.removeFromLeft(155));
        transport.removeFromLeft(8);
        trackVolLabel.setBounds(transport.removeFromLeft(34));
        trackVolSlider.setBounds(transport);
    }

    b.removeFromTop(10);

    // 2. Recorder Panel
    recPanelBounds = b.removeFromTop(185);
    {
        auto inner = recPanelBounds.reduced(10);
        recHeaderLabel.setBounds(inner.removeFromTop(20));
        inner.removeFromTop(6);

        auto recRow = inner.removeFromTop(28);
        recordButton.setBounds(recRow.removeFromLeft(105));
        recRow.removeFromLeft(6);
        recModeBox.setBounds(recRow.removeFromLeft(165));
        recRow.removeFromLeft(6);
        recDepthBox.setBounds(recRow.removeFromLeft(130));
        recRow.removeFromLeft(6);
        recMarkerButton.setBounds(recRow.removeFromLeft(92));
        recRow.removeFromLeft(8);
        recStatusLabel.setBounds(recRow);

        inner.removeFromTop(6);
        auto takeBtns = inner.removeFromBottom(26);
        playDiButton.setBounds(takeBtns.removeFromLeft(120));
        takeBtns.removeFromLeft(6);
        playWetButton.setBounds(takeBtns.removeFromLeft(125));
        takeBtns.removeFromLeft(6);
        openRecFolderButton.setBounds(takeBtns.removeFromLeft(150));

        inner.removeFromBottom(4);
        takesListBox.setBounds(inner);
    }

    b.removeFromTop(10);

    // 3. Speed Trainer & Practice Session Panel
    practicePanelBounds = b;
    {
        auto inner = practicePanelBounds.reduced(10);
        practiceHeaderLabel.setBounds(inner.removeFromTop(20));
        inner.removeFromTop(6);

        auto stRow = inner.removeFromTop(26);
        speedTrainerToggle.setBounds(stRow.removeFromLeft(118));
        stRow.removeFromLeft(6);
        stStartLabel.setBounds(stRow.removeFromLeft(44));
        stStartSlider.setBounds(stRow.removeFromLeft(120));
        stRow.removeFromLeft(8);
        stTargetLabel.setBounds(stRow.removeFromLeft(42));
        stTargetSlider.setBounds(stRow.removeFromLeft(120));
        stRow.removeFromLeft(8);
        stStepLabel.setBounds(stRow.removeFromLeft(46));
        stStepSlider.setBounds(stRow.removeFromLeft(110));
        stRow.removeFromLeft(8);
        stBarsLabel.setBounds(stRow.removeFromLeft(48));
        stBarsSlider.setBounds(stRow);

        inner.removeFromTop(8);
        auto sesRow = inner.removeFromTop(28);
        sessionStartStopButton.setBounds(sesRow.removeFromLeft(130));
        sesRow.removeFromLeft(8);
        sessionGoalInput.setBounds(sesRow.removeFromLeft(280));
        sesRow.removeFromLeft(8);
        sessionNotesInput.setBounds(sesRow);

        inner.removeFromTop(6);
        sessionSummaryLabel.setBounds(inner.removeFromTop(22));
    }
}
} // namespace omnitube::ui
