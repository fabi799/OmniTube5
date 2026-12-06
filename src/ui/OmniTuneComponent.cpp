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
    g.setColour(colors::kPanel);
    g.fillRoundedRectangle(area, 8.0f);
    g.setColour(colors::kPanelBorder);
    g.drawRoundedRectangle(area, 8.0f, 1.0f);

    const auto& cfg = tuneEngine.getConfig();
    const float cx = area.getCentreX();
    const float top = area.getY() + 14.0f;

    // Big Note + Octave readout
    const juce::Colour noteColor = !latestReading.hasPitch
        ? colors::kTextSecondary
        : (latestReading.inTune ? colors::kOkGreen
                                : (std::abs(latestReading.smoothedCents) <= 10.0 ? colors::kAmber : colors::kCopper));

    g.setColour(noteColor);
    g.setFont(juce::FontOptions(54.0f, juce::Font::bold));
    g.drawText(latestReading.hasPitch ? latestReading.fullNoteName : "--",
               area.withHeight(62.0f).withY(top),
               juce::Justification::centred);

    // Numeric frequency & cents readout
    juce::String subLine;
    if (latestReading.hasPitch)
    {
        const auto sign = (latestReading.smoothedCents >= 0.0) ? "+" : "";
        subLine << sign << formatFixed(latestReading.smoothedCents, 1) << " cents   |   "
                << formatFixed(latestReading.measuredHz, 2) << " Hz  (objetivo "
                << formatFixed(latestReading.targetHz, 2) << " Hz)   |   "
                << "Confianza " << juce::String(static_cast<int>(std::round(latestReading.confidence * 100.0f))) << "%   |   "
                << "Estabilidad " << juce::String(static_cast<int>(std::round(latestReading.stability * 100.0f))) << "%";
    }
    else
    {
        subLine = juce::String::fromUTF8("Esperando señal DI limpia (nivel actual: ")
                + formatFixed(latestReading.inputRmsDbfs, 1) + " dBFS)";
    }

    g.setColour(colors::kTextPrimary);
    g.setFont(juce::FontOptions(14.0f));
    g.drawText(subLine, area.withHeight(24.0f).withY(top + 64.0f), juce::Justification::centred);

    // Linear-scale fluid needle bar (-50 to +50 cents)
    const auto bar = area.reduced(36.0f, 0.0f).withY(top + 102.0f).withHeight(56.0f);
    g.setColour(colors::kBackground);
    g.fillRoundedRectangle(bar, 6.0f);

    // Green center tolerance band
    const float tolRatio = static_cast<float>(std::clamp(cfg.toleranceCents / 50.0, 0.01, 0.5));
    const float tolHalfW = (bar.getWidth() * 0.5f) * tolRatio;
    g.setColour(colors::kOkGreen.withAlpha(0.22f));
    g.fillRect(cx - tolHalfW, bar.getY() + 2.0f, tolHalfW * 2.0f, bar.getHeight() - 4.0f);

    // Graduated ticks (-50, -25, -10, 0, +10, +25, +50)
    const int ticks[] { -50, -25, -10, 0, 10, 25, 50 };
    g.setFont(juce::FontOptions(11.5f));
    for (int t : ticks)
    {
        const float norm = (static_cast<float>(t) + 50.0f) / 100.0f;
        const float x = bar.getX() + norm * bar.getWidth();
        g.setColour(t == 0 ? colors::kOkGreen : colors::kTextSecondary.withAlpha(0.6f));
        g.drawVerticalLine(static_cast<int>(std::round(x)), bar.getY() + 4.0f, bar.getBottom() - 18.0f);
        g.drawText((t > 0 ? "+" : "") + juce::String(t),
                   static_cast<int>(x - 20.0f),
                   static_cast<int>(bar.getBottom() - 18.0f),
                   40,
                   16,
                   juce::Justification::centred);
    }

    // Fluid needle indicator
    if (latestReading.hasPitch)
    {
        const float clampedCents = static_cast<float>(std::clamp(latestReading.smoothedCents, -50.0, 50.0));
        const float needleX = bar.getX() + ((clampedCents + 50.0f) / 100.0f) * bar.getWidth();

        g.setColour(noteColor);
        g.fillRoundedRectangle(needleX - 2.5f, bar.getY() + 3.0f, 5.0f, bar.getHeight() - 20.0f, 2.0f);
    }
}

void OmniTuneComponent::paintStrobeStrip(juce::Graphics& g, juce::Rectangle<float> area) const
{
    g.setColour(colors::kPanel);
    g.fillRoundedRectangle(area, 6.0f);
    g.setColour(colors::kPanelBorder);
    g.drawRoundedRectangle(area, 6.0f, 1.0f);

    g.setColour(colors::kTextSecondary);
    g.setFont(juce::FontOptions(11.5f));
    g.drawText(juce::String::fromUTF8("Estroboscopio digital (se detiene al coincidir con la frecuencia objetivo)"),
               area.withHeight(18.0f).reduced(10.0f, 2.0f),
               juce::Justification::centredLeft);

    const auto strip = area.reduced(12.0f, 0.0f).withY(area.getY() + 20.0f).withHeight(area.getHeight() - 28.0f);
    g.saveState();
    g.reduceClipRegion(strip.toNearestInt());

    g.setColour(colors::kBackground);
    g.fillRect(strip);

    // 16 repeating strobe segments shifted directly by latestReading.strobePhaseCycles (§10.2)
    constexpr int kNumCells = 16;
    const float cellWidth = strip.getWidth() / static_cast<float>(kNumCells);
    const float phaseOffsetPx = static_cast<float>(latestReading.strobePhaseCycles) * cellWidth;

    const juce::Colour litColor = !latestReading.hasPitch
        ? colors::kPanelBorder
        : (latestReading.inTune ? colors::kOkGreen : colors::kAmber);

    for (int i = -1; i <= kNumCells + 1; ++i)
    {
        const float x = strip.getX() + static_cast<float>(i) * cellWidth + phaseOffsetPx;
        g.setColour(litColor.withAlpha(latestReading.hasPitch ? 0.85f : 0.35f));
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
    meterArea = b.removeFromTop(178);

    b.removeFromTop(10);
    strobeArea = b.removeFromTop(62);

    b.removeFromTop(10);
    stringButtonsArea = b.removeFromTop(48);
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
