#include "ui/DashboardComponent.h"

#include <iomanip>
#include <sstream>

namespace omnitube::ui
{
DashboardComponent::DashboardComponent(AudioEngine& engine)
    : audioEngine(engine)
{
    auto setupCardTitle = [this](juce::Label& lbl, const juce::String& text, juce::Colour colour)
    {
        lbl.setText(text, juce::dontSendNotification);
        lbl.setFont(juce::FontOptions(14.5f, juce::Font::bold));
        lbl.setColour(juce::Label::textColourId, colour);
        addAndMakeVisible(lbl);
    };

    auto setupCardBody = [this](juce::Label& lbl)
    {
        lbl.setFont(juce::FontOptions(12.5f));
        lbl.setColour(juce::Label::textColourId, colors::kTextPrimary);
        lbl.setJustificationType(juce::Justification::topLeft);
        addAndMakeVisible(lbl);
    };

    // Card 1: Audio & Isolated Guitar Input
    setupCardTitle(audioCardTitle, "Audio e Interfaz", colors::kAmber);
    setupCardBody(audioCardBody);
    audioCardButton.setButtonText("Ajustes de audio...");
    audioCardButton.onClick = [this]
    {
        if (onOpenAudioSettingsRequested)
            onOpenAudioSettingsRequested();
    };
    addAndMakeVisible(audioCardButton);

    // Card 2: AmpliTube 5 & Active Scene
    setupCardTitle(rigCardTitle, "Rig / AmpliTube 5", colors::kCopper);
    setupCardBody(rigCardBody);

    rigOpenTabButton.setButtonText("Ir a Rig");
    rigOpenTabButton.onClick = [this]
    {
        if (onOpenRigTabRequested)
            onOpenRigTabRequested();
    };
    addAndMakeVisible(rigOpenTabButton);

    rigOpenEditorButton.setButtonText("Editor VST3");
    rigOpenEditorButton.onClick = [this]
    {
        if (onOpenPluginEditorRequested)
            onOpenPluginEditorRequested();
    };
    addAndMakeVisible(rigOpenEditorButton);

    rigMySoundsButton.setButtonText("Mis sonidos");
    rigMySoundsButton.onClick = [this]
    {
        if (onOpenMySoundsTabRequested)
            onOpenMySoundsTabRequested();
    };
    addAndMakeVisible(rigMySoundsButton);

    // Card 3: OmniTune & Guitar Profile
    setupCardTitle(tunerCardTitle, "OmniTune y Guitarra", colors::kOkGreen);
    setupCardBody(tunerCardBody);
    tunerOpenButton.setButtonText("Abrir OmniTune");
    tunerOpenButton.onClick = [this]
    {
        if (onOpenTunerTabRequested)
            onOpenTunerTabRequested();
    };
    addAndMakeVisible(tunerOpenButton);

    // Sample-clock Metronome (§12)
    setupCardTitle(metroHeaderLabel,
                   juce::String::fromUTF8("Metrónomo (reloj de muestras, post-AmpliTube, aislado del DI)"),
                   colors::kAmber);

    metroStartStopButton.setButtonText("Iniciar click");
    metroStartStopButton.onClick = [this]
    {
        auto& m = audioEngine.getMetronome();
        m.setRunning(!m.isRunning());
        syncMetronomeControlsFromEngine();
    };
    addAndMakeVisible(metroStartStopButton);

    metroTapButton.setButtonText("Tap Tempo");
    metroTapButton.onClick = [this]
    {
        const double nowSec = juce::Time::getMillisecondCounterHiRes() * 0.001;
        const double bpm = audioEngine.getMetronome().registerTapTempo(nowSec);
        metroBpmSlider.setValue(bpm, juce::dontSendNotification);
    };
    addAndMakeVisible(metroTapButton);

    metroBpmMinusButton.setButtonText("-5");
    metroBpmMinusButton.onClick = [this]
    {
        auto& m = audioEngine.getMetronome();
        m.setBpm(m.getBpm() - 5.0);
        metroBpmSlider.setValue(m.getBpm(), juce::dontSendNotification);
    };
    addAndMakeVisible(metroBpmMinusButton);

    metroBpmPlusButton.setButtonText("+5");
    metroBpmPlusButton.onClick = [this]
    {
        auto& m = audioEngine.getMetronome();
        m.setBpm(m.getBpm() + 5.0);
        metroBpmSlider.setValue(m.getBpm(), juce::dontSendNotification);
    };
    addAndMakeVisible(metroBpmPlusButton);

    metroBpmSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    metroBpmSlider.setRange(30.0, 300.0, 1.0);
    metroBpmSlider.setTextValueSuffix(" BPM");
    metroBpmSlider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 78, 24);
    metroBpmSlider.onValueChange = [this]
    {
        audioEngine.getMetronome().setBpm(metroBpmSlider.getValue());
    };
    addAndMakeVisible(metroBpmSlider);

