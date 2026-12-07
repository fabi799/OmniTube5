#include "ui/StudioAndTheoryComponent.h"
#include "tuner/TuningDefinitions.h"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <sstream>

namespace omnitube::ui
{
namespace
{
juce::String looperStateToText(advanced::LooperState s)
{
    switch (s)
    {
        case advanced::LooperState::empty:       return juce::String::fromUTF8("Vacío (listo para grabar)");
        case advanced::LooperState::armed:       return juce::String::fromUTF8("Armado (esperando tiempo 1 del compás...)");
        case advanced::LooperState::recording:   return "GRABANDO LOOP";
        case advanced::LooperState::playing:     return "REPRODUCIENDO";
        case advanced::LooperState::overdubbing: return "OVERDUB ACTIVO";
        case advanced::LooperState::stopped:     return "DETENIDO";
    }
    return "--";
}
} // namespace

void StudioAndTheoryComponent::FretboardCanvas::paint(juce::Graphics& g)
{
    auto b = getLocalBounds().reduced(4);
    g.fillAll(colors::kBackground);

    g.setColour(colors::kPanel);
    g.fillRoundedRectangle(b.toFloat(), 6.0f);
    g.setColour(colors::kPanelBorder);
    g.drawRoundedRectangle(b.toFloat(), 6.0f, 1.0f);

    const int nStr = std::clamp(numStrings, 4, 8);
    const int nFrets = std::clamp(maxFrets, 12, 24);
    const float padLeft = 34.0f;
    const float padRight = 14.0f;
    const float padTop = 18.0f;
    const float padBot = 24.0f;
    const float boardW = static_cast<float>(std::max(100, b.getWidth())) - padLeft - padRight;
    const float boardH = static_cast<float>(std::max(60, b.getHeight())) - padTop - padBot;
    const float fretW = boardW / static_cast<float>(nFrets);
    const float strGap = boardH / static_cast<float>(std::max(1, nStr - 1));

    auto fretCenterX = [&](int fret) -> float
    {
        if (!leftHanded)
        {
            if (fret == 0)
                return static_cast<float>(b.getX()) + padLeft * 0.5f;
            return static_cast<float>(b.getX()) + padLeft + (static_cast<float>(fret) - 0.5f) * fretW;
        }
        else
        {
            if (fret == 0)
                return static_cast<float>(b.getRight()) - padRight - 10.0f;
            return static_cast<float>(b.getX()) + padLeft + (static_cast<float>(nFrets - fret) + 0.5f) * fretW;
        }
    };

    // Draw fret wires & fret numbers
    g.setFont(juce::FontOptions(10.5f));
    for (int f = 0; f <= nFrets; ++f)
    {
        const float x = leftHanded
            ? (static_cast<float>(b.getX()) + padLeft + static_cast<float>(nFrets - f) * fretW)
            : (static_cast<float>(b.getX()) + padLeft + static_cast<float>(f) * fretW);
        g.setColour(f == 0 ? colors::kAmber : colors::kPanelBorder);
        g.drawLine(x, static_cast<float>(b.getY()) + padTop, x, static_cast<float>(b.getY()) + padTop + boardH,
                   f == 0 ? 3.0f : 1.0f);

        if (f > 0)
        {
            const float cx = fretCenterX(f);
            g.setColour(colors::kTextSecondary);
            g.drawText(juce::String(f), static_cast<int>(cx - 10), static_cast<int>(b.getY() + padTop + boardH + 4),
                       20, 14, juce::Justification::centred);
        }
    }

    // Draw strings (high string at top, low string at bottom — standard guitar tab/neck view)
    for (int s = 0; s < nStr; ++s)
    {
        const float y = static_cast<float>(b.getY()) + padTop + static_cast<float>(nStr - 1 - s) * strGap;
        const float thickness = 1.0f + static_cast<float>(nStr - 1 - s) * 0.25f;
        g.setColour(colors::kTextSecondary.withAlpha(0.55f));
        g.drawLine(static_cast<float>(b.getX()) + padLeft, y,
                   static_cast<float>(b.getX()) + padLeft + boardW, y, thickness);
    }

    // Draw selected notes / intervals
    g.setFont(juce::FontOptions(11.0f, juce::Font::bold));
    for (const auto& note : grid)
    {
        if (!note.isSelected || note.fret > nFrets || note.stringIndex >= nStr)
            continue;

        const float cx = fretCenterX(note.fret);
        const float cy = static_cast<float>(b.getY()) + padTop + static_cast<float>(nStr - 1 - note.stringIndex) * strGap;
        const float r = 9.5f;

        g.setColour(note.isRoot ? colors::kAmber : colors::kOkGreen);
        g.fillEllipse(cx - r, cy - r, r * 2.0f, r * 2.0f);
        g.setColour(colors::kBackground);
        g.drawText(showIntervals ? note.intervalName : note.noteName,
                   static_cast<int>(cx - r), static_cast<int>(cy - r),
                   static_cast<int>(r * 2.0f), static_cast<int>(r * 2.0f),
                   juce::Justification::centred);
    }
}

StudioAndTheoryComponent::StudioAndTheoryComponent(const AppPaths& paths, AudioEngine& engine)
    : appPaths(paths),
      audioEngine(engine),
      favoritesStore(paths)
{
    // --- Sub-tab 1: Looper & Reamping ---
    looperHeaderLabel.setText(
        juce::String::fromUTF8("Looper estéreo sincronizado al compás (graba Wet limpio, post-AmpliTube, con Undo y exportación WAV)"),
        juce::dontSendNotification);
    looperHeaderLabel.setFont(juce::FontOptions(14.0f, juce::Font::bold));
    looperHeaderLabel.setColour(juce::Label::textColourId, colors::kAmber);
    looperReampTab.addAndMakeVisible(looperHeaderLabel);

    looperRecPlayButton.setButtonText("REC / PLAY / OVERDUB");
    looperRecPlayButton.onClick = [this] { audioEngine.getLooper().triggerRecordOrPlay(); };
    looperReampTab.addAndMakeVisible(looperRecPlayButton);

    looperStopButton.setButtonText("Stop");
    looperStopButton.onClick = [this] { audioEngine.getLooper().stop(); };
    looperReampTab.addAndMakeVisible(looperStopButton);

    looperUndoButton.setButtonText("Undo overdub");
    looperUndoButton.onClick = [this] { audioEngine.getLooper().undoLastOverdub(); };
    looperReampTab.addAndMakeVisible(looperUndoButton);

    looperClearButton.setButtonText("Limpiar");
    looperClearButton.onClick = [this] { audioEngine.getLooper().clear(); };
    looperReampTab.addAndMakeVisible(looperClearButton);

    looperMuteToggle.setButtonText("Mute Loop");
    looperMuteToggle.onClick = [this] { audioEngine.getLooper().setMuted(looperMuteToggle.getToggleState()); };
    looperReampTab.addAndMakeVisible(looperMuteToggle);

    looperSyncToggle.setButtonText(juce::String::fromUTF8("Sync compás"));
    looperSyncToggle.onClick = [this] { audioEngine.getLooper().setBarSyncEnabled(looperSyncToggle.getToggleState()); };
    looperReampTab.addAndMakeVisible(looperSyncToggle);

    looperVolLabel.setText("Vol:", juce::dontSendNotification);
    looperVolLabel.setColour(juce::Label::textColourId, colors::kTextSecondary);
    looperReampTab.addAndMakeVisible(looperVolLabel);

    looperVolSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    looperVolSlider.setRange(0.0, 1.0, 0.01);
    looperVolSlider.setValue(0.80, juce::dontSendNotification);
    looperVolSlider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 48, 22);
    looperVolSlider.onValueChange = [this]
    {
        audioEngine.getLooper().setVolumeLinear(static_cast<float>(looperVolSlider.getValue()));
    };
    looperReampTab.addAndMakeVisible(looperVolSlider);

