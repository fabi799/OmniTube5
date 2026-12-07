#include "ui/OmniTuneComponent.h"
#include "ui/OmniLookAndFeel.h"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <sstream>

namespace omnitube::ui
{
namespace
{
juce::String formatFixed(double val, int decimals)
{
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(decimals) << val;
    return juce::String(oss.str());
}
} // namespace

OmniTuneComponent::OmniTuneComponent(AudioEngine& engine, tuner::OmniTuneEngine& tunerEngine)
    : audioEngine(engine),
      tuneEngine(tunerEngine)
{
    modeBox.addItem(juce::String::fromUTF8("Cromático"), 1);
    modeBox.addItem("Instrumento (Auto)", 2);
    modeBox.addItem("Cuerda manual", 3);
    modeBox.setSelectedId(1, juce::dontSendNotification);
    modeBox.onChange = [this] { applyUiConfigToEngine(); };
    addAndMakeVisible(modeBox);

    const auto& tunings = tuner::getBuiltInTunings();
    for (size_t i = 0; i < tunings.size(); ++i)
        tuningBox.addItem(tunings[i].name + " (" + tunings[i].instrument + ")", static_cast<int>(i) + 1);
    tuningBox.setSelectedId(1, juce::dontSendNotification);
    tuningBox.onChange = [this]
    {
        selectedManualString = 0;
        applyUiConfigToEngine();
        rebuildStringButtons();
        resized();
    };
    addAndMakeVisible(tuningBox);

    algorithmBox.addItem("YIN (estable octavas)", 1);
    algorithmBox.addItem("MPM (alta claridad)", 2);
    algorithmBox.setSelectedId(1, juce::dontSendNotification);
    algorithmBox.onChange = [this] { applyUiConfigToEngine(); };
    addAndMakeVisible(algorithmBox);

    toleranceBox.addItem(juce::String::fromUTF8("Tolerancia ±1.0 ct"), 1);
    toleranceBox.addItem(juce::String::fromUTF8("Tolerancia ±2.0 ct"), 2);
    toleranceBox.addItem(juce::String::fromUTF8("Tolerancia ±3.0 ct"), 3);
    toleranceBox.addItem(juce::String::fromUTF8("Tolerancia ±5.0 ct"), 4);
    toleranceBox.setSelectedId(2, juce::dontSendNotification);
    toleranceBox.onChange = [this] { applyUiConfigToEngine(); };
    addAndMakeVisible(toleranceBox);

    a4Label.setText("A4 (Hz)", juce::dontSendNotification);
    a4Label.setColour(juce::Label::textColourId, colors::kTextSecondary);
    addAndMakeVisible(a4Label);

    a4Slider.setSliderStyle(juce::Slider::LinearHorizontal);
    a4Slider.setRange(415.0, 466.0, 0.5);
    a4Slider.setValue(440.0, juce::dontSendNotification);
    a4Slider.setDoubleClickReturnValue(true, 440.0);
    a4Slider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 54, 22);
    a4Slider.onValueChange = [this]
    {
        applyUiConfigToEngine();
        rebuildStringButtons();
        resized();
    };
    addAndMakeVisible(a4Slider);

    tunerMuteToggle.setButtonText(juce::String::fromUTF8("Mute durante afinación"));
    tunerMuteToggle.setToggleState(audioEngine.isTunerMuteActive(), juce::dontSendNotification);
    tunerMuteToggle.onClick = [this]
    {
        audioEngine.setTunerMute(tunerMuteToggle.getToggleState());
    };
    addAndMakeVisible(tunerMuteToggle);

    refToneToggle.setButtonText("Tono referencia (seguro)");
    refToneToggle.onClick = [this]
    {
        updateReferenceToneIfActive();
    };
    addAndMakeVisible(refToneToggle);

    applyUiConfigToEngine();
    rebuildStringButtons();
}

OmniTuneComponent::~OmniTuneComponent()
{
    audioEngine.setReferenceTone(false, 440.0);
    audioEngine.setTunerMute(false);
}

void OmniTuneComponent::setReading(const tuner::TunerReading& reading)
{
    latestReading = reading;
    repaint();
}

