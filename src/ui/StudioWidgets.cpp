#include "ui/StudioWidgets.h"
#include "core/AudioMath.h"

#include <cmath>
#include <iomanip>
#include <sstream>

namespace omnitube::ui
{
namespace
{
juce::Colour stateToColour(StatusPill::State s)
{
    switch (s)
    {
        case StatusPill::State::ok:      return ds::color::kOkGreen;
        case StatusPill::State::warning: return ds::color::kWarnAmber;
        case StatusPill::State::error:   return ds::color::kErrorRed;
        case StatusPill::State::info:    return ds::color::kInfoBlue;
        case StatusPill::State::neutral: return ds::color::kTextMuted;
    }
    return ds::color::kTextMuted;
}

juce::String formatShortDb(float db)
{
    if (db <= -89.0f)
        return "-inf";
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(1) << db;
    return juce::String(oss.str());
}
} // namespace

juce::Path createStudioIconPath(StudioIconType type)
{
    juce::Path p;
    switch (type)
    {
        case StudioIconType::rig:
            // Amp head silhouette with 3 control dots
            p.addRoundedRectangle(1.0f, 3.0f, 14.0f, 10.0f, 1.5f);
            p.startNewSubPath(1.0f, 7.0f);
            p.lineTo(15.0f, 7.0f);
            p.addEllipse(3.5f, 9.2f, 2.0f, 2.0f);
            p.addEllipse(7.0f, 9.2f, 2.0f, 2.0f);
            p.addEllipse(10.5f, 9.2f, 2.0f, 2.0f);
            break;

        case StudioIconType::sounds:
            // Layered preset list / library bars
            p.addRectangle(2.0f, 3.0f, 12.0f, 2.0f);
            p.addRectangle(2.0f, 7.0f, 12.0f, 2.0f);
            p.addRectangle(2.0f, 11.0f, 8.5f, 2.0f);
            break;

        case StudioIconType::tuner:
            // Precision tuning meter arc + needle
            p.addCentredArc(8.0f, 12.0f, 6.2f, 6.2f, 0.0f, -1.25f, 1.25f, true);
            p.startNewSubPath(8.0f, 12.0f);
            p.lineTo(10.5f, 5.5f);
            p.addEllipse(6.8f, 10.8f, 2.4f, 2.4f);
            break;

        case StudioIconType::home:
            // Minimal studio console / house roof
            p.startNewSubPath(2.0f, 8.0f);
            p.lineTo(8.0f, 2.5f);
            p.lineTo(14.0f, 8.0f);
            p.startNewSubPath(4.0f, 7.5f);
            p.lineTo(4.0f, 13.5f);
            p.lineTo(12.0f, 13.5f);
            p.lineTo(12.0f, 7.5f);
            break;

        case StudioIconType::practice:
            // Waveform + play pulse
            p.startNewSubPath(1.5f, 8.0f);
            p.lineTo(4.0f, 8.0f);
            p.lineTo(6.0f, 3.5f);
            p.lineTo(8.2f, 12.5f);
            p.lineTo(10.5f, 5.5f);
            p.lineTo(12.2f, 8.0f);
            p.lineTo(14.5f, 8.0f);
            break;

        case StudioIconType::tonelab:
            // Spectrum analyzer bars
            p.addRectangle(2.0f, 9.0f, 2.2f, 5.0f);
            p.addRectangle(5.5f, 5.0f, 2.2f, 9.0f);
            p.addRectangle(9.0f, 2.5f, 2.2f, 11.5f);
            p.addRectangle(12.5f, 7.0f, 2.2f, 7.0f);
            break;

        case StudioIconType::studio:
            // Fretboard / grid matrix
            p.addRectangle(2.0f, 3.0f, 12.0f, 10.0f);
            p.startNewSubPath(6.0f, 3.0f); p.lineTo(6.0f, 13.0f);
            p.startNewSubPath(10.0f, 3.0f); p.lineTo(10.0f, 13.0f);
            p.startNewSubPath(2.0f, 6.3f); p.lineTo(14.0f, 6.3f);
            p.startNewSubPath(2.0f, 9.7f); p.lineTo(14.0f, 9.7f);
            break;

        case StudioIconType::settings:
            // Sliders / settings faders
            p.startNewSubPath(2.0f, 4.5f); p.lineTo(14.0f, 4.5f);
            p.startNewSubPath(2.0f, 8.0f); p.lineTo(14.0f, 8.0f);
            p.startNewSubPath(2.0f, 11.5f); p.lineTo(14.0f, 11.5f);
            p.addEllipse(4.5f, 3.1f, 2.8f, 2.8f);
            p.addEllipse(9.5f, 6.6f, 2.8f, 2.8f);
            p.addEllipse(5.5f, 10.1f, 2.8f, 2.8f);
            break;

        case StudioIconType::tabs:
            // Guitar tablature staff lines + fret marker note
            p.startNewSubPath(1.5f, 3.2f); p.lineTo(14.5f, 3.2f);
            p.startNewSubPath(1.5f, 6.4f); p.lineTo(14.5f, 6.4f);
            p.startNewSubPath(1.5f, 9.6f); p.lineTo(14.5f, 9.6f);
            p.startNewSubPath(1.5f, 12.8f); p.lineTo(14.5f, 12.8f);
            p.addEllipse(4.5f, 5.1f, 2.6f, 2.6f);
            p.addEllipse(9.2f, 8.3f, 2.6f, 2.6f);
            break;

        case StudioIconType::mute:
            p.startNewSubPath(3.0f, 6.0f); p.lineTo(6.5f, 6.0f); p.lineTo(10.0f, 3.0f);
            p.lineTo(10.0f, 13.0f); p.lineTo(6.5f, 10.0f); p.lineTo(3.0f, 10.0f); p.closeSubPath();
            p.startNewSubPath(11.5f, 5.5f); p.lineTo(14.5f, 10.5f);
            p.startNewSubPath(14.5f, 5.5f); p.lineTo(11.5f, 10.5f);
            break;

        case StudioIconType::bypass:
            p.addEllipse(2.5f, 2.5f, 11.0f, 11.0f);
            p.startNewSubPath(8.0f, 2.5f); p.lineTo(8.0f, 8.0f);
            break;

        case StudioIconType::audio:
            p.startNewSubPath(2.0f, 10.0f); p.lineTo(2.0f, 6.0f);
            p.startNewSubPath(5.0f, 12.0f); p.lineTo(5.0f, 4.0f);
            p.startNewSubPath(8.0f, 13.5f); p.lineTo(8.0f, 2.5f);
            p.startNewSubPath(11.0f, 11.0f); p.lineTo(11.0f, 5.0f);
            p.startNewSubPath(14.0f, 9.5f); p.lineTo(14.0f, 6.5f);
            break;

        case StudioIconType::plugin:
            p.addRoundedRectangle(3.0f, 4.0f, 10.0f, 8.0f, 1.5f);
            p.startNewSubPath(6.0f, 1.5f); p.lineTo(6.0f, 4.0f);
            p.startNewSubPath(10.0f, 1.5f); p.lineTo(10.0f, 4.0f);
            break;

        case StudioIconType::metronome:
            p.startNewSubPath(8.0f, 2.0f); p.lineTo(13.0f, 13.5f); p.lineTo(3.0f, 13.5f); p.closeSubPath();
            p.startNewSubPath(8.0f, 11.5f); p.lineTo(12.2f, 4.5f);
            break;

        case StudioIconType::inspector:
            p.addRoundedRectangle(2.0f, 2.5f, 12.0f, 11.0f, 1.5f);
            p.startNewSubPath(9.5f, 2.5f); p.lineTo(9.5f, 13.5f);
            break;

        case StudioIconType::collapse:
            p.startNewSubPath(10.5f, 3.5f); p.lineTo(5.5f, 8.0f); p.lineTo(10.5f, 12.5f);
            break;
    }
    return p;
}

void drawOmniTubePickLogo(juce::Graphics& g, juce::Rectangle<float> bounds)
{
    const float side = std::min(bounds.getWidth(), bounds.getHeight());
    if (side <= 2.0f)
        return;

    const float ox = bounds.getCentreX() - side * 0.5f;
    const float oy = bounds.getCentreY() - side * 0.5f;
    auto pt = [ox, oy, side](float nx, float ny) -> juce::Point<float>
    {
        return { ox + nx * side, oy + ny * side };
    };

    // Classic ergonomic guitar pick contour
    juce::Path pick;
    pick.startNewSubPath(pt(0.50f, 0.06f));
    pick.cubicTo(pt(0.75f, 0.06f), pt(0.91f, 0.14f), pt(0.90f, 0.28f));
    pick.cubicTo(pt(0.91f, 0.42f), pt(0.76f, 0.72f), pt(0.50f, 0.94f));
    pick.cubicTo(pt(0.24f, 0.72f), pt(0.09f, 0.42f), pt(0.10f, 0.28f));
    pick.cubicTo(pt(0.09f, 0.14f), pt(0.25f, 0.06f), pt(0.50f, 0.06f));
    pick.closeSubPath();

    // Matte obsidian pick fill
    juce::ColourGradient bodyGrad(juce::Colour(0xff222527), pt(0.15f, 0.05f),
                                  juce::Colour(0xff101113), pt(0.85f, 0.95f), false);
    g.setGradientFill(bodyGrad);
    g.fillPath(pick);

    // Subtle machined slate-to-copper rim bevel
    juce::ColourGradient rimGrad(juce::Colour(0xe6787e80), pt(0.10f, 0.05f),
                                 ds::color::kAccentCopper, pt(0.90f, 0.95f), false);
    g.setGradientFill(rimGrad);
    g.strokePath(pick, juce::PathStrokeType(std::max(1.0f, 0.032f * side)));

    // Forged-crimson runic geometric mark (vertical spine + upper V-crest + lower diamond)
    juce::Path rune;
    rune.startNewSubPath(pt(0.50f, 0.18f));
    rune.lineTo(pt(0.50f, 0.79f));

    rune.startNewSubPath(pt(0.38f, 0.22f));
    rune.lineTo(pt(0.31f, 0.31f));
    rune.lineTo(pt(0.50f, 0.45f));
    rune.lineTo(pt(0.69f, 0.31f));
    rune.lineTo(pt(0.62f, 0.22f));

    rune.startNewSubPath(pt(0.50f, 0.45f));
    rune.lineTo(pt(0.69f, 0.59f));
    rune.lineTo(pt(0.50f, 0.74f));
    rune.lineTo(pt(0.31f, 0.59f));
    rune.closeSubPath();

    juce::ColourGradient emberGrad(juce::Colour(0xffe03a2e), pt(0.50f, 0.16f),
                                   juce::Colour(0xffa81818), pt(0.50f, 0.80f), false);
    g.setGradientFill(emberGrad);
    g.strokePath(rune, juce::PathStrokeType(std::max(1.4f, 0.068f * side),
                                            juce::PathStrokeType::mitered,
                                            juce::PathStrokeType::square));
}

juce::Image createOmniTubeAppIconImage(int sizePx)
{
    const int s = std::clamp(sizePx, 16, 512);
    juce::Image img(juce::Image::ARGB, s, s, true);
    juce::Graphics g(img);
    drawOmniTubePickLogo(g, juce::Rectangle<float>(0.0f, 0.0f, static_cast<float>(s), static_cast<float>(s)));
    return img;
}

void OmniBrandWidget::paint(juce::Graphics& g)
{
    auto b = getLocalBounds();
    const int iconSize = std::min(b.getHeight() - 2, 24);
    const auto iconRect = b.removeFromLeft(iconSize + 4)
                           .withSizeKeepingCentre(iconSize, iconSize)
                           .toFloat();
    drawOmniTubePickLogo(g, iconRect);

    b.removeFromLeft(4);
    g.setFont(ds::uiFont(13.0f, true));
    g.setColour(ds::color::kTextPrimary);
    g.drawFittedText("OMNITUBE", b.removeFromLeft(74), juce::Justification::centredLeft, 1);

    g.setColour(ds::color::kAccentCopper);
    g.drawFittedText("5", b, juce::Justification::centredLeft, 1);
}

// ===========================================================================
// LevelMeterWidget
// ===========================================================================
LevelMeterWidget::LevelMeterWidget(const juce::String& channelLabel)
    : labelText(channelLabel)
{
    setTooltip(juce::String::fromUTF8("Medidor de nivel en dBFS (clic para reiniciar indicador CLIP)."));
}

void LevelMeterWidget::updateLevel(float rmsLinear, float peakLinear, bool clipped)
{
    const float targetRmsDb = static_cast<float>(std::clamp(math::linearToDbfs(rmsLinear), -90.0, 0.0));
    const float targetPeakDb = static_cast<float>(std::clamp(math::linearToDbfs(peakLinear), -90.0, 0.0));

    // Fast attack, smooth ballistics decay (snap cleanly to -90 dB floor on silence)
    currentRmsDb = (targetRmsDb > currentRmsDb) ? targetRmsDb : (currentRmsDb * 0.78f + targetRmsDb * 0.22f);
    currentPeakDb = (targetPeakDb > currentPeakDb) ? targetPeakDb : (currentPeakDb * 0.80f + targetPeakDb * 0.20f);
    if (targetRmsDb <= -89.9f && currentRmsDb < -89.5f)
        currentRmsDb = -90.0f;
    if (targetPeakDb <= -89.9f && currentPeakDb < -89.5f)
        currentPeakDb = -90.0f;

    if (currentPeakDb >= peakHoldDb)
    {
        peakHoldDb = currentPeakDb;
        peakHoldFrames = 35;
    }
    else if (peakHoldFrames > 0)
    {
        --peakHoldFrames;
    }
    else
    {
        peakHoldDb = std::max(currentPeakDb, peakHoldDb - 1.2f);
    }

    isClipped = clipped;

    if (std::abs(currentPeakDb - lastPaintedPeakDb) > 0.25f || isClipped != lastPaintedClip)
    {
        lastPaintedPeakDb = currentPeakDb;
        lastPaintedClip = isClipped;
        repaint();
    }
}

void LevelMeterWidget::resetClip()
{
    isClipped = false;
    peakHoldDb = currentPeakDb;
    lastPaintedClip = false;
    repaint();
}

void LevelMeterWidget::mouseDown(const juce::MouseEvent&)
{
    resetClip();
    if (onClipResetClicked)
        onClipResetClicked();
}

void LevelMeterWidget::paint(juce::Graphics& g)
{
    auto b = getLocalBounds();
    const auto labelArea = b.removeFromLeft(30);
    const auto clipArea = b.removeFromRight(34);
    const auto dbArea = b.removeFromRight(46);
    auto barArea = b.reduced(4, 5);

    g.setFont(ds::uiFont(11.0f, true));
    g.setColour(ds::color::kTextSecondary);
    g.drawFittedText(labelText, labelArea, juce::Justification::centredLeft, 1);

    // Recessed meter trough
    g.setColour(ds::color::kBgInset);
    g.fillRoundedRectangle(barArea.toFloat(), 2.0f);
    g.setColour(ds::color::kBorderSubtle);
    g.drawRoundedRectangle(barArea.toFloat(), 2.0f, 1.0f);

    // Segmented LED bar (-60 dBFS .. 0 dBFS)
    constexpr int kSegments = 20;
    const float norm = std::clamp((currentPeakDb + 60.0f) / 60.0f, 0.0f, 1.0f);
    const float holdNorm = std::clamp((peakHoldDb + 60.0f) / 60.0f, 0.0f, 1.0f);
    const int litSegments = static_cast<int>(std::round(norm * kSegments));
    const int holdSegment = (peakHoldDb > -59.0f) ? std::clamp(static_cast<int>(std::round(holdNorm * kSegments)) - 1, 0, kSegments - 1) : -1;

    const auto inner = barArea.reduced(2, 2);
    const float segStep = static_cast<float>(inner.getWidth()) / static_cast<float>(kSegments);
    const float segW = std::max(2.0f, segStep - 1.5f);

    for (int i = 0; i < kSegments; ++i)
    {
        const float sx = static_cast<float>(inner.getX()) + static_cast<float>(i) * segStep;
        const bool lit = (i < litSegments) || (i == holdSegment);
        juce::Colour segCol = (i >= 18) ? ds::color::kErrorRed
                            : (i >= 14 ? ds::color::kWarnAmber : ds::color::kOkGreen);
        g.setColour(lit ? segCol : segCol.withAlpha(0.12f));
        g.fillRect(sx, static_cast<float>(inner.getY()), segW, static_cast<float>(inner.getHeight()));
    }

    // Tabular dB readout
    g.setFont(ds::monoFont(11.0f, false));
    g.setColour(isClipped ? ds::color::kErrorRed : ds::color::kTextPrimary);
    g.drawFittedText(formatShortDb(currentPeakDb), dbArea, juce::Justification::centredRight, 1);

    // Clickable CLIP latch indicator
    const auto clipBox = clipArea.reduced(2, 4);
    g.setColour(isClipped ? ds::color::kErrorRed : ds::color::kBgInset);
    g.fillRoundedRectangle(clipBox.toFloat(), 2.0f);
    g.setColour(isClipped ? ds::color::kErrorRed.brighter(0.2f) : ds::color::kBorderSubtle);
    g.drawRoundedRectangle(clipBox.toFloat(), 2.0f, 1.0f);
    g.setFont(ds::monoFont(9.5f, true));
    g.setColour(isClipped ? ds::color::kBgInset : ds::color::kTextMuted);
    g.drawFittedText("CLIP", clipBox, juce::Justification::centred, 1);
}

// ===========================================================================
// StudioKnob
// ===========================================================================
StudioKnob::StudioKnob(const juce::String& titleText,
                       double minVal,
                       double maxVal,
                       double step,
                       double defaultVal,
                       const juce::String& suffixText)
    : title(titleText),
      suffix(suffixText)
{
    slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    slider.setRange(minVal, maxVal, step);
    slider.setDoubleClickReturnValue(true, defaultVal);
    slider.setValue(defaultVal, juce::dontSendNotification);
    slider.onValueChange = [this]
    {
        refreshReadout();
        if (onValueChanged)
            onValueChanged(slider.getValue());
    };
    addAndMakeVisible(slider);

    valueLabel.setJustificationType(juce::Justification::centred);
    valueLabel.setFont(ds::monoFont(11.5f, true));
    valueLabel.setColour(juce::Label::textColourId, ds::color::kTextPrimary);
    addAndMakeVisible(valueLabel);

    refreshReadout();
}

void StudioKnob::setValue(double val, juce::NotificationType notif)
{
    slider.setValue(val, notif);
    refreshReadout();
}

void StudioKnob::setCustomValueFormatter(std::function<juce::String(double)> formatter)
{
    customFormatter = std::move(formatter);
    refreshReadout();
}

void StudioKnob::refreshReadout()
{
    if (customFormatter)
    {
        valueLabel.setText(customFormatter(slider.getValue()), juce::dontSendNotification);
        return;
    }
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(2) << slider.getValue();
    valueLabel.setText(juce::String(oss.str()) + suffix, juce::dontSendNotification);
}

void StudioKnob::resized()
{
    auto b = getLocalBounds();
    b.removeFromTop(18); // title painted at top
    valueLabel.setBounds(b.removeFromBottom(18));
    slider.setBounds(b);
}

void StudioKnob::paint(juce::Graphics& g)
{
    g.setFont(ds::uiFont(11.5f, true));
    g.setColour(ds::color::kTextSecondary);
    g.drawFittedText(title, getLocalBounds().removeFromTop(18), juce::Justification::centred, 1);
}

// ===========================================================================
// StatusPill
// ===========================================================================
StatusPill::StatusPill(const juce::String& initialText, StudioIconType iconType)
    : text(initialText),
      icon(iconType)
{
}

void StatusPill::setStatus(const juce::String& newText, State newState, const juce::String& tooltipText)
{
    if (tooltipText.isNotEmpty() && tooltipText != lastTooltip)
    {
        lastTooltip = tooltipText;
        setTooltip(tooltipText);
    }

    if (text == newText && state == newState)
        return;

    text = newText;
    state = newState;
    repaint();
}

void StatusPill::setClickable(bool shouldBeClickable)
{
    clickable = shouldBeClickable;
    setMouseCursor(clickable ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
}

void StatusPill::mouseEnter(const juce::MouseEvent&)
{
    if (clickable)
    {
        hovered = true;
        repaint();
    }
}

void StatusPill::mouseExit(const juce::MouseEvent&)
{
    if (hovered)
    {
        hovered = false;
        repaint();
    }
}

void StatusPill::mouseUp(const juce::MouseEvent& e)
{
    if (clickable && e.mouseWasClicked() && getLocalBounds().contains(e.getPosition()) && onClick)
        onClick();
}

void StatusPill::paint(juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat().reduced(0.5f);
    g.setColour(hovered ? ds::color::kBgElevatedHover : ds::color::kBgElevated);
    g.fillRoundedRectangle(b, ds::metrics::kRadius);
    g.setColour(hovered ? ds::color::kAccentCopper : ds::color::kBorder);
    g.drawRoundedRectangle(b, ds::metrics::kRadius, 1.0f);

    const auto dotCol = stateToColour(state);
    g.setColour(dotCol);
    g.fillEllipse(b.getX() + 8.0f, b.getCentreY() - 3.5f, 7.0f, 7.0f);

    const auto iconPath = createStudioIconPath(icon);
    const auto iconBounds = juce::Rectangle<float>(b.getX() + 20.0f, b.getCentreY() - 6.5f, 13.0f, 13.0f);
    g.setColour(ds::color::kTextSecondary);
    g.strokePath(iconPath, juce::PathStrokeType(1.3f), iconPath.getTransformToScaleToFit(iconBounds, true));

    g.setFont(ds::uiFont(11.5f, false));
    g.setColour(ds::color::kTextPrimary);
    g.drawFittedText(text,
                     static_cast<int>(iconBounds.getRight() + 6.0f),
                     0,
                     getWidth() - static_cast<int>(iconBounds.getRight() + 12.0f),
                     getHeight(),
                     juce::Justification::centredLeft,
                     1);
}

// ===========================================================================
// SignalChainWidget
// ===========================================================================
void SignalChainWidget::setState(const ChainState& newState)
{
    const bool changed =
        state.inputLabel != newState.inputLabel
        || state.pluginLoaded != newState.pluginLoaded
        || state.pluginBypassed != newState.pluginBypassed
        || state.pluginName != newState.pluginName
        || state.pluginVersion != newState.pluginVersion
        || state.pluginLatencySamples != newState.pluginLatencySamples
        || state.activeSceneName != newState.activeSceneName
        || state.emergencyMuted != newState.emergencyMuted
        || state.softwareMonitoring != newState.softwareMonitoring
        || std::abs(state.diPeakDb - newState.diPeakDb) > 1.0f
        || std::abs(state.outPeakDb - newState.outPeakDb) > 1.0f;

    state = newState;
    if (changed)
        repaint();
}

void SignalChainWidget::mouseUp(const juce::MouseEvent& event)
{
    if (!event.mouseWasClicked())
        return;
    const auto pt = event.getPosition();
    if (inputRect.contains(pt) && onInputBlockClicked)
        onInputBlockClicked();
    else if (pluginRect.contains(pt) && onPluginBlockClicked)
        onPluginBlockClicked();
    else if (outputRect.contains(pt) && onOutputBlockClicked)
        onOutputBlockClicked();
}

void SignalChainWidget::paint(juce::Graphics& g)
{
    auto b = getLocalBounds();
    g.setColour(ds::color::kBgInset);
    g.fillRoundedRectangle(b.toFloat(), ds::metrics::kRadius);
    g.setColour(ds::color::kBorder);
    g.drawRoundedRectangle(b.toFloat().reduced(0.5f), ds::metrics::kRadius, 1.0f);

    auto inner = b.reduced(16, 12);
    const int gap = 42;
    const int sideW = std::clamp((inner.getWidth() - gap * 2) / 4, 170, 260);
    const int centerW = inner.getWidth() - sideW * 2 - gap * 2;

    inputRect = inner.removeFromLeft(sideW);
    const auto arrow1 = inner.removeFromLeft(gap);
    pluginRect = inner.removeFromLeft(centerW);
    const auto arrow2 = inner.removeFromLeft(gap);
    outputRect = inner;

    auto drawArrow = [&](juce::Rectangle<int> area, bool activeSignal)
    {
        const float y = static_cast<float>(area.getCentreY());
        const float x1 = static_cast<float>(area.getX() + 4);
        const float x2 = static_cast<float>(area.getRight() - 6);
        g.setColour(activeSignal ? ds::color::kAccentCopper : ds::color::kBorder);
        g.drawLine(x1, y, x2, y, 2.0f);
        juce::Path head;
        head.startNewSubPath(x2 - 5.0f, y - 4.0f);
        head.lineTo(x2 + 1.0f, y);
        head.lineTo(x2 - 5.0f, y + 4.0f);
        g.strokePath(head, juce::PathStrokeType(2.0f));
    };

    auto drawBlock = [&](juce::Rectangle<int> r,
                         const juce::String& tag,
                         const juce::String& heading,
                         const juce::String& detail,
                         juce::Colour accent,
                         bool highlighted)
    {
        g.setColour(highlighted ? ds::color::kBgPanel : ds::color::kBgMain);
        g.fillRoundedRectangle(r.toFloat(), ds::metrics::kRadius);
        g.setColour(highlighted ? accent : ds::color::kBorder);
        g.drawRoundedRectangle(r.toFloat().reduced(0.5f), ds::metrics::kRadius, highlighted ? 1.5f : 1.0f);

        // Top 3 px status accent bar
        g.setColour(accent);
        g.fillRect(r.getX() + 1, r.getY() + 1, r.getWidth() - 2, 3);

        auto textR = r.reduced(12, 10);
        g.setFont(ds::monoFont(10.5f, true));
        g.setColour(accent);
        g.drawFittedText(tag, textR.removeFromTop(16), juce::Justification::centredLeft, 1);

        g.setFont(ds::uiFont(15.0f, true));
        g.setColour(ds::color::kTextPrimary);
        g.drawFittedText(heading, textR.removeFromTop(24), juce::Justification::centredLeft, 1);

        g.setFont(ds::uiFont(11.5f, false));
        g.setColour(ds::color::kTextSecondary);
        g.drawFittedText(detail, textR, juce::Justification::centredLeft, 2);
    };

    const bool diActive = state.diPeakDb > -55.0f;
    drawBlock(inputRect,
              "ENTRADA DI (AISLADA)",
              state.inputLabel,
              "Pico DI: " + formatShortDb(state.diPeakDb) + " dBFS",
              diActive ? ds::color::kOkGreen : ds::color::kInfoBlue,
              true);

    drawArrow(arrow1, diActive);

    juce::String plugTag = state.pluginLoaded
        ? (state.pluginBypassed ? "VST3 EN BYPASS" : "VST3 ACTIVO (CLIC PARA EDITOR)")
        : "VST3 NO CARGADO (CLIC PARA CARGAR)";
    juce::String plugTitle = state.pluginLoaded
        ? (state.pluginName + (state.pluginVersion.isNotEmpty() ? " v" + state.pluginVersion : ""))
        : juce::String("AmpliTube 5 VST3");
    juce::String plugDetail = state.pluginLoaded
        ? ("Escena: " + state.activeSceneName + "  |  Latencia: " + juce::String(state.pluginLatencySamples) + " muestras")
        : juce::String::fromUTF8("Pulsa aquí o en 'Cargar AmpliTube 5 VST3' para iniciar tu cadena de amplificación.");
    juce::Colour plugAccent = !state.pluginLoaded
        ? ds::color::kTextMuted
        : (state.pluginBypassed ? ds::color::kWarnAmber : ds::color::kAccentCopper);

    drawBlock(pluginRect, plugTag, plugTitle, plugDetail, plugAccent, state.pluginLoaded);

    drawArrow(arrow2, state.pluginLoaded && !state.emergencyMuted);

    juce::String outTag = state.emergencyMuted ? "SALIDA SILENCIADA (MUTE)" : "SALIDA ESTEREO";
    juce::String outTitle = state.emergencyMuted ? "MUTE DE EMERGENCIA"
                                                 : (state.softwareMonitoring ? "Monitorizacion SW" : "Monitorizacion OFF");
    juce::String outDetail = "Pico OUT: " + formatShortDb(state.outPeakDb) + " dBFS";
    juce::Colour outAccent = state.emergencyMuted ? ds::color::kErrorRed : ds::color::kOkGreen;

    drawBlock(outputRect, outTag, outTitle, outDetail, outAccent, !state.emergencyMuted);
}

// ===========================================================================
// SidebarNav
// ===========================================================================
SidebarNav::SidebarNav()
{
    setMouseCursor(juce::MouseCursor::PointingHandCursor);
}

void SidebarNav::setItems(const std::vector<NavItem>& newItems)
{
    items = newItems;
    repaint();
}

void SidebarNav::setSelectedIndex(int index)
{
    if (index >= 0 && index < static_cast<int>(items.size()) && selectedIndex != index)
    {
        selectedIndex = index;
        repaint();
    }
}

void SidebarNav::setCollapsed(bool shouldCollapse)
{
    if (collapsed != shouldCollapse)
    {
        collapsed = shouldCollapse;
        repaint();
    }
}

int SidebarNav::hitTestRow(int y) const
{
    const int startY = 8;
    const int rowH = 38;
    if (y < startY)
        return -1;
    const int idx = (y - startY) / rowH;
    if (idx >= 0 && idx < static_cast<int>(items.size()))
        return idx;
    return -1;
}

void SidebarNav::mouseMove(const juce::MouseEvent& e)
{
    const bool overCollapse = collapseButtonBounds.contains(e.getPosition());
    const int row = overCollapse ? -1 : hitTestRow(e.y);
    if (row != hoveredIndex || overCollapse != collapseBtnHovered)
    {
        hoveredIndex = row;
        collapseBtnHovered = overCollapse;
        if (row >= 0 && row < static_cast<int>(items.size()))
            setTooltip(items[static_cast<size_t>(row)].label + " (" + items[static_cast<size_t>(row)].shortcutHint + ")");
        else if (overCollapse)
            setTooltip(collapsed ? "Expandir barra lateral (Ctrl+B)" : "Contraer barra lateral (Ctrl+B)");
        else
            setTooltip({});
        repaint();
    }
}

void SidebarNav::mouseExit(const juce::MouseEvent&)
{
    if (hoveredIndex != -1 || collapseBtnHovered)
    {
        hoveredIndex = -1;
        collapseBtnHovered = false;
        repaint();
    }
}

void SidebarNav::mouseUp(const juce::MouseEvent& e)
{
    if (!e.mouseWasClicked())
        return;

    if (collapseButtonBounds.contains(e.getPosition()))
    {
        collapsed = !collapsed;
        repaint();
        if (onCollapseToggled)
            onCollapseToggled(collapsed);
        return;
    }

    const int row = hitTestRow(e.y);
    if (row >= 0 && row < static_cast<int>(items.size()))
    {
        selectedIndex = row;
        repaint();
        if (onModuleSelected)
            onModuleSelected(row);
    }
}

void SidebarNav::paint(juce::Graphics& g)
{
    g.fillAll(ds::color::kBgPanel);
    g.setColour(ds::color::kBorder);
    g.drawVerticalLine(getWidth() - 1, 0.0f, static_cast<float>(getHeight()));

    const int startY = 8;
    const int rowH = 38;

    for (int i = 0; i < static_cast<int>(items.size()); ++i)
    {
        const auto& item = items[static_cast<size_t>(i)];
        const juce::Rectangle<int> rowRect(4, startY + i * rowH, getWidth() - 9, rowH - 2);
        const bool selected = (i == selectedIndex);
        const bool hovered = (i == hoveredIndex);

        if (selected)
        {
            g.setColour(ds::color::kSelection);
            g.fillRoundedRectangle(rowRect.toFloat(), ds::metrics::kRadius);
            g.setColour(ds::color::kAccentCopper);
            g.fillRect(0, rowRect.getY() + 3, 3, rowRect.getHeight() - 6);
        }
        else if (hovered)
        {
            g.setColour(ds::color::kBgElevated);
            g.fillRoundedRectangle(rowRect.toFloat(), ds::metrics::kRadius);
        }

        const auto iconPath = createStudioIconPath(item.icon);
        const float iconSize = 15.0f;
        const float iconX = collapsed
            ? static_cast<float>(rowRect.getCentreX()) - iconSize * 0.5f
            : static_cast<float>(rowRect.getX() + 12);
        const juce::Rectangle<float> iconBox(iconX, static_cast<float>(rowRect.getCentreY()) - iconSize * 0.5f, iconSize, iconSize);

        g.setColour(selected ? ds::color::kAccentCopperHi
                             : (hovered ? ds::color::kTextPrimary : ds::color::kTextSecondary));
        g.strokePath(iconPath, juce::PathStrokeType(1.4f), iconPath.getTransformToScaleToFit(iconBox, true));

        if (!collapsed)
        {
            g.setFont(ds::uiFont(12.8f, selected));
            g.setColour(selected ? ds::color::kTextPrimary : ds::color::kTextSecondary);
            g.drawFittedText(item.label,
                             static_cast<int>(iconBox.getRight() + 10.0f),
                             rowRect.getY(),
                             rowRect.getRight() - static_cast<int>(iconBox.getRight() + 14.0f),
                             rowRect.getHeight(),
                             juce::Justification::centredLeft,
                             1);
        }
    }

    // Bottom collapse/expand rail button
    collapseButtonBounds = juce::Rectangle<int>(6, getHeight() - 36, getWidth() - 13, 28);
    g.setColour(collapseBtnHovered ? ds::color::kBgElevatedHover : ds::color::kBgToolbar);
    g.fillRoundedRectangle(collapseButtonBounds.toFloat(), ds::metrics::kRadius);
    g.setColour(ds::color::kBorder);
    g.drawRoundedRectangle(collapseButtonBounds.toFloat().reduced(0.5f), ds::metrics::kRadius, 1.0f);

    g.setFont(ds::uiFont(11.0f, false));
    g.setColour(ds::color::kTextSecondary);
    g.drawFittedText(collapsed ? ">>" : "<< Contraer", collapseButtonBounds, juce::Justification::centred, 1);
}
} // namespace omnitube::ui