    looperExportButton.setButtonText("Exportar WAV...");
    looperExportButton.onClick = [this] { handleExportLoopWav(); };
    looperReampTab.addAndMakeVisible(looperExportButton);

    looperStatusLabel.setFont(juce::FontOptions(13.0f, juce::Font::bold));
    looperStatusLabel.setColour(juce::Label::textColourId, colors::kTextPrimary);
    looperReampTab.addAndMakeVisible(looperStatusLabel);

    // Reamping
    reampHeaderLabel.setText(
        juce::String::fromUTF8("Reamping no destructivo (pasa una toma DI por AmpliTube 5 con otra escena conservando intacto el DI original)"),
        juce::dontSendNotification);
    reampHeaderLabel.setFont(juce::FontOptions(14.0f, juce::Font::bold));
    reampHeaderLabel.setColour(juce::Label::textColourId, colors::kCopper);
    looperReampTab.addAndMakeVisible(reampHeaderLabel);

    reampTakeBox.setTextWhenNothingSelected("Selecciona una toma DI grabada...");
    looperReampTab.addAndMakeVisible(reampTakeBox);

    reampRefreshButton.setButtonText("Refrescar tomas");
    reampRefreshButton.onClick = [this] { refreshReampTakesBox(); };
    looperReampTab.addAndMakeVisible(reampRefreshButton);