    metroTimeSigLabel.setText(juce::String::fromUTF8("Compás:"), juce::dontSendNotification);
    metroTimeSigLabel.setColour(juce::Label::textColourId, colors::kTextSecondary);
    addAndMakeVisible(metroTimeSigLabel);

    metroTimeSigBox.addItem("2/4", 1);
    metroTimeSigBox.addItem("3/4", 2);
    metroTimeSigBox.addItem("4/4", 3);
    metroTimeSigBox.addItem("5/4", 4);
    metroTimeSigBox.addItem("6/8", 5);
    metroTimeSigBox.addItem("7/8", 6);
    metroTimeSigBox.setSelectedId(3, juce::dontSendNotification);
    metroTimeSigBox.onChange = [this]
    {
        auto& m = audioEngine.getMetronome();
        switch (metroTimeSigBox.getSelectedId())
        {
            case 1: m.setTimeSignature(2, 4); break;
            case 2: m.setTimeSignature(3, 4); break;
            case 3: m.setTimeSignature(4, 4); break;
            case 4: m.setTimeSignature(5, 4); break;
            case 5: m.setTimeSignature(6, 8); break;
            case 6: m.setTimeSignature(7, 8); break;
            default: m.setTimeSignature(4, 4); break;
        }
    };
    addAndMakeVisible(metroTimeSigBox);

    metroSubdivLabel.setText(juce::String::fromUTF8("Subdivisión:"), juce::dontSendNotification);
    metroSubdivLabel.setColour(juce::Label::textColourId, colors::kTextSecondary);
    addAndMakeVisible(metroSubdivLabel);

    metroSubdivBox.addItem("Negras (1)", 1);
    metroSubdivBox.addItem("Corcheas (2)", 2);
    metroSubdivBox.addItem("Tresillos (3)", 3);
    metroSubdivBox.addItem("Semicorcheas (4)", 4);
    metroSubdivBox.setSelectedId(1, juce::dontSendNotification);
    metroSubdivBox.onChange = [this]
    {
        audioEngine.getMetronome().setSubdivision(metroSubdivBox.getSelectedId());
    };
    addAndMakeVisible(metroSubdivBox);

    metroAccentToggle.setButtonText("Acentuar tiempo 1");
    metroAccentToggle.setToggleState(true, juce::dontSendNotification);
    metroAccentToggle.onClick = [this]
    {
        audioEngine.getMetronome().setAccentFirstBeat(metroAccentToggle.getToggleState());
    };
    addAndMakeVisible(metroAccentToggle);

    metroSwingLabel.setText("Swing:", juce::dontSendNotification);
    metroSwingLabel.setColour(juce::Label::textColourId, colors::kTextSecondary);
    addAndMakeVisible(metroSwingLabel);

    metroSwingSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    metroSwingSlider.setRange(0.0, 66.0, 1.0);
    metroSwingSlider.setTextValueSuffix(" %");
    metroSwingSlider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 56, 22);
    metroSwingSlider.onValueChange = [this]
    {
        audioEngine.getMetronome().setSwingPercent(metroSwingSlider.getValue());
    };
    addAndMakeVisible(metroSwingSlider);

    metroCountInLabel.setText("Count-in:", juce::dontSendNotification);
    metroCountInLabel.setColour(juce::Label::textColourId, colors::kTextSecondary);
    addAndMakeVisible(metroCountInLabel);

    metroCountInBox.addItem("Sin count-in", 1);
    metroCountInBox.addItem(juce::String::fromUTF8("1 compás"), 2);
    metroCountInBox.addItem("2 compases", 3);
    metroCountInBox.setSelectedId(1, juce::dontSendNotification);
    metroCountInBox.onChange = [this]
    {
        audioEngine.getMetronome().setCountInBars(metroCountInBox.getSelectedId() - 1);
    };
    addAndMakeVisible(metroCountInBox);

    metroVolLabel.setText("Volumen:", juce::dontSendNotification);
    metroVolLabel.setColour(juce::Label::textColourId, colors::kTextSecondary);
    addAndMakeVisible(metroVolLabel);

    metroVolSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    metroVolSlider.setRange(0.0, 1.0, 0.01);
    metroVolSlider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 52, 22);
    metroVolSlider.onValueChange = [this]
    {
        audioEngine.getMetronome().setVolumeLinear(static_cast<float>(metroVolSlider.getValue()));
    };
    addAndMakeVisible(metroVolSlider);

    syncMetronomeControlsFromEngine();
}

void DashboardComponent::syncMetronomeControlsFromEngine()
{
    const auto& m = audioEngine.getMetronome();
    metroBpmSlider.setValue(m.getBpm(), juce::dontSendNotification);
    metroSwingSlider.setValue(m.getSwingPercent(), juce::dontSendNotification);
    metroVolSlider.setValue(m.getVolumeLinear(), juce::dontSendNotification);
    metroAccentToggle.setToggleState(m.isAccentFirstBeat(), juce::dontSendNotification);

    const bool running = m.isRunning();
    metroStartStopButton.setButtonText(running ? "Detener click" : "Iniciar click");
    metroStartStopButton.setColour(juce::TextButton::buttonColourId,
                                   running ? colors::kErrorRed : colors::kOkGreen.darker(0.35f));
}

void DashboardComponent::updateLiveState(const AudioTelemetrySnapshot& telemetry,
                                         const tuner::TunerReading& tunerReading,
                                         const juce::String& activeSceneName,
                                         const juce::String& guitarProfileName)
{
    latestAudioTelemetry = telemetry;
    latestMetroTelemetry = audioEngine.getMetronomeTelemetry();

    // Audio Card (real metrics only)
    juce::String audioText;
    if (telemetry.suspendedForStandalone)
    {
        audioText = "Audio cedido a AmpliTube 5 Standalone.\nPulsa 'Recuperar audio' en la pestana Rig.";
    }
    else if (telemetry.deviceOpen)
    {
        const double totalLatMs = (telemetry.sampleRate > 0.0)
            ? (1000.0 * (telemetry.reportedInputLatencySamples
                         + telemetry.reportedOutputLatencySamples
                         + telemetry.pluginLatencySamples) / telemetry.sampleRate)
            : 0.0;

        audioText << "Interfaz: " << telemetry.deviceName << " (" << telemetry.audioApiName << ")\n"
                  << "Entrada Guitarra: " << telemetry.selectedGuitarInputName
                  << " (CH " << (telemetry.selectedGuitarInputChannel + 1) << " aislado)\n"
                  << juce::String(telemetry.sampleRate, 0) << " Hz | Buffer: " << telemetry.bufferSize
                  << " | Latencia total: " << juce::String(totalLatMs, 1) << " ms\n"
                  << "CPU: " << juce::String(telemetry.cpuUsagePercent, 1) << " % | XRuns: " << telemetry.xrunCount;
    }
    else
    {
        audioText = "Sin dispositivo de audio abierto.\nAbre 'Ajustes de audio...' para configurar tu interfaz.";
    }
    audioCardBody.setText(audioText, juce::dontSendNotification);

    // Rig Card (real plugin & scene status)
    juce::String rigText;
    if (telemetry.pluginLoaded)
    {
        rigText << "Plugin: " << telemetry.pluginName << " v" << telemetry.pluginVersion
                << (telemetry.pluginBypassed ? " [BYPASS]\n" : " [ACTIVO]\n")
                << "Escena activa: " << activeSceneName << "\n"
                << "Latencia plugin: " << telemetry.pluginLatencySamples << " muestras | Bloques: "
                << juce::String(telemetry.pluginBlocksProcessed);
    }
    else
    {
        rigText << "AmpliTube 5 VST3 no cargado.\n"
                << "Escena activa: " << activeSceneName << "\n"
                << "Carga el VST3 desde 'Rig / AmpliTube' o carga una escena en 'Mis sonidos'.";
    }
    rigCardBody.setText(rigText, juce::dontSendNotification);
    rigOpenEditorButton.setEnabled(telemetry.pluginLoaded);

    // Tuner & Guitar Card (real pitch reading)
    juce::String tunerText;
    tunerText << "Guitarra: " << (guitarProfileName.isNotEmpty() ? guitarProfileName : juce::String("Sin definir")) << "\n";
    if (tunerReading.hasPitch)
    {
        std::ostringstream oss;
        oss << "Nota: " << tunerReading.fullNoteName.toStdString()
            << " (" << std::fixed << std::setprecision(1) << tunerReading.measuredHz << " Hz)\n"
            << "Desviacion: " << (tunerReading.smoothedCents >= 0.0 ? "+" : "")
            << std::fixed << std::setprecision(1) << tunerReading.smoothedCents << " ct"
            << (tunerReading.inTune ? "  [AFINADA]" : "");
        tunerText << juce::String(oss.str());
    }
    else
    {
        tunerText << "Afinador en espera de cuerda (DI limpio, sin micro).";
    }
    tunerCardBody.setText(tunerText, juce::dontSendNotification);

    const bool running = latestMetroTelemetry.running;
    metroStartStopButton.setButtonText(running ? "Detener click" : "Iniciar click");
    metroStartStopButton.setColour(juce::TextButton::buttonColourId,
                                   running ? colors::kErrorRed : colors::kOkGreen.darker(0.35f));

    repaint();
}