void OmniTuneComponent::applyUiConfigToEngine()
{
    auto cfg = tuneEngine.getConfig();

    const int modeId = modeBox.getSelectedId();
    if (modeId == 2)
        cfg.mode = tuner::TunerMode::instrumentAuto;
    else if (modeId == 3)
        cfg.mode = tuner::TunerMode::instrumentManual;
    else
        cfg.mode = tuner::TunerMode::chromatic;

    const auto& tunings = tuner::getBuiltInTunings();
    const int tuningIdx = std::clamp(tuningBox.getSelectedId() - 1, 0, static_cast<int>(tunings.size()) - 1);
    cfg.activeTuning = tunings[static_cast<size_t>(tuningIdx)];

    cfg.algorithm = (algorithmBox.getSelectedId() == 2) ? tuner::PitchAlgorithm::mpm : tuner::PitchAlgorithm::yin;

    switch (toleranceBox.getSelectedId())
    {
        case 1: cfg.toleranceCents = 1.0; break;
        case 3: cfg.toleranceCents = 3.0; break;
        case 4: cfg.toleranceCents = 5.0; break;
        default: cfg.toleranceCents = 2.0; break;
    }

    cfg.a4Hz = a4Slider.getValue();
    cfg.manualStringIndex = std::clamp(selectedManualString,
                                       0,
                                       std::max(0, static_cast<int>(cfg.activeTuning.strings.size()) - 1));
    tuneEngine.setConfig(cfg);
    updateReferenceToneIfActive();
}

void OmniTuneComponent::updateReferenceToneIfActive()
{
    if (!refToneToggle.getToggleState())
    {
        audioEngine.setReferenceTone(false, 440.0);
        return;
    }

    const auto& cfg = tuneEngine.getConfig();
    double targetHz = cfg.a4Hz;
    if (!cfg.activeTuning.strings.empty())
    {
        const int idx = std::clamp(selectedManualString,
                                   0,
                                   static_cast<int>(cfg.activeTuning.strings.size()) - 1);
        targetHz = tuner::computeStringTargetHz(cfg.activeTuning.strings[static_cast<size_t>(idx)], cfg.a4Hz);
    }

    audioEngine.setReferenceTone(true, targetHz, 0.08f);
}

void OmniTuneComponent::rebuildStringButtons()
{
    for (auto& btn : stringButtons)
        removeChildComponent(btn.get());
    stringButtons.clear();

    const auto& cfg = tuneEngine.getConfig();
    for (size_t i = 0; i < cfg.activeTuning.strings.size(); ++i)
    {
        const auto& s = cfg.activeTuning.strings[i];
        const double hz = tuner::computeStringTargetHz(s, cfg.a4Hz);
        auto btn = std::make_unique<juce::TextButton>(s.label + "\n" + formatFixed(hz, 1) + " Hz");
        const int idx = static_cast<int>(i);
        btn->onClick = [this, idx]
        {
            selectedManualString = idx;
            modeBox.setSelectedId(3, juce::dontSendNotification);
            applyUiConfigToEngine();
            repaint();
        };
        addAndMakeVisible(*btn);
        stringButtons.push_back(std::move(btn));
    }
}