    reampRunButton.setButtonText("Reampear con AmpliTube activo");
    reampRunButton.onClick = [this] { handleRunOfflineReamp(); };
    looperReampTab.addAndMakeVisible(reampRunButton);

    reampPlayResultButton.setButtonText("Escuchar resultado");
    reampPlayResultButton.onClick = [this] { handlePlayLastReamp(); };
    reampPlayResultButton.setEnabled(false);
    looperReampTab.addAndMakeVisible(reampPlayResultButton);

    reampStatusLabel.setText("Carga AmpliTube 5 VST3 con la escena deseada y selecciona una toma DI.", juce::dontSendNotification);
    reampStatusLabel.setFont(juce::FontOptions(12.5f));
    reampStatusLabel.setColour(juce::Label::textColourId, colors::kTextSecondary);
    looperReampTab.addAndMakeVisible(reampStatusLabel);

    // --- Sub-tab 2: MIDI & Expression ---
    midiHeaderLabel.setText(
        juce::String::fromUTF8("Controlador MIDI, MIDI Learn y reenvío lock-free a AmpliTube 5 VST3"),
        juce::dontSendNotification);
    midiHeaderLabel.setFont(juce::FontOptions(14.0f, juce::Font::bold));
    midiHeaderLabel.setColour(juce::Label::textColourId, colors::kAmber);
    midiExprTab.addAndMakeVisible(midiHeaderLabel);

    midiDeviceBox.setTextWhenNothingSelected("Selecciona entrada MIDI...");
    midiDeviceBox.onChange = [this]
    {
        const int idx = midiDeviceBox.getSelectedId() - 1;
        if (idx >= 0 && idx < midiDevices.size())
        {
            if (audioEngine.getMidiController().openMidiInputByIdentifier(midiDevices[idx].identifier))
                midiStatusLabel.setText("MIDI conectado: " + midiDevices[idx].name, juce::dontSendNotification);
        }
    };
    midiExprTab.addAndMakeVisible(midiDeviceBox);

    midiRefreshButton.setButtonText("Refrescar MIDI");
    midiRefreshButton.onClick = [this] { refreshMidiDevicesBox(); };
    midiExprTab.addAndMakeVisible(midiRefreshButton);

    learnMuteButton.setButtonText("Learn Mute");
    learnMuteButton.onClick = [this] { audioEngine.getMidiController().armMidiLearn(advanced::MidiAction::toggleMute); };
    midiExprTab.addAndMakeVisible(learnMuteButton);

    learnBypassButton.setButtonText("Learn Bypass");
    learnBypassButton.onClick = [this] { audioEngine.getMidiController().armMidiLearn(advanced::MidiAction::toggleBypass); };
    midiExprTab.addAndMakeVisible(learnBypassButton);

    learnLooperButton.setButtonText("Learn Looper");
    learnLooperButton.onClick = [this] { audioEngine.getMidiController().armMidiLearn(advanced::MidiAction::looperRecPlay); };
    midiExprTab.addAndMakeVisible(learnLooperButton);

    learnMetroButton.setButtonText(juce::String::fromUTF8("Learn Metrónomo"));
    learnMetroButton.onClick = [this] { audioEngine.getMidiController().armMidiLearn(advanced::MidiAction::toggleMetronome); };
    midiExprTab.addAndMakeVisible(learnMetroButton);

    clearBindingsButton.setButtonText("Limpiar mapeos");
    clearBindingsButton.onClick = [this]
    {
        audioEngine.getMidiController().clearBindings();
        refreshMidiBindingsBox();
    };
    midiExprTab.addAndMakeVisible(clearBindingsButton);

    midiStatusLabel.setFont(juce::FontOptions(12.5f));
    midiStatusLabel.setColour(juce::Label::textColourId, colors::kTextSecondary);
    midiExprTab.addAndMakeVisible(midiStatusLabel);

    midiBindingsBox.setMultiLine(true);
    midiBindingsBox.setReadOnly(true);
    midiBindingsBox.setFont(juce::FontOptions(12.5f));
    midiExprTab.addAndMakeVisible(midiBindingsBox);