void DashboardComponent::paint(juce::Graphics& g)
{
    g.fillAll(colors::kBackground);

    auto drawCard = [&g](const juce::Rectangle<int>& r)
    {
        g.setColour(colors::kPanel);
        g.fillRoundedRectangle(r.toFloat(), 8.0f);
        g.setColour(colors::kPanelBorder);
        g.drawRoundedRectangle(r.toFloat(), 8.0f, 1.0f);
    };

    drawCard(audioCardBounds);
    drawCard(rigCardBounds);
    drawCard(tunerCardBounds);
    drawCard(metroPanelBounds);

    // Draw live sample-clock beat LED strip
    if (!beatStripBounds.isEmpty())
    {
        const int beats = std::clamp(latestMetroTelemetry.beatsPerBar, 1, 12);
        const float gap = 8.0f;
        const float ledW = (static_cast<float>(beatStripBounds.getWidth()) - gap * static_cast<float>(beats - 1))
                         / static_cast<float>(beats);
        const float ledH = static_cast<float>(beatStripBounds.getHeight());

        for (int b = 0; b < beats; ++b)
        {
            juce::Rectangle<float> led(
                static_cast<float>(beatStripBounds.getX()) + static_cast<float>(b) * (ledW + gap),
                static_cast<float>(beatStripBounds.getY()),
                ledW,
                ledH);

            const bool isActive = latestMetroTelemetry.running && (latestMetroTelemetry.currentBeatInBar == b);
            juce::Colour fillCol = colors::kBackground.brighter(0.08f);
            if (isActive)
            {
                if (latestMetroTelemetry.inCountIn)
                    fillCol = colors::kCopper;
                else
                    fillCol = (b == 0) ? colors::kAmber : colors::kOkGreen;
            }

            g.setColour(fillCol);
            g.fillRoundedRectangle(led, ds::metrics::kRadius);
            g.setColour(isActive ? ds::color::kTextPrimary : ds::color::kBorder);
            g.drawRoundedRectangle(led, ds::metrics::kRadius, isActive ? 1.5f : 1.0f);

            g.setColour(isActive ? ds::color::kBgInset : ds::color::kTextSecondary);
            g.setFont(ds::monoFont(16.0f, true));
            const juce::String label = latestMetroTelemetry.inCountIn && isActive
                ? ("CI " + juce::String(b + 1))
                : juce::String(b + 1);
            g.drawText(label, led.toNearestInt(), juce::Justification::centred);
        }
    }
}

