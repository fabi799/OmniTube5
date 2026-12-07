#include "ui/ToneLabComponent.h"
#include "tuner/TuningDefinitions.h"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <sstream>

namespace omnitube::ui
{
namespace
{
float mapFreqToX(float freqHz, float left, float width, bool logScale)
{
    const float f = std::clamp(freqHz, 20.0f, 20000.0f);
    float norm = 0.0f;
    if (logScale)
    {
        const float minLog = std::log10(20.0f);
        const float maxLog = std::log10(20000.0f);
        norm = (std::log10(f) - minLog) / (maxLog - minLog);
    }
    else
    {
        norm = (f - 20.0f) / (20000.0f - 20.0f);
    }
    return left + std::clamp(norm, 0.0f, 1.0f) * width;
}

float mapDbToY(float db, float top, float height)
{
    const float clamped = std::clamp(db, -100.0f, 0.0f);
    const float norm = (clamped - (-100.0f)) / 100.0f;
    return top + (1.0f - norm) * height;
}
} // namespace

void ToneLabComponent::SpectrumAndScopeCanvas::paint(juce::Graphics& g)
{
    auto b = getLocalBounds();
    g.fillAll(colors::kBackground);

    auto fftArea = b.removeFromTop(static_cast<int>(b.getHeight() * 0.62f)).reduced(2);
    auto bottomRow = b.reduced(2);
    auto scopeArea = bottomRow.removeFromLeft(bottomRow.getWidth() / 2).reduced(2);
    auto spectroArea = bottomRow.reduced(2);

    // --- 1. FFT Spectrum (FabFilter / iZotope calibrated Slate & Copper styling) ---
    g.setColour(ds::color::kBgInset);
    g.fillRoundedRectangle(fftArea.toFloat(), ds::metrics::kRadius);
    g.setColour(ds::color::kBorder);
    g.drawRoundedRectangle(fftArea.toFloat().reduced(0.5f), ds::metrics::kRadius, 1.0f);

    const float fLeft = static_cast<float>(fftArea.getX() + 42);
    const float fTop = static_cast<float>(fftArea.getY() + 14);
    const float fW = static_cast<float>(std::max(10, fftArea.getWidth() - 52));
    const float fH = static_cast<float>(std::max(10, fftArea.getHeight() - 32));

    // Calibrated dBFS & Hz gridlines
    g.setFont(ds::monoFont(10.0f, false));
    for (int db : { 0, -20, -40, -60, -80, -100 })
    {
        const float y = mapDbToY(static_cast<float>(db), fTop, fH);
        g.setColour(ds::color::kBorderSubtle);
        g.drawHorizontalLine(static_cast<int>(y), fLeft, fLeft + fW);
        g.setColour(ds::color::kTextMuted);
        g.drawText(juce::String(db) + " dB", fftArea.getX() + 2, static_cast<int>(y - 6), 38, 12, juce::Justification::centredRight);
    }
    for (float hz : { 50.0f, 100.0f, 250.0f, 500.0f, 1000.0f, 2500.0f, 5000.0f, 10000.0f })
    {
        const float x = mapFreqToX(hz, fLeft, fW, logScale);
        g.setColour(ds::color::kBorderSubtle);
        g.drawVerticalLine(static_cast<int>(x), fTop, fTop + fH);
        g.setColour(ds::color::kTextMuted);
        const juce::String lbl = (hz >= 1000.0f) ? (juce::String(hz / 1000.0f, 1) + "kHz") : (juce::String(static_cast<int>(hz)) + "Hz");
        g.drawText(lbl, static_cast<int>(x - 22), static_cast<int>(fTop + fH + 3), 44, 12, juce::Justification::centred);
    }

    // Legend & empty-state guard (§10.8)
    g.setFont(ds::monoFont(10.5f, true));
    g.setColour(ds::color::kTextSecondary);
    g.drawText("FFT ESPECTRO (dBFS / Hz)  |  DI [Verde]  Wet [Cobre]",
               fftArea.reduced(10, 2).withHeight(14), juce::Justification::topRight);

    const bool hasAnyCurve = (showDi && !diSpec.frequenciesHz.empty())
                          || (showWet && !wetSpec.frequenciesHz.empty())
                          || !pickupSnapshots.empty();
    if (!hasAnyCurve)
    {
        g.setFont(ds::uiFont(12.5f, false));
        g.setColour(ds::color::kTextMuted);
        g.drawText(juce::String::fromUTF8("Sin señal activa — conecta tu guitarra o desactiva MUTE para medir espectro real."),
                   fftArea.reduced(40, 20), juce::Justification::centred);
    }

    auto drawCurve = [&](const std::vector<float>& freqs, const std::vector<float>& mags, juce::Colour col, float stroke)
    {
        if (freqs.size() < 2 || freqs.size() != mags.size())
            return;
        juce::Path p;
        bool started = false;
        for (size_t i = 1; i < freqs.size(); ++i)
        {
            if (freqs[i] < 20.0f || freqs[i] > 20000.0f)
                continue;
            const float x = mapFreqToX(freqs[i], fLeft, fW, logScale);
            const float y = mapDbToY(mags[i], fTop, fH);
            if (!started)
            {
                p.startNewSubPath(x, y);
                started = true;
            }
            else
            {
                p.lineTo(x, y);
            }
        }
        g.setColour(col);
        g.strokePath(p, juce::PathStrokeType(stroke));
    };

    if (showDi && !diSpec.frequenciesHz.empty())
    {
        if (showPeakHold)
            drawCurve(diSpec.frequenciesHz, diPeakHoldDb, colors::kOkGreen.withAlpha(0.35f), 1.0f);
        drawCurve(diSpec.frequenciesHz, diSmoothDb, colors::kOkGreen, 1.8f);
    }
    if (showWet && !wetSpec.frequenciesHz.empty())
        drawCurve(wetSpec.frequenciesHz, wetSmoothDb, colors::kAmber, 1.8f);

    // HSS Pickup Snapshot overlays
    const juce::Colour snapPalette[] {
        juce::Colour(0xff52b2ff), juce::Colour(0xffff7eb6), juce::Colour(0xffb589ff), juce::Colour(0xff4ee2c0)
    };
    for (size_t i = 0; i < pickupSnapshots.size(); ++i)
    {
        const auto& snap = pickupSnapshots[i];
        const auto& mags = levelMatchSnapshots ? snap.levelMatchedMagnitudesDb : snap.spectrum.magnitudesDb;
        drawCurve(snap.spectrum.frequenciesHz, mags, snapPalette[i % 4], 1.5f);
    }

    // --- 2. Triggered Oscilloscope ---
    g.setColour(ds::color::kBgInset);
    g.fillRoundedRectangle(scopeArea.toFloat(), ds::metrics::kRadius);
    g.setColour(ds::color::kBorder);
    g.drawRoundedRectangle(scopeArea.toFloat().reduced(0.5f), ds::metrics::kRadius, 1.0f);

    const float sMidY = static_cast<float>(scopeArea.getCentreY());
    const float sHalfH = static_cast<float>(scopeArea.getHeight()) * 0.42f;
    g.setColour(colors::kPanelBorder);
    g.drawHorizontalLine(static_cast<int>(sMidY), static_cast<float>(scopeArea.getX() + 4), static_cast<float>(scopeArea.getRight() - 4));

    if (scopeFrame.samples.size() > 1)
    {
        juce::Path wave;
        const float dx = static_cast<float>(scopeArea.getWidth() - 8) / static_cast<float>(scopeFrame.samples.size() - 1);
        for (size_t i = 0; i < scopeFrame.samples.size(); ++i)
        {
            const float x = static_cast<float>(scopeArea.getX() + 4) + static_cast<float>(i) * dx;
            const float y = sMidY - std::clamp(scopeFrame.samples[i], -1.0f, 1.0f) * sHalfH;
            if (i == 0) wave.startNewSubPath(x, y);
            else wave.lineTo(x, y);
        }
        g.setColour(scopeFrame.clipped ? colors::kErrorRed : colors::kAmber);
        g.strokePath(wave, juce::PathStrokeType(1.5f));
    }

    g.setColour(colors::kTextSecondary);
    g.setFont(juce::FontOptions(11.0f));
    g.drawText("Osciloscopio" + juce::String(scopeFrame.triggered ? " [TRIG]" : "")
                   + " | RMS " + juce::String(scopeFrame.rmsDbfs, 1) + " dBFS",
               scopeArea.reduced(6, 2), juce::Justification::topLeft);

    // --- 3. Rolling Spectrogram ---
    g.setColour(ds::color::kBgInset);
    g.fillRoundedRectangle(spectroArea.toFloat(), ds::metrics::kRadius);
    g.setColour(ds::color::kBorder);
    g.drawRoundedRectangle(spectroArea.toFloat().reduced(0.5f), ds::metrics::kRadius, 1.0f);

    if (!spectrogramRows.empty())
    {
        const int numCols = static_cast<int>(spectrogramRows.size());
        const float colW = static_cast<float>(spectroArea.getWidth() - 8) / static_cast<float>(std::max(1, numCols));
        const int numBands = 32;
        const float bandH = static_cast<float>(spectroArea.getHeight() - 20) / static_cast<float>(numBands);

        for (int c = 0; c < numCols; ++c)
        {
            const auto& row = spectrogramRows[static_cast<size_t>(c)];
            const float x = static_cast<float>(spectroArea.getX() + 4) + static_cast<float>(c) * colW;
            for (int r = 0; r < std::min(numBands, static_cast<int>(row.size())); ++r)
            {
                const float norm = std::clamp((row[static_cast<size_t>(r)] + 96.0f) / 96.0f, 0.0f, 1.0f);
                const float y = static_cast<float>(spectroArea.getBottom() - 4) - static_cast<float>(r + 1) * bandH;
                g.setColour(colors::kAmber.withAlpha(norm * 0.9f));
                g.fillRect(x, y, std::max(1.0f, colW), std::max(1.0f, bandH));
            }
        }
    }

    g.setColour(colors::kTextSecondary);
    g.setFont(juce::FontOptions(11.0f));
    g.drawText("Espectrograma (tiempo vs frecuencia)", spectroArea.reduced(6, 2), juce::Justification::topLeft);
}

int ToneLabComponent::MaintenanceListModel::getNumRows()
{
    if (owner.selectedGuitarIdx < 0 || owner.selectedGuitarIdx >= static_cast<int>(owner.guitarProfiles.size()))
        return 0;
    return static_cast<int>(owner.guitarProfiles[static_cast<size_t>(owner.selectedGuitarIdx)].maintenanceHistory.size());
}

void ToneLabComponent::MaintenanceListModel::paintListBoxItem(int rowNumber,
                                                              juce::Graphics& g,
                                                              int width,
                                                              int height,
                                                              bool rowIsSelected)
{
    if (owner.selectedGuitarIdx < 0 || owner.selectedGuitarIdx >= static_cast<int>(owner.guitarProfiles.size()))
        return;
    const auto& hist = owner.guitarProfiles[static_cast<size_t>(owner.selectedGuitarIdx)].maintenanceHistory;
    if (rowNumber < 0 || rowNumber >= static_cast<int>(hist.size()))
        return;

    const auto& e = hist[static_cast<size_t>(rowNumber)];
    g.fillAll(rowIsSelected ? colors::kAmber.withAlpha(0.2f)
                            : ((rowNumber % 2 == 0) ? colors::kPanel : colors::kBackground));
    g.setColour(colors::kTextPrimary);
    g.setFont(juce::FontOptions(12.5f));
    g.drawText(e.dateIso + "  |  [" + e.category + "]  " + e.description,
               8, 0, width - 16, height, juce::Justification::centredLeft, true);
}

ToneLabComponent::ToneLabComponent(const AppPaths& paths, AudioEngine& engine)
    : appPaths(paths),
      audioEngine(engine),
      guitarManager(paths),
      scratchDi(8192, 0.0f),
      scratchWet(8192, 0.0f)
{
    // --- Sub-tab 1: Tone Lab ---
    sourceBox.addItem("DI limpio", 1);
    sourceBox.addItem("Wet AmpliTube", 2);
    sourceBox.addItem("Comparar DI + Wet", 3);
    sourceBox.setSelectedId(3, juce::dontSendNotification);
    spectrumTab.addAndMakeVisible(sourceBox);

    fftSizeBox.addItem("FFT 1024", 1);
    fftSizeBox.addItem("FFT 2048", 2);
    fftSizeBox.addItem("FFT 4096", 3);
    fftSizeBox.setSelectedId(3, juce::dontSendNotification);
    spectrumTab.addAndMakeVisible(fftSizeBox);

    windowBox.addItem("Ventana Hann", 1);
    windowBox.addItem("Blackman-Harris", 2);
    windowBox.setSelectedId(1, juce::dontSendNotification);
    spectrumTab.addAndMakeVisible(windowBox);

    logScaleToggle.setButtonText("Escala Log");
    logScaleToggle.setToggleState(true, juce::dontSendNotification);
    spectrumTab.addAndMakeVisible(logScaleToggle);

    peakHoldToggle.setButtonText("Peak Hold");
    peakHoldToggle.setToggleState(true, juce::dontSendNotification);
    spectrumTab.addAndMakeVisible(peakHoldToggle);

    resetPeakButton.setButtonText("Reiniciar picos");
    resetPeakButton.onClick = [this] { diSmoother.resetPeakHold(); wetSmoother.resetPeakHold(); };
    spectrumTab.addAndMakeVisible(resetPeakButton);

    freezeScopeToggle.setButtonText("Congelar Scope");
    spectrumTab.addAndMakeVisible(freezeScopeToggle);

    spectrumTab.addAndMakeVisible(canvas);

    analysisMetricsLabel.setFont(juce::FontOptions(12.0f));
    analysisMetricsLabel.setColour(juce::Label::textColourId, colors::kTextSecondary);
    spectrumTab.addAndMakeVisible(analysisMetricsLabel);

    hssHeaderLabel.setText(
        juce::String::fromUTF8("Comparador de pastillas HSS (la fuerza de pulsación y técnica influyen en el resultado):"),
        juce::dontSendNotification);
    hssHeaderLabel.setFont(juce::FontOptions(12.5f, juce::Font::bold));
    hssHeaderLabel.setColour(juce::Label::textColourId, colors::kCopper);
    spectrumTab.addAndMakeVisible(hssHeaderLabel);

    pickupPosBox.addItem(juce::String::fromUTF8("Pos 5: Mástil (S)"), 1);
    pickupPosBox.addItem(juce::String::fromUTF8("Pos 4: Mástil + Medio"), 2);
    pickupPosBox.addItem("Pos 3: Medio (S)", 3);
    pickupPosBox.addItem("Pos 2: Medio + Puente", 4);
    pickupPosBox.addItem("Pos 1: Puente (Humbucker)", 5);
    pickupPosBox.setSelectedId(1, juce::dontSendNotification);
    spectrumTab.addAndMakeVisible(pickupPosBox);

    capturePickupButton.setButtonText("Capturar pastilla");
    capturePickupButton.onClick = [this] { handleCaptureHssSnapshot(); };
    spectrumTab.addAndMakeVisible(capturePickupButton);

    levelMatchToggle.setButtonText("Igualar nivel RMS");
    spectrumTab.addAndMakeVisible(levelMatchToggle);

    clearPickupsButton.setButtonText("Limpiar capturas");
    clearPickupsButton.onClick = [this]
    {
        canvas.pickupSnapshots.clear();
        hssMetricsLabel.setText("Sin capturas de pastillas.", juce::dontSendNotification);
        canvas.repaint();
    };
    spectrumTab.addAndMakeVisible(clearPickupsButton);

    hssMetricsLabel.setFont(juce::FontOptions(12.0f));
    hssMetricsLabel.setColour(juce::Label::textColourId, colors::kTextPrimary);
    hssMetricsLabel.setText("Sin capturas de pastillas.", juce::dontSendNotification);
    spectrumTab.addAndMakeVisible(hssMetricsLabel);

    // --- Sub-tab 2: Intonation & Tension (§11) ---
    intHeaderLabel.setText(
        juce::String::fromUTF8("Asistente guiado de quintaje (traste 12 armónico vs pulsada — sin inventar vueltas de tornillo)"),
        juce::dontSendNotification);
    intHeaderLabel.setFont(juce::FontOptions(14.0f, juce::Font::bold));
    intHeaderLabel.setColour(juce::Label::textColourId, colors::kAmber);
    intonationTab.addAndMakeVisible(intHeaderLabel);

    for (int i = 0; i < 6; ++i)
    {
        const juce::String names[] { "6a E2", "5a A2", "4a D3", "3a G3", "2a B3", "1a E4" };
        intStringBox.addItem(names[i], i + 1);
    }
    intStringBox.setSelectedId(1, juce::dontSendNotification);
    intStringBox.onChange = [this] { capturedHarmonicHz = 0.0; capturedFrettedHz = 0.0; };
    intonationTab.addAndMakeVisible(intStringBox);

    intLivePitchLabel.setFont(juce::FontOptions(13.0f, juce::Font::bold));
    intLivePitchLabel.setColour(juce::Label::textColourId, colors::kOkGreen);
    intLivePitchLabel.setText("Afinador en vivo: --", juce::dontSendNotification);
    intonationTab.addAndMakeVisible(intLivePitchLabel);

    captureHarmonicButton.setButtonText(juce::String::fromUTF8("Capturar armónico 12"));
    captureHarmonicButton.onClick = [this] { handleCaptureIntonationPoint(false); };
    intonationTab.addAndMakeVisible(captureHarmonicButton);

    captureFrettedButton.setButtonText("Capturar pulsada 12");
    captureFrettedButton.onClick = [this] { handleCaptureIntonationPoint(true); };
    intonationTab.addAndMakeVisible(captureFrettedButton);

    saveIntonationButton.setButtonText("Guardar en historial guitarra");
    saveIntonationButton.onClick = [this] { handleSaveIntonationToGuitar(); };
    intonationTab.addAndMakeVisible(saveIntonationButton);

    intGuidanceLabel.setFont(juce::FontOptions(13.0f));
    intGuidanceLabel.setColour(juce::Label::textColourId, colors::kTextPrimary);
    intGuidanceLabel.setText(
        juce::String::fromUTF8("1) Afina la cuerda al aire. 2) Toca el armónico en traste 12 y pulsa 'Capturar armónico 12'. 3) Pulsa el traste 12 y captura."),
        juce::dontSendNotification);
    intonationTab.addAndMakeVisible(intGuidanceLabel);

    intResultsBox.setMultiLine(true);
    intResultsBox.setReadOnly(true);
    intResultsBox.setFont(juce::FontOptions(12.5f));
    intonationTab.addAndMakeVisible(intResultsBox);

    tensionHeaderLabel.setText(
        juce::String::fromUTF8("Calculadora aproximada de tensión de cuerdas (ecuación física de Mersenne)"),
        juce::dontSendNotification);
    tensionHeaderLabel.setFont(juce::FontOptions(14.0f, juce::Font::bold));
    tensionHeaderLabel.setColour(juce::Label::textColourId, colors::kCopper);
    intonationTab.addAndMakeVisible(tensionHeaderLabel);

    tensionGaugeBox.addItem("Calibre 9-42 (Super Light)", 1);
    tensionGaugeBox.addItem("Calibre 10-46 (Regular)", 2);
    tensionGaugeBox.addItem("Calibre 11-49 (Medium)", 3);
    tensionGaugeBox.setSelectedId(1, juce::dontSendNotification);
    tensionGaugeBox.onChange = [this] { refreshTensionDisplay(); };
    intonationTab.addAndMakeVisible(tensionGaugeBox);

    tensionScaleBox.addItem("24.75\" (Gibson)", 1);
    tensionScaleBox.addItem("25.50\" (Strat/Fender)", 2);
    tensionScaleBox.addItem("26.50\" (Baritono/7c)", 3);
    tensionScaleBox.setSelectedId(2, juce::dontSendNotification);
    tensionScaleBox.onChange = [this] { refreshTensionDisplay(); };
    intonationTab.addAndMakeVisible(tensionScaleBox);

    const auto& tunings = tuner::getBuiltInTunings();
    for (size_t i = 0; i < std::min<size_t>(14, tunings.size()); ++i)
        tensionTuningBox.addItem(tunings[i].name, static_cast<int>(i) + 1);
    tensionTuningBox.setSelectedId(1, juce::dontSendNotification);
    tensionTuningBox.onChange = [this] { refreshTensionDisplay(); };
    intonationTab.addAndMakeVisible(tensionTuningBox);

    tensionOutputBox.setMultiLine(true);
    tensionOutputBox.setReadOnly(true);
    tensionOutputBox.setFont(juce::FontOptions(12.5f));
    intonationTab.addAndMakeVisible(tensionOutputBox);

    // --- Sub-tab 3: Guitars & Maintenance (§17) ---
    guitarSelectBox.onChange = [this]
    {
        selectedGuitarIdx = std::max(0, guitarSelectBox.getSelectedId() - 1);
        loadSelectedGuitarIntoForm();
    };
    guitarsTab.addAndMakeVisible(guitarSelectBox);

    addGuitarButton.setButtonText("+ Nueva guitarra");
    addGuitarButton.onClick = [this] { handleAddNewGuitar(); };
    guitarsTab.addAndMakeVisible(addGuitarButton);

    saveGuitarButton.setButtonText("Guardar perfil");
    saveGuitarButton.onClick = [this] { handleSaveGuitarProfile(); };
    guitarsTab.addAndMakeVisible(saveGuitarButton);

    guitarStatusLabel.setFont(juce::FontOptions(12.5f));
    guitarStatusLabel.setColour(juce::Label::textColourId, colors::kOkGreen);
    guitarsTab.addAndMakeVisible(guitarStatusLabel);

    auto setupEd = [this](juce::TextEditor& ed, const juce::String& placeholder)
    {
        ed.setTextToShowWhenEmpty(placeholder, colors::kTextSecondary);
        guitarsTab.addAndMakeVisible(ed);
    };

    setupEd(brandInput, "Marca (ej. Squier)...");
    setupEd(modelInput, "Modelo (ej. Affinity Stratocaster HSS)...");
    setupEd(yearInput, juce::String::fromUTF8("Año (solo si es conocido)..."));
    setupEd(scaleInput, "Escala pulgadas (ej. 25.5)...");
    setupEd(gaugeInput, "Calibre (ej. 9-42)...");
    setupEd(pickupsInput, "Pastillas (ej. HSS)...");
    setupEd(bridgeInput, "Puente (ej. Tremolo 2 puntos)...");
    setupEd(modsInput, "Modificaciones...");
    setupEd(manualSetupInput, juce::String::fromUTF8("Ajuste físico (medición manual: acción, relief, altura pastillas)..."));

    maintHeaderLabel.setText("Historial de mantenimiento y cambios de cuerdas", juce::dontSendNotification);
    maintHeaderLabel.setFont(juce::FontOptions(14.0f, juce::Font::bold));
    maintHeaderLabel.setColour(juce::Label::textColourId, colors::kAmber);
    guitarsTab.addAndMakeVisible(maintHeaderLabel);

    maintCategoryBox.addItem("Cambio de cuerdas", 1);
    maintCategoryBox.addItem("Quintaje", 2);
    maintCategoryBox.addItem("Ajuste de alma/accion", 3);
    maintCategoryBox.addItem(juce::String::fromUTF8("Electrónica"), 4);
    maintCategoryBox.addItem("Otro", 5);
    maintCategoryBox.setSelectedId(1, juce::dontSendNotification);
    guitarsTab.addAndMakeVisible(maintCategoryBox);

    setupEd(maintDescInput, juce::String::fromUTF8("Descripción del mantenimiento realizado (medición manual)..."));

    addMaintButton.setButtonText("+ Registrar evento");
    addMaintButton.onClick = [this] { handleAddMaintenanceEntry(); };
    guitarsTab.addAndMakeVisible(addMaintButton);

    maintListBox.setModel(&maintModel);
    maintListBox.setRowHeight(24);
    maintListBox.setColour(juce::ListBox::backgroundColourId, colors::kPanel);
    maintListBox.setColour(juce::ListBox::outlineColourId, colors::kPanelBorder);
    maintListBox.setOutlineThickness(1);
    guitarsTab.addAndMakeVisible(maintListBox);

    subTabs.setTabBarDepth(28);
    subTabs.addTab("Tone Lab (FFT / Scope / HSS)", colors::kBackground, &spectrumTab, false);
    subTabs.addTab(juce::String::fromUTF8("Quintaje y Tensión"), colors::kBackground, &intonationTab, false);
    subTabs.addTab("Guitarras y Mantenimiento", colors::kBackground, &guitarsTab, false);
    addAndMakeVisible(subTabs);

    refreshTensionDisplay();
    refreshGuitarProfilesBox();
}

void ToneLabComponent::updateLiveState(const AudioTelemetrySnapshot&,
                                       const tuner::TunerReading& tunerReading)
{
    latestTunerReading = tunerReading;

    if (tunerReading.hasPitch)
    {
        intLivePitchLabel.setText(
            "Afinador en vivo: " + tunerReading.fullNoteName + " ("
                + juce::String(tunerReading.measuredHz, 2) + " Hz, "
                + (tunerReading.smoothedCents >= 0.0 ? "+" : "")
                + juce::String(tunerReading.smoothedCents, 1) + " ct)",
            juce::dontSendNotification);
    }
    else
    {
        intLivePitchLabel.setText("Afinador en vivo: -- (toca la cuerda)", juce::dontSendNotification);
    }

    // Only compute live FFT/Scope when the Tone Lab sub-tab is active
    if (subTabs.getCurrentTabIndex() != 0)
        return;

    const int fftSize = (fftSizeBox.getSelectedId() == 1) ? 1024 : ((fftSizeBox.getSelectedId() == 2) ? 2048 : 4096);
    const auto win = (windowBox.getSelectedId() == 2) ? tonelab::WindowType::blackmanHarris : tonelab::WindowType::hann;

    canvas.logScale = logScaleToggle.getToggleState();
    canvas.showDi = (sourceBox.getSelectedId() == 1 || sourceBox.getSelectedId() == 3);
    canvas.showWet = (sourceBox.getSelectedId() == 2 || sourceBox.getSelectedId() == 3);
    canvas.showPeakHold = peakHoldToggle.getToggleState();
    canvas.levelMatchSnapshots = levelMatchToggle.getToggleState();

    double sr = 48000.0;
    if (audioEngine.copyRecentDiSamples(scratchDi.data(), fftSize, sr))
    {
        canvas.diSpec = tonelab::computeSpectrum(scratchDi.data(), fftSize, sr, fftSize, win);
        diSmoother.update(canvas.diSpec, 0.35f);
        canvas.diSmoothDb = diSmoother.getAveragedDb();
        canvas.diPeakHoldDb = diSmoother.getPeakHoldDb();

        if (!freezeScopeToggle.getToggleState())
            canvas.scopeFrame = tonelab::captureTriggeredWaveform(scratchDi.data(), fftSize, 512);

        // Append 32-band summary column to spectrogram
        std::vector<float> col(32, -96.0f);
        const size_t bins = canvas.diSpec.magnitudesDb.size();
        for (int r = 0; r < 32; ++r)
        {
            const float targetHz = 40.0f * std::pow(250.0f, static_cast<float>(r) / 31.0f);
            const size_t idx = std::min(bins - 1, static_cast<size_t>(targetHz * static_cast<float>(fftSize) / static_cast<float>(sr)));
            col[static_cast<size_t>(r)] = canvas.diSpec.magnitudesDb[idx];
        }
        canvas.spectrogramRows.push_back(std::move(col));
        while (canvas.spectrogramRows.size() > 96)
            canvas.spectrogramRows.pop_front();

        const auto noise = tonelab::analyzeNoiseFloor(canvas.diSpec);
        juce::String metrics;
        metrics << "DI Pico: " << juce::String(canvas.diSpec.peakFrequencyHz, 1) << " Hz ("
                << juce::String(canvas.diSpec.peakMagnitudeDb, 1) << " dBFS) | Centroide: "
                << juce::String(canvas.diSpec.spectralCentroidHz, 0) << " Hz | Piso ruido: "
                << juce::String(noise.broadbandFloorDbfs, 1) << " dBFS | 50/100/150 Hz: "
                << juce::String(noise.hum50HzDb, 0) << "/" << juce::String(noise.hum100HzDb, 0)
                << "/" << juce::String(noise.hum150HzDb, 0) << " dBFS";
        analysisMetricsLabel.setText(metrics, juce::dontSendNotification);
    }

    if (canvas.showWet && audioEngine.copyRecentWetSamples(scratchWet.data(), fftSize, sr))
    {
        canvas.wetSpec = tonelab::computeSpectrum(scratchWet.data(), fftSize, sr, fftSize, win);
        wetSmoother.update(canvas.wetSpec, 0.35f);
        canvas.wetSmoothDb = wetSmoother.getAveragedDb();
    }

    canvas.repaint();
}

void ToneLabComponent::handleCaptureHssSnapshot()
{
    double sr = 48000.0;
    if (!audioEngine.copyRecentDiSamples(scratchDi.data(), 4096, sr))
        return;

    const auto guitarName = (selectedGuitarIdx >= 0 && selectedGuitarIdx < static_cast<int>(guitarProfiles.size()))
                                ? (guitarProfiles[static_cast<size_t>(selectedGuitarIdx)].brand + " "
                                   + guitarProfiles[static_cast<size_t>(selectedGuitarIdx)].model)
                                : juce::String("Guitarra activa");

    auto snap = tonelab::createPickupSnapshot(
        scratchDi.data(),
        4096,
        sr,
        guitarName,
        pickupPosBox.getText(),
        intStringBox.getText(),
        latestTunerReading.hasPitch ? latestTunerReading.fullNoteName : juce::String("--"),
        "DI",
        "Media");

    if (canvas.pickupSnapshots.size() >= 4)
        canvas.pickupSnapshots.erase(canvas.pickupSnapshots.begin());
    canvas.pickupSnapshots.push_back(snap);

    juce::String summary;
    for (const auto& s : canvas.pickupSnapshots)
    {
        summary << "[" << s.pickupPosition << ": RMS " << juce::String(s.spectrum.rmsDbfs, 1)
                << " dBFS, Centroide " << juce::String(s.spectrum.spectralCentroidHz, 0) << " Hz]  ";
    }
    hssMetricsLabel.setText(summary, juce::dontSendNotification);
    canvas.repaint();
}

void ToneLabComponent::handleCaptureIntonationPoint(bool isFretted)
{
    if (!latestTunerReading.hasPitch || latestTunerReading.measuredHz <= 10.0)
    {
        intGuidanceLabel.setText("No se detecta afinacion estable. Toca la cuerda claramente.", juce::dontSendNotification);
        return;
    }

    if (isFretted)
        capturedFrettedHz = latestTunerReading.measuredHz;
    else
        capturedHarmonicHz = latestTunerReading.measuredHz;

    const auto eval = tonelab::evaluateIntonation(intStringBox.getText(), 0.0, capturedHarmonicHz, capturedFrettedHz, 1.5);
    intGuidanceLabel.setText(eval.recommendation, juce::dontSendNotification);

    if (eval.directionCode != "invalid")
    {
        bool updated = false;
        for (auto& existing : currentIntonationResults)
        {
            if (existing.stringName == eval.stringName)
            {
                existing = eval;
                updated = true;
                break;
            }
        }
        if (!updated)
            currentIntonationResults.push_back(eval);

        juce::String table;
        for (const auto& r : currentIntonationResults)
        {
            table << r.stringName << ": Arm12=" << juce::String(r.harmonic12Hz, 2)
                  << " Hz | Puls12=" << juce::String(r.fretted12Hz, 2)
                  << " Hz | Desv=" << (r.deviationCents >= 0.0 ? "+" : "")
                  << juce::String(r.deviationCents, 1) << " ct -> " << r.recommendation << "\n";
        }
        intResultsBox.setText(table, false);
    }
}

void ToneLabComponent::handleSaveIntonationToGuitar()
{
    if (currentIntonationResults.empty()
        || selectedGuitarIdx < 0
        || selectedGuitarIdx >= static_cast<int>(guitarProfiles.size()))
        return;

    tonelab::MaintenanceLogEntry entry;
    entry.category = "Quintaje";
    entry.description = "Medicion de quintaje (" + juce::String(static_cast<int>(currentIntonationResults.size())) + " cuerdas)";
    entry.isManualMeasurement = false;
    entry.intonationResults = currentIntonationResults;

    if (guitarManager.addMaintenanceEntry(guitarProfiles[static_cast<size_t>(selectedGuitarIdx)].profileId, entry))
    {
        refreshGuitarProfilesBox();
        intGuidanceLabel.setText("Resultados de quintaje guardados en el historial de la guitarra.", juce::dontSendNotification);
    }
}

void ToneLabComponent::refreshTensionDisplay()
{
    const juce::String gaugeId = (tensionGaugeBox.getSelectedId() == 2) ? "10-46"
                               : ((tensionGaugeBox.getSelectedId() == 3) ? "11-49" : "9-42");
    const double scaleIn = (tensionScaleBox.getSelectedId() == 1) ? 24.75
                         : ((tensionScaleBox.getSelectedId() == 3) ? 26.50 : 25.50);
    const auto& tunings = tuner::getBuiltInTunings();
    const size_t tIdx = static_cast<size_t>(std::clamp(tensionTuningBox.getSelectedId() - 1, 0, static_cast<int>(tunings.size()) - 1));

    const auto res = tonelab::computeStandardSetTension(gaugeId, scaleIn, tunings[tIdx]);
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(2);
    oss << "Escala: " << res.scaleLengthInches << "\" | Juego: " << gaugeId.toStdString()
        << " | Afinacion: " << tunings[tIdx].name.toStdString() << "\n"
        << "Tension total aproximada del mastil: " << res.totalTensionKg << " kgf (" << res.totalTensionLbs << " lbf)\n"
        << "-----------------------------------------------------------------\n";
    for (const auto& s : res.strings)
    {
        oss << s.stringName.toStdString()
            << " (." << std::setw(3) << std::setfill('0') << static_cast<int>(std::round(s.gaugeInches * 1000.0))
            << (s.wound ? "w" : "p") << ", " << std::setprecision(1) << s.frequencyHz << " Hz): "
            << std::setprecision(2) << s.tensionKg << " kgf (" << s.tensionLbs << " lbf)\n";
    }
    tensionOutputBox.setText(juce::String(oss.str()), false);
}

void ToneLabComponent::refreshGuitarProfilesBox()
{
    guitarProfiles = guitarManager.listProfiles();
    guitarSelectBox.clear(juce::dontSendNotification);
    for (size_t i = 0; i < guitarProfiles.size(); ++i)
        guitarSelectBox.addItem(guitarProfiles[i].brand + " " + guitarProfiles[i].model, static_cast<int>(i) + 1);

    selectedGuitarIdx = std::clamp(selectedGuitarIdx, 0, std::max(0, static_cast<int>(guitarProfiles.size()) - 1));
    if (!guitarProfiles.empty())
    {
        guitarSelectBox.setSelectedId(selectedGuitarIdx + 1, juce::dontSendNotification);
        loadSelectedGuitarIntoForm();
    }
}

void ToneLabComponent::loadSelectedGuitarIntoForm()
{
    if (selectedGuitarIdx < 0 || selectedGuitarIdx >= static_cast<int>(guitarProfiles.size()))
        return;

    const auto& p = guitarProfiles[static_cast<size_t>(selectedGuitarIdx)];
    brandInput.setText(p.brand, false);
    modelInput.setText(p.model, false);
    yearInput.setText(p.year, false);
    scaleInput.setText(p.scaleLengthInches > 0.0 ? juce::String(p.scaleLengthInches, 2) : juce::String(), false);
    gaugeInput.setText(p.stringGauge, false);
    pickupsInput.setText(p.pickups, false);
    bridgeInput.setText(p.bridge, false);
    modsInput.setText(p.modifications, false);
    manualSetupInput.setText(p.notes, false);
    maintListBox.updateContent();
}

void ToneLabComponent::handleSaveGuitarProfile()
{
    if (selectedGuitarIdx < 0 || selectedGuitarIdx >= static_cast<int>(guitarProfiles.size()))
        return;

    auto p = guitarProfiles[static_cast<size_t>(selectedGuitarIdx)];
    p.brand = brandInput.getText().trim();
    p.model = modelInput.getText().trim();
    p.year = yearInput.getText().trim();
    p.scaleLengthInches = scaleInput.getText().trim().getDoubleValue();
    p.stringGauge = gaugeInput.getText().trim();
    p.pickups = pickupsInput.getText().trim();
    p.bridge = bridgeInput.getText().trim();
    p.modifications = modsInput.getText().trim();
    p.notes = manualSetupInput.getText().trim();

    if (guitarManager.upsertProfile(p))
    {
        refreshGuitarProfilesBox();
        guitarStatusLabel.setText("Perfil guardado.", juce::dontSendNotification);
    }
}

void ToneLabComponent::handleAddNewGuitar()
{
    tonelab::GuitarProfile np;
    np.brand = "Nueva";
    np.model = "Guitarra";
    np.stringCount = 6;
    if (guitarManager.upsertProfile(np))
    {
        selectedGuitarIdx = static_cast<int>(guitarProfiles.size());
        refreshGuitarProfilesBox();
        guitarStatusLabel.setText("Nueva guitarra creada.", juce::dontSendNotification);
    }
}

void ToneLabComponent::handleAddMaintenanceEntry()
{
    if (selectedGuitarIdx < 0 || selectedGuitarIdx >= static_cast<int>(guitarProfiles.size()))
        return;

    const auto desc = maintDescInput.getText().trim();
    if (desc.isEmpty())
        return;

    tonelab::MaintenanceLogEntry e;
    e.category = maintCategoryBox.getText();
    e.description = desc;
    e.isManualMeasurement = true;

    if (guitarManager.addMaintenanceEntry(guitarProfiles[static_cast<size_t>(selectedGuitarIdx)].profileId, e))
    {
        maintDescInput.clear();
        refreshGuitarProfilesBox();
    }
}

void ToneLabComponent::paint(juce::Graphics& g)
{
    g.fillAll(colors::kBackground);
}

void ToneLabComponent::layoutSpectrumTab()
{
    auto b = spectrumTab.getLocalBounds().reduced(10);
    auto topBar = b.removeFromTop(28);
    sourceBox.setBounds(topBar.removeFromLeft(155));
    topBar.removeFromLeft(6);
    fftSizeBox.setBounds(topBar.removeFromLeft(95));
    topBar.removeFromLeft(6);
    windowBox.setBounds(topBar.removeFromLeft(125));
    topBar.removeFromLeft(8);
    logScaleToggle.setBounds(topBar.removeFromLeft(92));
    peakHoldToggle.setBounds(topBar.removeFromLeft(88));
    resetPeakButton.setBounds(topBar.removeFromLeft(112));
    topBar.removeFromLeft(6);
    freezeScopeToggle.setBounds(topBar);

    auto hssArea = b.removeFromBottom(76);
    auto metricsArea = b.removeFromBottom(20);
    b.removeFromTop(6);
    canvas.setBounds(b);
    analysisMetricsLabel.setBounds(metricsArea);

    hssHeaderLabel.setBounds(hssArea.removeFromTop(20));
    auto hssRow = hssArea.removeFromTop(28);
    pickupPosBox.setBounds(hssRow.removeFromLeft(195));
    hssRow.removeFromLeft(6);
    capturePickupButton.setBounds(hssRow.removeFromLeft(130));
    hssRow.removeFromLeft(8);
    levelMatchToggle.setBounds(hssRow.removeFromLeft(140));
    hssRow.removeFromLeft(6);
    clearPickupsButton.setBounds(hssRow.removeFromLeft(125));
    hssArea.removeFromTop(4);
    hssMetricsLabel.setBounds(hssArea);
}

void ToneLabComponent::layoutIntonationTab()
{
    auto b = intonationTab.getLocalBounds().reduced(12);
    intHeaderLabel.setBounds(b.removeFromTop(22));
    b.removeFromTop(6);

    auto row1 = b.removeFromTop(30);
    intStringBox.setBounds(row1.removeFromLeft(105));
    row1.removeFromLeft(8);
    captureHarmonicButton.setBounds(row1.removeFromLeft(155));
    row1.removeFromLeft(6);
    captureFrettedButton.setBounds(row1.removeFromLeft(145));
    row1.removeFromLeft(6);
    saveIntonationButton.setBounds(row1.removeFromLeft(195));
    row1.removeFromLeft(10);
    intLivePitchLabel.setBounds(row1);

    b.removeFromTop(6);
    intGuidanceLabel.setBounds(b.removeFromTop(24));
    b.removeFromTop(4);
    intResultsBox.setBounds(b.removeFromTop(140));

    b.removeFromTop(12);
    tensionHeaderLabel.setBounds(b.removeFromTop(22));
    b.removeFromTop(6);
    auto tRow = b.removeFromTop(28);
    tensionGaugeBox.setBounds(tRow.removeFromLeft(195));
    tRow.removeFromLeft(8);
    tensionScaleBox.setBounds(tRow.removeFromLeft(175));
    tRow.removeFromLeft(8);
    tensionTuningBox.setBounds(tRow.removeFromLeft(180));

    b.removeFromTop(6);
    tensionOutputBox.setBounds(b);
}

void ToneLabComponent::layoutGuitarsTab()
{
    auto b = guitarsTab.getLocalBounds().reduced(12);
    auto topRow = b.removeFromTop(28);
    guitarSelectBox.setBounds(topRow.removeFromLeft(280));
    topRow.removeFromLeft(8);
    addGuitarButton.setBounds(topRow.removeFromLeft(130));
    topRow.removeFromLeft(8);
    saveGuitarButton.setBounds(topRow.removeFromLeft(120));
    topRow.removeFromLeft(10);
    guitarStatusLabel.setBounds(topRow);

    b.removeFromTop(8);
    auto r1 = b.removeFromTop(28);
    brandInput.setBounds(r1.removeFromLeft(180));
    r1.removeFromLeft(6);
    modelInput.setBounds(r1.removeFromLeft(260));
    r1.removeFromLeft(6);
    yearInput.setBounds(r1.removeFromLeft(120));
    r1.removeFromLeft(6);
    scaleInput.setBounds(r1.removeFromLeft(140));
    r1.removeFromLeft(6);
    gaugeInput.setBounds(r1);

    b.removeFromTop(6);
    auto r2 = b.removeFromTop(28);
    pickupsInput.setBounds(r2.removeFromLeft(200));
    r2.removeFromLeft(6);
    bridgeInput.setBounds(r2.removeFromLeft(200));
    r2.removeFromLeft(6);
    modsInput.setBounds(r2);

    b.removeFromTop(6);
    manualSetupInput.setBounds(b.removeFromTop(28));

    b.removeFromTop(12);
    maintHeaderLabel.setBounds(b.removeFromTop(22));
    b.removeFromTop(6);
    auto mRow = b.removeFromTop(28);
    maintCategoryBox.setBounds(mRow.removeFromLeft(165));
    mRow.removeFromLeft(6);
    addMaintButton.setBounds(mRow.removeFromRight(140));
    mRow.removeFromRight(6);
    maintDescInput.setBounds(mRow);

    b.removeFromTop(8);
    maintListBox.setBounds(b);
}

void ToneLabComponent::resized()
{
    subTabs.setBounds(getLocalBounds());
    layoutSpectrumTab();
    layoutIntonationTab();
    layoutGuitarsTab();
}
} // namespace omnitube::ui