    exprHeaderLabel.setText(
        juce::String::fromUTF8("Análisis en vivo de Bends y Vibrato (desde OmniTune)"),
        juce::dontSendNotification);
    exprHeaderLabel.setFont(juce::FontOptions(14.0f, juce::Font::bold));
    exprHeaderLabel.setColour(juce::Label::textColourId, colors::kOkGreen);
    midiExprTab.addAndMakeVisible(exprHeaderLabel);

    bendTargetBox.addItem("Bend +1/2 tono (+100 ct)", 1);
    bendTargetBox.addItem("Bend +1 tono (+200 ct)", 2);
    bendTargetBox.addItem("Bend +1.5 tonos (+300 ct)", 3);
    bendTargetBox.setSelectedId(2, juce::dontSendNotification);
    midiExprTab.addAndMakeVisible(bendTargetBox);

    resetBendButton.setButtonText("Reiniciar bend");
    resetBendButton.onClick = [this] { recentPitchHz.clear(); bendBaseHz = 0.0; };
    midiExprTab.addAndMakeVisible(resetBendButton);

    bendReadoutLabel.setFont(juce::FontOptions(13.0f));
    bendReadoutLabel.setColour(juce::Label::textColourId, colors::kTextPrimary);
    bendReadoutLabel.setText("Toca una nota base y realiza el bend/vibrato para analizar precision y frecuencia.", juce::dontSendNotification);
    midiExprTab.addAndMakeVisible(bendReadoutLabel);

    // --- Sub-tab 3: Interactive Fretboard & Theory (§16) ---
    const auto& tunings = tuner::getBuiltInTunings();
    for (size_t i = 0; i < tunings.size(); ++i)
        theoryTuningBox.addItem(tunings[i].name + " (" + tunings[i].instrument + ")", static_cast<int>(i) + 1);
    theoryTuningBox.setSelectedId(1, juce::dontSendNotification);
    theoryTuningBox.onChange = [this] { rebuildTheoryView(); };
    theoryTab.addAndMakeVisible(theoryTuningBox);

    for (int pc = 0; pc < 12; ++pc)
        theoryRootBox.addItem(advanced::getPitchClassName(pc), pc + 1);
    theoryRootBox.setSelectedId(10, juce::dontSendNotification); // A
    theoryRootBox.onChange = [this] { rebuildTheoryView(); };
    theoryTab.addAndMakeVisible(theoryRootBox);

    theoryModeBox.addItem("Escalas / Modos", 1);
    theoryModeBox.addItem("Acordes / Arpegios", 2);
    theoryModeBox.setSelectedId(1, juce::dontSendNotification);
    theoryModeBox.onChange = [this]
    {
        theoryItemBox.clear(juce::dontSendNotification);
        if (theoryModeBox.getSelectedId() == 1)
        {
            const auto& scales = advanced::getScaleDefinitions();
            for (size_t i = 0; i < scales.size(); ++i)
                theoryItemBox.addItem(scales[i].name, static_cast<int>(i) + 1);
            theoryItemBox.setSelectedId(4, juce::dontSendNotification); // Pentatonica Menor
        }
        else
        {
            const auto& chords = advanced::getChordDefinitions();
            for (size_t i = 0; i < chords.size(); ++i)
                theoryItemBox.addItem(chords[i].name, static_cast<int>(i) + 1);
            theoryItemBox.setSelectedId(1, juce::dontSendNotification);
        }
        rebuildTheoryView();
    };
    theoryTab.addAndMakeVisible(theoryModeBox);

    const auto& scales = advanced::getScaleDefinitions();
    for (size_t i = 0; i < scales.size(); ++i)
        theoryItemBox.addItem(scales[i].name, static_cast<int>(i) + 1);
    theoryItemBox.setSelectedId(4, juce::dontSendNotification);
    theoryItemBox.onChange = [this] { rebuildTheoryView(); };
    theoryTab.addAndMakeVisible(theoryItemBox);

    theoryCagedBox.addItem(juce::String::fromUTF8("Todo el mástil (0-15)"), 1);
    theoryCagedBox.addItem("CAGED Pos 1 (0-4)", 2);
    theoryCagedBox.addItem("CAGED Pos 2 (3-7)", 3);
    theoryCagedBox.addItem("CAGED Pos 3 (5-9)", 4);
    theoryCagedBox.addItem("CAGED Pos 4 (7-11)", 5);
    theoryCagedBox.addItem("CAGED Pos 5 (10-14)", 6);
    theoryCagedBox.setSelectedId(1, juce::dontSendNotification);
    theoryCagedBox.onChange = [this] { rebuildTheoryView(); };
    theoryTab.addAndMakeVisible(theoryCagedBox);