void DashboardComponent::resized()
{
    auto b = getLocalBounds().reduced(16);

    // Compact studio status strip (replaces oversized generic AI dashboard cards)
    auto topRow = b.removeFromTop(136);
    const int cardGap = 10;
    const int cardW = (topRow.getWidth() - cardGap * 2) / 3;

    audioCardBounds = topRow.removeFromLeft(cardW);
    topRow.removeFromLeft(cardGap);
    rigCardBounds = topRow.removeFromLeft(cardW);
    topRow.removeFromLeft(cardGap);
    tunerCardBounds = topRow;

    {
        auto inner = audioCardBounds.reduced(12, 10);
        audioCardTitle.setBounds(inner.removeFromTop(20));
        inner.removeFromTop(4);
        audioCardButton.setBounds(inner.removeFromBottom(26).removeFromLeft(160));
        inner.removeFromBottom(4);
        audioCardBody.setBounds(inner);
    }

    {
        auto inner = rigCardBounds.reduced(12, 10);
        rigCardTitle.setBounds(inner.removeFromTop(20));
        inner.removeFromTop(4);
        auto btnRow = inner.removeFromBottom(26);
        rigOpenTabButton.setBounds(btnRow.removeFromLeft(74));
        btnRow.removeFromLeft(6);
        rigOpenEditorButton.setBounds(btnRow.removeFromLeft(90));
        btnRow.removeFromLeft(6);
        rigMySoundsButton.setBounds(btnRow);
        inner.removeFromBottom(4);
        rigCardBody.setBounds(inner);
    }

    {
        auto inner = tunerCardBounds.reduced(12, 10);
        tunerCardTitle.setBounds(inner.removeFromTop(20));
        inner.removeFromTop(4);
        tunerOpenButton.setBounds(inner.removeFromBottom(26).removeFromLeft(145));
        inner.removeFromBottom(4);
        tunerCardBody.setBounds(inner);
    }

    b.removeFromTop(12);

    // Spacious full-height Studio Metronome panel
    metroPanelBounds = b;
    auto mInner = metroPanelBounds.reduced(16, 14);

    metroHeaderLabel.setBounds(mInner.removeFromTop(24));
    mInner.removeFromTop(12);

    auto row1 = mInner.removeFromTop(36);
    metroStartStopButton.setBounds(row1.removeFromLeft(136));
    row1.removeFromLeft(8);
    metroTapButton.setBounds(row1.removeFromLeft(110));
    row1.removeFromLeft(10);
    metroBpmMinusButton.setBounds(row1.removeFromLeft(44));
    row1.removeFromLeft(4);
    metroBpmPlusButton.setBounds(row1.removeFromLeft(44));
    row1.removeFromLeft(10);
    metroBpmSlider.setBounds(row1);

    mInner.removeFromTop(12);
    auto row2 = mInner.removeFromTop(28);
    metroTimeSigLabel.setBounds(row2.removeFromLeft(68));
    metroTimeSigBox.setBounds(row2.removeFromLeft(90));
    row2.removeFromLeft(14);
    metroSubdivLabel.setBounds(row2.removeFromLeft(88));
    metroSubdivBox.setBounds(row2.removeFromLeft(145));
    row2.removeFromLeft(14);
    metroAccentToggle.setBounds(row2.removeFromLeft(160));
    row2.removeFromLeft(10);
    metroCountInLabel.setBounds(row2.removeFromLeft(68));
    metroCountInBox.setBounds(row2);

    mInner.removeFromTop(12);
    auto row3 = mInner.removeFromTop(28);
    metroSwingLabel.setBounds(row3.removeFromLeft(55));
    metroSwingSlider.setBounds(row3.removeFromLeft(260));
    row3.removeFromLeft(20);
    metroVolLabel.setBounds(row3.removeFromLeft(68));
    metroVolSlider.setBounds(row3.removeFromLeft(260));

    mInner.removeFromTop(18);
    beatStripBounds = mInner.removeFromTop(std::clamp(mInner.getHeight(), 56, 110));
}
} // namespace omnitube::ui