void OmniTuneComponent::paintNeedleMeter(juce::Graphics& g, juce::Rectangle<float> area) const
{
    g.setColour(ds::color::kBgInset);
    g.fillRoundedRectangle(area, ds::metrics::kRadius);
    g.setColour(ds::color::kBorder);
    g.drawRoundedRectangle(area.reduced(0.5f), ds::metrics::kRadius, 1.0f);

    const auto& cfg = tuneEngine.getConfig();
    const float cx = area.getCentreX();
    const float h = area.getHeight();
    const float noteH = std::clamp(h * 0.34f, 64.0f, 112.0f);
    const float top = area.getY() + std::max(14.0f, (h - (noteH + 126.0f)) * 0.42f);

    // Big Note + Octave readout (PolyTune macro-legibility)
    const juce::Colour noteColor = !latestReading.hasPitch
        ? ds::color::kTextMuted
        : (latestReading.inTune ? ds::color::kOkGreen
                                : (std::abs(latestReading.smoothedCents) <= 10.0 ? ds::color::kWarnAmber : ds::color::kAccentCopper));

    g.setColour(noteColor);
    g.setFont(ds::uiFont(std::clamp(noteH * 0.82f, 52.0f, 88.0f), true));
    g.drawText(latestReading.hasPitch ? latestReading.fullNoteName : "--",
               area.withHeight(noteH).withY(top),
               juce::Justification::centred);

    // Tabular Cascadia Mono numeric telemetry readout
    juce::String subLine;
    if (latestReading.hasPitch)
    {
        const auto sign = (latestReading.smoothedCents >= 0.0) ? "+" : "";
        subLine << sign << formatFixed(latestReading.smoothedCents, 1) << " cents   |   "
                << formatFixed(latestReading.measuredHz, 2) << " Hz  (obj "
                << formatFixed(latestReading.targetHz, 2) << " Hz)   |   "
                << "Conf " << juce::String(static_cast<int>(std::round(latestReading.confidence * 100.0f))) << "%   |   "
                << "Estab " << juce::String(static_cast<int>(std::round(latestReading.stability * 100.0f))) << "%";
    }
    else
    {
        subLine = juce::String::fromUTF8("Sin señal DI — toca una cuerda o comprueba Entrada Guitarra / MUTE (nivel: ")
                + formatFixed(latestReading.inputRmsDbfs, 1) + " dBFS)";
    }

    g.setColour(latestReading.hasPitch ? ds::color::kTextPrimary : ds::color::kTextSecondary);
    g.setFont(ds::monoFont(13.0f, false));
    g.drawText(subLine, area.withHeight(24.0f).withY(top + noteH + 6.0f), juce::Justification::centred);

    // Precision graduated needle bar (-50 to +50 cents)
    const auto bar = area.reduced(40.0f, 0.0f).withY(top + noteH + 44.0f).withHeight(68.0f);
    g.setColour(ds::color::kBgMain);
    g.fillRoundedRectangle(bar, ds::metrics::kRadius);
    g.setColour(ds::color::kBorder);
    g.drawRoundedRectangle(bar, ds::metrics::kRadius, 1.0f);

    // Green center tolerance band
    const float tolRatio = static_cast<float>(std::clamp(cfg.toleranceCents / 50.0, 0.01, 0.5));
    const float tolHalfW = (bar.getWidth() * 0.5f) * tolRatio;
    g.setColour(ds::color::kOkGreen.withAlpha(0.20f));
    g.fillRect(cx - tolHalfW, bar.getY() + 1.0f, tolHalfW * 2.0f, bar.getHeight() - 2.0f);

    // Minor 5-cent ticks
    g.setColour(ds::color::kBorderSubtle);
    for (int t = -45; t <= 45; t += 5)
    {
        if (t % 10 == 0 || t == -25 || t == 25)
            continue;
        const float x = bar.getX() + ((static_cast<float>(t) + 50.0f) / 100.0f) * bar.getWidth();
        g.drawVerticalLine(static_cast<int>(std::round(x)), bar.getY() + 10.0f, bar.getBottom() - 22.0f);
    }

    // Major graduated ticks (-50, -25, -10, 0, +10, +25, +50)
    const int ticks[] { -50, -25, -10, 0, 10, 25, 50 };
    g.setFont(ds::monoFont(11.0f, false));
    for (int t : ticks)
    {
        const float norm = (static_cast<float>(t) + 50.0f) / 100.0f;
        const float x = bar.getX() + norm * bar.getWidth();
        g.setColour(t == 0 ? ds::color::kOkGreen : ds::color::kTextSecondary.withAlpha(0.75f));
        g.drawVerticalLine(static_cast<int>(std::round(x)), bar.getY() + 4.0f, bar.getBottom() - 20.0f);
        g.drawText((t > 0 ? "+" : "") + juce::String(t),
                   static_cast<int>(x - 22.0f),
                   static_cast<int>(bar.getBottom() - 19.0f),
                   44,
                   16,
                   juce::Justification::centred);
    }

    // High-contrast fluid needle indicator
    if (latestReading.hasPitch)
    {
        const float clampedCents = static_cast<float>(std::clamp(latestReading.smoothedCents, -50.0, 50.0));
        const float needleX = bar.getX() + ((clampedCents + 50.0f) / 100.0f) * bar.getWidth();

        g.setColour(noteColor);
        g.fillRoundedRectangle(needleX - 2.5f, bar.getY() + 3.0f, 5.0f, bar.getHeight() - 22.0f, 1.5f);
    }
}