    leftHandedToggle.setButtonText("Modo zurdo");
    leftHandedToggle.onClick = [this] { rebuildTheoryView(); };
    theoryTab.addAndMakeVisible(leftHandedToggle);

    intervalsToggle.setButtonText("Ver intervalos");
    intervalsToggle.onClick = [this] { rebuildTheoryView(); };
    theoryTab.addAndMakeVisible(intervalsToggle);

    favoriteToggleButton.setButtonText("Favorito");
    favoriteToggleButton.onClick = [this]
    {
        const juce::String key = theoryRootBox.getText() + " " + theoryItemBox.getText();
        (void) favoritesStore.toggleFavorite(key);
        rebuildTheoryView();
    };
    theoryTab.addAndMakeVisible(favoriteToggleButton);

    earTrainingButton.setButtonText(juce::String::fromUTF8("Oír tónica (seguro)"));
    earTrainingButton.onClick = [this] { handlePlayEarTrainingInterval(); };
    theoryTab.addAndMakeVisible(earTrainingButton);

    theoryTab.addAndMakeVisible(fretboardCanvas);

    voicingsBox.setMultiLine(true);
    voicingsBox.setReadOnly(true);
    voicingsBox.setFont(juce::FontOptions(12.5f));
    theoryTab.addAndMakeVisible(voicingsBox);

    subTabs.setTabBarDepth(28);
    subTabs.addTab("Looper y Reamping", colors::kBackground, &looperReampTab, false);
    subTabs.addTab(juce::String::fromUTF8("MIDI y Expresión"), colors::kBackground, &midiExprTab, false);
    subTabs.addTab(juce::String::fromUTF8("Mástil y Teoría"), colors::kBackground, &theoryTab, false);
    addAndMakeVisible(subTabs);

    refreshReampTakesBox();
    refreshMidiDevicesBox();
    refreshMidiBindingsBox();
    rebuildTheoryView();
}

void StudioAndTheoryComponent::handleExportLoopWav()
{
    activeChooser = std::make_unique<juce::FileChooser>(
        "Exportar loop a WAV 24-bit",
        appPaths.getRecordingsDir().getChildFile("omnitube_loop.wav"),
        "*.wav");

    activeChooser->launchAsync(
        juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles,
        [this](const juce::FileChooser& chooser)
        {
            const auto dest = chooser.getResult();
            if (dest != juce::File())
            {
                juce::String err;
                const auto tel = audioEngine.getTelemetrySnapshot();
                if (audioEngine.getLooper().exportLoopToWav(dest, tel.sampleRate > 0.0 ? tel.sampleRate : 48000.0, err))
                    looperStatusLabel.setText("Loop exportado: " + dest.getFileName(), juce::dontSendNotification);
                else
                    looperStatusLabel.setText("Error exportando loop: " + err, juce::dontSendNotification);
            }
            activeChooser.reset();
        });
}

void StudioAndTheoryComponent::refreshReampTakesBox()
{
    diTakes.clear();
    reampTakeBox.clear(juce::dontSendNotification);
    for (const auto& t : audioEngine.getSessionRecorder().listRecordedTakes())
    {
        if (t.diFilePath.isNotEmpty() && juce::File(t.diFilePath).existsAsFile())
        {
            diTakes.push_back(t);
            reampTakeBox.addItem(t.takeId + " (" + t.sceneName + ")", static_cast<int>(diTakes.size()));
        }
    }
    if (!diTakes.empty())
        reampTakeBox.setSelectedId(1, juce::dontSendNotification);
}

void StudioAndTheoryComponent::handleRunOfflineReamp()
{
    const int idx = reampTakeBox.getSelectedId() - 1;
    if (idx < 0 || idx >= static_cast<int>(diTakes.size()))
    {
        reampStatusLabel.setText("Selecciona primero una toma DI grabada.", juce::dontSendNotification);
        return;
    }

    const juce::File srcDi(diTakes[static_cast<size_t>(idx)].diFilePath);
    const juce::File destWet = srcDi.getParentDirectory().getChildFile(
        "reamp_" + juce::Time::getCurrentTime().formatted("%H%M%S") + ".wav");

    juce::String err;
    if (audioEngine.reampDiFileOffline(srcDi, destWet, err))
    {
        lastReampedFile = destWet;
        reampPlayResultButton.setEnabled(true);
        reampStatusLabel.setText(
            "Reamping completado (DI original intacto): " + destWet.getFileName(),
            juce::dontSendNotification);
    }
    else
    {
        reampStatusLabel.setText("Error en reamping: " + err, juce::dontSendNotification);
    }
}

void StudioAndTheoryComponent::handlePlayLastReamp()
{
    if (!lastReampedFile.existsAsFile())
        return;

    juce::String err;
    if (audioEngine.loadBackingTrackFile(lastReampedFile, err))
        audioEngine.getBackingTrackPlayer().setPlaying(true);
}

void StudioAndTheoryComponent::refreshMidiDevicesBox()
{
    midiDevices = advanced::MidiControllerManager::getAvailableMidiInputDevices();
    midiDeviceBox.clear(juce::dontSendNotification);
    for (int i = 0; i < midiDevices.size(); ++i)
        midiDeviceBox.addItem(midiDevices[i].name, i + 1);
    if (midiDevices.isEmpty())
        midiStatusLabel.setText("No se detectan entradas MIDI conectadas actualmente.", juce::dontSendNotification);
}

void StudioAndTheoryComponent::refreshMidiBindingsBox()
{
    const auto list = audioEngine.getMidiController().listBindings();
    juce::String txt;
    if (list.empty())
    {
        txt = "Sin mapeos MIDI guardados. Pulsa cualquier boton 'Learn ...' y acciona tu pedalera/controlador.";
    }
    else
    {
        for (const auto& b : list)
        {
            txt << (b.isProgramChange ? "PC #" : "CC #") << b.number
                << " (Ch " << b.channel << ") -> "
                << advanced::MidiControllerManager::actionToDisplayName(b.action, b.sceneSlot) << "\n";
        }
    }
    if (midiBindingsBox.getText() != txt)
        midiBindingsBox.setText(txt, false);
}

void StudioAndTheoryComponent::rebuildTheoryView()
{
    const auto& tunings = tuner::getBuiltInTunings();
    const size_t tIdx = static_cast<size_t>(std::clamp(theoryTuningBox.getSelectedId() - 1, 0, static_cast<int>(tunings.size()) - 1));
    const auto& tuning = tunings[tIdx];
    const int rootPc = std::clamp(theoryRootBox.getSelectedId() - 1, 0, 11);

    int minF = 0, maxF = 15;
    switch (theoryCagedBox.getSelectedId())
    {
        case 2: minF = 0; maxF = 4; break;
        case 3: minF = 3; maxF = 7; break;
        case 4: minF = 5; maxF = 9; break;
        case 5: minF = 7; maxF = 11; break;
        case 6: minF = 10; maxF = 14; break;
        default: minF = 0; maxF = 15; break;
    }

    std::vector<int> intervals;
    juce::String voicingText;

    if (theoryModeBox.getSelectedId() == 1)
    {
        const auto& scales = advanced::getScaleDefinitions();
        const size_t sIdx = static_cast<size_t>(std::clamp(theoryItemBox.getSelectedId() - 1, 0, static_cast<int>(scales.size()) - 1));
        intervals = scales[sIdx].intervals;
        voicingText << "Escala: " << advanced::getPitchClassName(rootPc) << " " << scales[sIdx].name
                    << " | Afinacion: " << tuning.name << "\nIntervalos: ";
        for (int iv : intervals)
            voicingText << advanced::getIntervalLabel(iv) << " (" << advanced::getPitchClassName(rootPc + iv) << ")  ";
    }
    else
    {
        const auto& chords = advanced::getChordDefinitions();
        const size_t cIdx = static_cast<size_t>(std::clamp(theoryItemBox.getSelectedId() - 1, 0, static_cast<int>(chords.size()) - 1));
        intervals = chords[cIdx].intervals;
        const auto voicings = advanced::generateValidChordVoicings(tuning, rootPc, chords[cIdx]);
        voicingText << "Digitaciones validadas (" << advanced::getPitchClassName(rootPc) << " " << chords[cIdx].name << "):\n";
        for (const auto& v : voicings)
        {
            voicingText << "  [" << v.inversionLabel << "] Trastes (grave->aguda): ";
            for (int f : v.frets)
                voicingText << (f < 0 ? "x " : (juce::String(f) + " "));
            voicingText << "\n";
        }
    }

    const juce::String favKey = theoryRootBox.getText() + " " + theoryItemBox.getText();
    favoriteToggleButton.setButtonText(favoritesStore.isFavorite(favKey) ? "[*] Favorito" : "Favorito");

    fretboardCanvas.numStrings = static_cast<int>(tuning.strings.size());
    fretboardCanvas.maxFrets = 15;
    fretboardCanvas.leftHanded = leftHandedToggle.getToggleState();
    fretboardCanvas.showIntervals = intervalsToggle.getToggleState();
    fretboardCanvas.grid = advanced::computeFretboardGrid(tuning, rootPc, intervals, 15, minF, maxF);
    fretboardCanvas.repaint();
    voicingsBox.setText(voicingText, false);
}