void OmniTuneComponent::paintStrobeStrip(juce::Graphics& g, juce::Rectangle<float> area) const
{
    g.setColour(ds::color::kBgPanel);
    g.fillRoundedRectangle(area, ds::metrics::kRadius);
    g.setColour(ds::color::kBorder);
    g.drawRoundedRectangle(area.reduced(0.5f), ds::metrics::kRadius, 1.0f);

    g.setColour(ds::color::kTextSecondary);
    g.setFont(ds::monoFont(10.5f, true));
    g.drawText(juce::String::fromUTF8("ESTROBOSCOPIO DE FASE (se detiene al coincidir con la frecuencia objetivo)"),
               area.withHeight(20.0f).reduced(12.0f, 2.0f),
               juce::Justification::centredLeft);

    const auto strip = area.reduced(12.0f, 0.0f).withY(area.getY() + 22.0f).withHeight(area.getHeight() - 30.0f);
    g.saveState();
    g.reduceClipRegion(strip.toNearestInt());

    g.setColour(ds::color::kBgInset);
    g.fillRect(strip);

    // 16 repeating strobe segments shifted directly by latestReading.strobePhaseCycles (§10.2)
    constexpr int kNumCells = 16;
    const float cellWidth = strip.getWidth() / static_cast<float>(kNumCells);
    const float phaseOffsetPx = static_cast<float>(latestReading.strobePhaseCycles) * cellWidth;

    const juce::Colour litColor = !latestReading.hasPitch
        ? ds::color::kBorder
        : (latestReading.inTune ? ds::color::kOkGreen : ds::color::kAccentCopper);

    for (int i = -1; i <= kNumCells + 1; ++i)
    {
        const float x = strip.getX() + static_cast<float>(i) * cellWidth + phaseOffsetPx;
        g.setColour(litColor.withAlpha(latestReading.hasPitch ? 0.88f : 0.25f));
        g.fillRoundedRectangle(x, strip.getY() + 3.0f, cellWidth * 0.48f, strip.getHeight() - 6.0f, 2.0f);
    }

    g.restoreState();
}

void OmniTuneComponent::paint(juce::Graphics& g)
{
    g.fillAll(colors::kBackground);

    if (!meterArea.isEmpty())
        paintNeedleMeter(g, meterArea.toFloat());
    if (!strobeArea.isEmpty())
        paintStrobeStrip(g, strobeArea.toFloat());

    // Highlight active/matched string button
    const auto& cfg = tuneEngine.getConfig();
    for (size_t i = 0; i < stringButtons.size(); ++i)
    {
        const bool isManual = (cfg.mode == tuner::TunerMode::instrumentManual && static_cast<int>(i) == selectedManualString);
        const bool isAutoMatched = (latestReading.hasPitch && latestReading.matchedStringIndex == static_cast<int>(i));
        stringButtons[i]->setColour(
            juce::TextButton::buttonColourId,
            (isManual || isAutoMatched) ? colors::kAmber.withAlpha(0.35f) : colors::kPanel);
    }
}

void OmniTuneComponent::resized()
{
    auto b = getLocalBounds().reduced(14);

    auto row1 = b.removeFromTop(28);
    modeBox.setBounds(row1.removeFromLeft(165));
    row1.removeFromLeft(8);
    tuningBox.setBounds(row1.removeFromLeft(260));
    row1.removeFromLeft(8);
    algorithmBox.setBounds(row1.removeFromLeft(175));
    row1.removeFromLeft(8);
    toleranceBox.setBounds(row1.removeFromLeft(155));

    b.removeFromTop(8);
    auto row2 = b.removeFromTop(28);
    a4Label.setBounds(row2.removeFromLeft(55));
    a4Slider.setBounds(row2.removeFromLeft(220));
    row2.removeFromLeft(16);
    tunerMuteToggle.setBounds(row2.removeFromLeft(185));
    row2.removeFromLeft(10);
    refToneToggle.setBounds(row2.removeFromLeft(195));

    b.removeFromTop(12);
    stringButtonsArea = b.removeFromBottom(54);
    b.removeFromBottom(10);
    strobeArea = b.removeFromBottom(76);
    b.removeFromBottom(10);
    meterArea = b;

    if (!stringButtons.empty())
    {
        const int count = static_cast<int>(stringButtons.size());
        const int gap = 6;
        const int btnW = (stringButtonsArea.getWidth() - gap * (count - 1)) / count;
        int x = stringButtonsArea.getX();
        for (auto& btn : stringButtons)
        {
            btn->setBounds(x, stringButtonsArea.getY(), btnW, stringButtonsArea.getHeight());
            x += btnW + gap;
        }
    }
}
} // namespace omnitube::ui