void StudioAndTheoryComponent::handlePlayEarTrainingInterval()
{
    const int rootPc = std::clamp(theoryRootBox.getSelectedId() - 1, 0, 11);
    const int midi = 48 + rootPc; // C3..B3
    const double hz = 440.0 * std::pow(2.0, static_cast<double>(midi - 69) / 12.0);
    const bool enable = !audioEngine.isReferenceToneEnabled();
    audioEngine.setReferenceTone(enable, hz, 0.08f);
    earTrainingButton.setButtonText(enable ? "Detener tono" : juce::String::fromUTF8("Oír tónica (seguro)"));
}

void StudioAndTheoryComponent::updateLiveState(const AudioTelemetrySnapshot&,
                                               const tuner::TunerReading& tunerReading)
{
    const auto lTel = audioEngine.getLooperTelemetry();
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(1);
    oss << looperStateToText(lTel.state).toStdString()
        << "  |  Pos: " << lTel.positionSeconds << "s / " << lTel.loopLengthSeconds << "s"
        << (lTel.muted ? "  [MUTE]" : "");
    looperStatusLabel.setText(juce::String(oss.str()), juce::dontSendNotification);
    looperUndoButton.setEnabled(lTel.canUndo);
    looperExportButton.setEnabled(lTel.loopLengthSeconds > 0.05);

    auto& midi = audioEngine.getMidiController();
    midiStatusLabel.setText(
        midi.isMidiLearnArmed()
            ? juce::String::fromUTF8("MIDI LEARN ACTIVO: pulsa un pedal o control CC/PC ahora...")
            : ("Actividad MIDI: " + midi.getLastMidiActivitySummary()),
        juce::dontSendNotification);
    refreshMidiBindingsBox();

    // Feed live Bend & Vibrato tracker
    if (tunerReading.hasPitch && tunerReading.measuredHz > 30.0)
    {
        if (bendBaseHz <= 0.0)
            bendBaseHz = tunerReading.measuredHz;
        recentPitchHz.push_back(tunerReading.measuredHz);
        while (recentPitchHz.size() > 90)
            recentPitchHz.erase(recentPitchHz.begin());

        const double targetCents = (bendTargetBox.getSelectedId() == 1) ? 100.0
                                 : ((bendTargetBox.getSelectedId() == 3) ? 300.0 : 200.0);
        const auto bv = advanced::analyzeBendAndVibrato(recentPitchHz, bendBaseHz, targetCents, 1.0 / 30.0);
        if (bv.valid)
        {
            std::ostringstream boss;
            boss << std::fixed << std::setprecision(1)
                 << "Pico bend: +" << bv.peakBendCents << " ct (error "
                 << (bv.bendErrorCents >= 0.0 ? "+" : "") << bv.bendErrorCents << " ct) | "
                 << "Estabilidad: " << bv.stabilityStdCents << " ct | "
                 << "Vibrato: " << bv.vibratoRateHz << " Hz, " << bv.vibratoDepthCents << " ct";
            bendReadoutLabel.setText(juce::String(boss.str()), juce::dontSendNotification);
        }
    }
}

void StudioAndTheoryComponent::paint(juce::Graphics& g)
{
    g.fillAll(colors::kBackground);
}

void StudioAndTheoryComponent::layoutLooperReampTab()
{
    auto b = looperReampTab.getLocalBounds().reduced(14);
    looperHeaderLabel.setBounds(b.removeFromTop(22));
    b.removeFromTop(8);

    auto row1 = b.removeFromTop(32);
    looperRecPlayButton.setBounds(row1.removeFromLeft(185));
    row1.removeFromLeft(6);
    looperStopButton.setBounds(row1.removeFromLeft(68));
    row1.removeFromLeft(6);
    looperUndoButton.setBounds(row1.removeFromLeft(110));
    row1.removeFromLeft(6);
    looperClearButton.setBounds(row1.removeFromLeft(80));
    row1.removeFromLeft(8);
    looperMuteToggle.setBounds(row1.removeFromLeft(95));
    looperSyncToggle.setBounds(row1.removeFromLeft(110));
    looperExportButton.setBounds(row1);

    b.removeFromTop(8);
    auto row2 = b.removeFromTop(26);
    looperVolLabel.setBounds(row2.removeFromLeft(36));
    looperVolSlider.setBounds(row2.removeFromLeft(220));
    row2.removeFromLeft(14);
    looperStatusLabel.setBounds(row2);

    b.removeFromTop(26);
    reampHeaderLabel.setBounds(b.removeFromTop(22));
    b.removeFromTop(8);
    auto rRow = b.removeFromTop(30);
    reampTakeBox.setBounds(rRow.removeFromLeft(280));
    rRow.removeFromLeft(6);
    reampRefreshButton.setBounds(rRow.removeFromLeft(125));
    rRow.removeFromLeft(6);
    reampRunButton.setBounds(rRow.removeFromLeft(220));
    rRow.removeFromLeft(6);
    reampPlayResultButton.setBounds(rRow);

    b.removeFromTop(8);
    reampStatusLabel.setBounds(b.removeFromTop(24));
}

void StudioAndTheoryComponent::layoutMidiExprTab()
{
    auto b = midiExprTab.getLocalBounds().reduced(14);
    midiHeaderLabel.setBounds(b.removeFromTop(22));
    b.removeFromTop(8);

    auto mRow = b.removeFromTop(28);
    midiDeviceBox.setBounds(mRow.removeFromLeft(260));
    mRow.removeFromLeft(6);
    midiRefreshButton.setBounds(mRow.removeFromLeft(115));
    mRow.removeFromLeft(10);
    midiStatusLabel.setBounds(mRow);

    b.removeFromTop(8);
    auto lRow = b.removeFromTop(28);
    learnMuteButton.setBounds(lRow.removeFromLeft(105));
    lRow.removeFromLeft(6);
    learnBypassButton.setBounds(lRow.removeFromLeft(115));
    lRow.removeFromLeft(6);
    learnLooperButton.setBounds(lRow.removeFromLeft(115));
    lRow.removeFromLeft(6);
    learnMetroButton.setBounds(lRow.removeFromLeft(130));
    lRow.removeFromLeft(6);
    clearBindingsButton.setBounds(lRow.removeFromLeft(125));

    b.removeFromTop(8);
    midiBindingsBox.setBounds(b.removeFromTop(140));

    b.removeFromTop(16);
    exprHeaderLabel.setBounds(b.removeFromTop(22));
    b.removeFromTop(8);
    auto eRow = b.removeFromTop(28);
    bendTargetBox.setBounds(eRow.removeFromLeft(210));
    eRow.removeFromLeft(8);
    resetBendButton.setBounds(eRow.removeFromLeft(120));
    eRow.removeFromLeft(10);
    bendReadoutLabel.setBounds(eRow);
}

void StudioAndTheoryComponent::layoutTheoryTab()
{
    auto b = theoryTab.getLocalBounds().reduced(10);
    auto top1 = b.removeFromTop(28);
    theoryTuningBox.setBounds(top1.removeFromLeft(215));
    top1.removeFromLeft(6);
    theoryRootBox.setBounds(top1.removeFromLeft(65));
    top1.removeFromLeft(6);
    theoryModeBox.setBounds(top1.removeFromLeft(140));
    top1.removeFromLeft(6);
    theoryItemBox.setBounds(top1.removeFromLeft(195));
    top1.removeFromLeft(6);
    theoryCagedBox.setBounds(top1);

    b.removeFromTop(6);
    auto top2 = b.removeFromTop(26);
    leftHandedToggle.setBounds(top2.removeFromLeft(110));
    intervalsToggle.setBounds(top2.removeFromLeft(120));
    favoriteToggleButton.setBounds(top2.removeFromLeft(105));
    top2.removeFromLeft(8);
    earTrainingButton.setBounds(top2.removeFromLeft(155));

    b.removeFromTop(6);
    fretboardCanvas.setBounds(b.removeFromTop(210));
    b.removeFromTop(6);
    voicingsBox.setBounds(b);
}

void StudioAndTheoryComponent::resized()
{
    subTabs.setBounds(getLocalBounds());
    layoutLooperReampTab();
    layoutMidiExprTab();
    layoutTheoryTab();
}
} // namespace omnitube::ui
