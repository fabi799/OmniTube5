#include "ui/OmniLookAndFeel.h"

namespace omnitube::ui
{
OmniLookAndFeel::OmniLookAndFeel()
{
    setDefaultSansSerifTypefaceName("Segoe UI");

    setColour(juce::ResizableWindow::backgroundColourId, ds::color::kBgMain);
    setColour(juce::Label::textColourId, ds::color::kTextPrimary);

    setColour(juce::TextButton::buttonColourId, ds::color::kBgElevated);
    setColour(juce::TextButton::buttonOnColourId, ds::color::kAccentCopper);
    setColour(juce::TextButton::textColourOffId, ds::color::kTextPrimary);
    setColour(juce::TextButton::textColourOnId, ds::color::kBgInset);

    setColour(juce::ToggleButton::textColourId, ds::color::kTextPrimary);
    setColour(juce::ToggleButton::tickColourId, ds::color::kAccentCopper);
    setColour(juce::ToggleButton::tickDisabledColourId, ds::color::kTextMuted);

    setColour(juce::ComboBox::backgroundColourId, ds::color::kBgInset);
    setColour(juce::ComboBox::textColourId, ds::color::kTextPrimary);
    setColour(juce::ComboBox::outlineColourId, ds::color::kBorder);
    setColour(juce::ComboBox::arrowColourId, ds::color::kTextSecondary);

    setColour(juce::PopupMenu::backgroundColourId, ds::color::kBgPanel);
    setColour(juce::PopupMenu::textColourId, ds::color::kTextPrimary);
    setColour(juce::PopupMenu::highlightedBackgroundColourId, ds::color::kSelection);
    setColour(juce::PopupMenu::highlightedTextColourId, ds::color::kTextPrimary);

    setColour(juce::TextEditor::backgroundColourId, ds::color::kBgInset);
    setColour(juce::TextEditor::textColourId, ds::color::kTextPrimary);
    setColour(juce::TextEditor::outlineColourId, ds::color::kBorder);
    setColour(juce::TextEditor::focusedOutlineColourId, ds::color::kBorderFocus);
    setColour(juce::TextEditor::highlightColourId, ds::color::kSelection);
    setColour(juce::CaretComponent::caretColourId, ds::color::kAccentCopper);

    setColour(juce::ListBox::backgroundColourId, ds::color::kBgInset);
    setColour(juce::ListBox::outlineColourId, ds::color::kBorder);
    setColour(juce::ListBox::textColourId, ds::color::kTextPrimary);

    setColour(juce::Slider::thumbColourId, ds::color::kAccentCopper);
    setColour(juce::Slider::trackColourId, ds::color::kAccentCopper);
    setColour(juce::Slider::backgroundColourId, ds::color::kBgInset);
    setColour(juce::Slider::textBoxTextColourId, ds::color::kTextPrimary);
    setColour(juce::Slider::textBoxBackgroundColourId, ds::color::kBgInset);
    setColour(juce::Slider::textBoxOutlineColourId, ds::color::kBorder);

    setColour(juce::TabbedComponent::backgroundColourId, ds::color::kBgMain);
    setColour(juce::TabbedComponent::outlineColourId, ds::color::kBorder);
    setColour(juce::TabbedButtonBar::tabOutlineColourId, ds::color::kBorder);
    setColour(juce::TabbedButtonBar::frontOutlineColourId, ds::color::kAccentCopper);

    setColour(juce::TooltipWindow::backgroundColourId, ds::color::kBgToolbar);
    setColour(juce::TooltipWindow::textColourId, ds::color::kTextPrimary);
    setColour(juce::TooltipWindow::outlineColourId, ds::color::kBorder);
}

juce::Font OmniLookAndFeel::getTextButtonFont(juce::TextButton&, int buttonHeight)
{
    return ds::uiFont(std::clamp(static_cast<float>(buttonHeight) * 0.45f, 11.5f, 13.5f), true);
}

juce::Font OmniLookAndFeel::getComboBoxFont(juce::ComboBox&)
{
    return ds::uiFont(12.5f, false);
}

juce::Font OmniLookAndFeel::getLabelFont(juce::Label& label)
{
    return label.getFont();
}

juce::Font OmniLookAndFeel::getPopupMenuFont()
{
    return ds::uiFont(12.5f, false);
}

void OmniLookAndFeel::drawButtonBackground(juce::Graphics& g,
                                           juce::Button& button,
                                           const juce::Colour& backgroundColour,
                                           bool shouldDrawButtonAsHighlighted,
                                           bool shouldDrawButtonAsDown)
{
    auto bounds = button.getLocalBounds().toFloat().reduced(0.5f);
    juce::Colour fill = backgroundColour;

    if (!button.isEnabled())
    {
        fill = ds::color::kBgPanel;
    }
    else if (shouldDrawButtonAsDown)
    {
        fill = fill.darker(0.14f);
    }
    else if (shouldDrawButtonAsHighlighted)
    {
        fill = fill.brighter(0.10f);
    }

    g.setColour(fill);
    g.fillRoundedRectangle(bounds, ds::metrics::kRadius);

    juce::Colour border = button.hasKeyboardFocus(true)
        ? ds::color::kBorderFocus
        : (shouldDrawButtonAsHighlighted && button.isEnabled()
               ? ds::color::kAccentCopper.withAlpha(0.75f)
               : ds::color::kBorder);
    if (!button.isEnabled())
        border = ds::color::kBorderSubtle;

    g.setColour(border);
    g.drawRoundedRectangle(bounds, ds::metrics::kRadius, 1.0f);
}

void OmniLookAndFeel::drawToggleButton(juce::Graphics& g,
                                       juce::ToggleButton& button,
                                       bool shouldDrawButtonAsHighlighted,
                                       bool)
{
    const auto bounds = button.getLocalBounds().toFloat();
    const float boxSize = 15.0f;
    const juce::Rectangle<float> box(bounds.getX() + 2.0f,
                                     bounds.getCentreY() - boxSize * 0.5f,
                                     boxSize,
                                     boxSize);

    const bool on = button.getToggleState();
    g.setColour(on ? ds::color::kAccentCopper : ds::color::kBgInset);
    g.fillRoundedRectangle(box, 2.5f);

    g.setColour(on ? ds::color::kAccentCopperHi
                   : (shouldDrawButtonAsHighlighted ? ds::color::kAccentCopper : ds::color::kBorder));
    g.drawRoundedRectangle(box, 2.5f, 1.0f);

    if (on)
    {
        juce::Path tick;
        tick.startNewSubPath(box.getX() + 3.2f, box.getCentreY() + 0.5f);
        tick.lineTo(box.getX() + 6.2f, box.getBottom() - 3.6f);
        tick.lineTo(box.getRight() - 3.0f, box.getY() + 3.8f);
        g.setColour(ds::color::kBgInset);
        g.strokePath(tick, juce::PathStrokeType(1.9f, juce::PathStrokeType::mitered, juce::PathStrokeType::rounded));
    }

    g.setColour(button.isEnabled() ? ds::color::kTextPrimary : ds::color::kTextMuted);
    g.setFont(ds::uiFont(12.5f, false));
    g.drawFittedText(button.getButtonText(),
                     static_cast<int>(box.getRight() + 7.0f),
                     0,
                     button.getWidth() - static_cast<int>(box.getRight() + 9.0f),
                     button.getHeight(),
                     juce::Justification::centredLeft,
                     1);
}

void OmniLookAndFeel::drawComboBox(juce::Graphics& g,
                                   int width,
                                   int height,
                                   bool isButtonDown,
                                   int, int, int, int,
                                   juce::ComboBox& box)
{
    const auto bounds = juce::Rectangle<float>(0.5f, 0.5f, width - 1.0f, height - 1.0f);
    g.setColour(isButtonDown ? ds::color::kBgElevated : ds::color::kBgInset);
    g.fillRoundedRectangle(bounds, ds::metrics::kRadius);

    g.setColour(box.hasKeyboardFocus(true) ? ds::color::kBorderFocus : ds::color::kBorder);
    g.drawRoundedRectangle(bounds, ds::metrics::kRadius, 1.0f);

    const float cx = static_cast<float>(width) - 13.0f;
    const float cy = static_cast<float>(height) * 0.5f;
    juce::Path arrow;
    arrow.startNewSubPath(cx - 4.0f, cy - 2.0f);
    arrow.lineTo(cx, cy + 2.5f);
    arrow.lineTo(cx + 4.0f, cy - 2.0f);
    g.setColour(box.isEnabled() ? ds::color::kTextSecondary : ds::color::kTextMuted);
    g.strokePath(arrow, juce::PathStrokeType(1.5f));
}

void OmniLookAndFeel::drawPopupMenuBackground(juce::Graphics& g, int width, int height)
{
    g.fillAll(ds::color::kBgPanel);
    g.setColour(ds::color::kBorder);
    g.drawRect(0, 0, width, height, 1);
}

void OmniLookAndFeel::drawPopupMenuItem(juce::Graphics& g,
                                        const juce::Rectangle<int>& area,
                                        bool isSeparator,
                                        bool isActive,
                                        bool isHighlighted,
                                        bool isTicked,
                                        bool,
                                        const juce::String& text,
                                        const juce::String& shortcutKeyText,
                                        const juce::Drawable*,
                                        const juce::Colour* textColourToUse)
{
    if (isSeparator)
    {
        g.setColour(ds::color::kBorderSubtle);
        g.fillRect(area.reduced(6, 0).withHeight(1).withY(area.getCentreY()));
        return;
    }

    auto r = area.reduced(2, 1);
    if (isHighlighted && isActive)
    {
        g.setColour(ds::color::kSelection);
        g.fillRoundedRectangle(r.toFloat(), 2.0f);
    }

    g.setFont(getPopupMenuFont());
    auto tc = textColourToUse != nullptr ? *textColourToUse : ds::color::kTextPrimary;
    if (!isActive)
        tc = ds::color::kTextMuted;

    if (isTicked)
    {
        g.setColour(ds::color::kAccentCopper);
        g.fillEllipse(static_cast<float>(r.getX() + 7), static_cast<float>(r.getCentreY() - 3), 6.0f, 6.0f);
    }

    g.setColour(tc);
    g.drawFittedText(text, r.withTrimmedLeft(20).withTrimmedRight(10), juce::Justification::centredLeft, 1);

    if (shortcutKeyText.isNotEmpty())
    {
        g.setColour(ds::color::kTextSecondary);
        g.setFont(ds::monoFont(11.0f));
        g.drawFittedText(shortcutKeyText, r.withTrimmedRight(8), juce::Justification::centredRight, 1);
    }
}

void OmniLookAndFeel::fillTextEditorBackground(juce::Graphics& g, int width, int height, juce::TextEditor& editor)
{
    g.setColour(editor.isReadOnly() ? ds::color::kBgInset : ds::color::kBgInset.brighter(0.03f));
    g.fillRoundedRectangle(0.5f, 0.5f, width - 1.0f, height - 1.0f, ds::metrics::kRadius);
}

void OmniLookAndFeel::drawTextEditorOutline(juce::Graphics& g, int width, int height, juce::TextEditor& editor)
{
    const bool focused = editor.hasKeyboardFocus(true) && !editor.isReadOnly();
    g.setColour(focused ? ds::color::kBorderFocus : ds::color::kBorder);
    g.drawRoundedRectangle(0.5f, 0.5f, width - 1.0f, height - 1.0f, ds::metrics::kRadius, 1.0f);
}

void OmniLookAndFeel::drawLinearSlider(juce::Graphics& g,
                                       int x, int y, int width, int height,
                                       float sliderPos,
                                       float, float,
                                       juce::Slider::SliderStyle style,
                                       juce::Slider& slider)
{
    if (style != juce::Slider::LinearHorizontal && style != juce::Slider::LinearBar)
    {
        LookAndFeel_V4::drawLinearSlider(g, x, y, width, height, sliderPos, 0.0f, 0.0f, style, slider);
        return;
    }

    const float cy = static_cast<float>(y) + static_cast<float>(height) * 0.5f;
    const float trackH = 4.0f;
    const juce::Rectangle<float> track(static_cast<float>(x), cy - trackH * 0.5f, static_cast<float>(width), trackH);

    g.setColour(ds::color::kBgInset);
    g.fillRoundedRectangle(track, 2.0f);
    g.setColour(ds::color::kBorder);
    g.drawRoundedRectangle(track, 2.0f, 1.0f);

    const float fillW = std::clamp(sliderPos - static_cast<float>(x), 0.0f, static_cast<float>(width));
    if (fillW > 0.5f)
    {
        g.setColour(slider.isEnabled() ? ds::color::kAccentCopper : ds::color::kTextMuted);
        g.fillRoundedRectangle(track.withWidth(fillW), 2.0f);
    }

    // Precision rectangular fader cap (studio hardware style, not giant circle)
    const float thumbW = 10.0f;
    const float thumbH = 16.0f;
    const juce::Rectangle<float> thumb(sliderPos - thumbW * 0.5f, cy - thumbH * 0.5f, thumbW, thumbH);
    g.setColour(slider.isEnabled() ? ds::color::kTextPrimary : ds::color::kTextMuted);
    g.fillRoundedRectangle(thumb, 2.0f);
    g.setColour(ds::color::kBgInset);
    g.drawRoundedRectangle(thumb, 2.0f, 1.0f);
    g.fillRect(thumb.getCentreX() - 0.5f, thumb.getY() + 3.0f, 1.0f, thumbH - 6.0f);
}

void OmniLookAndFeel::drawRotarySlider(juce::Graphics& g,
                                       int x, int y, int width, int height,
                                       float sliderPosProportional,
                                       float rotaryStartAngle,
                                       float rotaryEndAngle,
                                       juce::Slider& slider)
{
    const auto bounds = juce::Rectangle<float>(static_cast<float>(x), static_cast<float>(y),
                                               static_cast<float>(width), static_cast<float>(height)).reduced(4.0f);
    const float radius = std::min(bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const float cx = bounds.getCentreX();
    const float cy = bounds.getCentreY();
    const float arcRadius = radius - 3.0f;
    const float angle = rotaryStartAngle + sliderPosProportional * (rotaryEndAngle - rotaryStartAngle);

    // Background arc track
    juce::Path bgArc;
    bgArc.addCentredArc(cx, cy, arcRadius, arcRadius, 0.0f, rotaryStartAngle, rotaryEndAngle, true);
    g.setColour(ds::color::kBorder);
    g.strokePath(bgArc, juce::PathStrokeType(3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // Active copper value arc
    if (sliderPosProportional > 0.001f)
    {
        juce::Path valArc;
        valArc.addCentredArc(cx, cy, arcRadius, arcRadius, 0.0f, rotaryStartAngle, angle, true);
        g.setColour(slider.isEnabled() ? ds::color::kAccentCopper : ds::color::kTextMuted);
        g.strokePath(valArc, juce::PathStrokeType(3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // Machined dark dial body
    const float bodyR = arcRadius - 5.0f;
    if (bodyR > 4.0f)
    {
        g.setColour(ds::color::kBgElevated);
        g.fillEllipse(cx - bodyR, cy - bodyR, bodyR * 2.0f, bodyR * 2.0f);
        g.setColour(ds::color::kBorder);
        g.drawEllipse(cx - bodyR, cy - bodyR, bodyR * 2.0f, bodyR * 2.0f, 1.0f);

        // Pointer tick
        juce::Path tick;
        tick.addRoundedRectangle(-1.2f, -bodyR + 2.5f, 2.4f, bodyR * 0.48f, 1.0f);
        g.setColour(slider.isEnabled() ? ds::color::kTextPrimary : ds::color::kTextMuted);
        g.fillPath(tick, juce::AffineTransform::rotation(angle).translated(cx, cy));
    }
}

void OmniLookAndFeel::drawTabButton(juce::TabBarButton& button, juce::Graphics& g, bool isMouseOver, bool)
{
    const auto area = button.getActiveArea();
    const bool front = button.isFrontTab();

    g.setColour(front ? ds::color::kBgPanel : (isMouseOver ? ds::color::kBgToolbar : ds::color::kBgMain));
    g.fillRect(area);

    if (front)
    {
        g.setColour(ds::color::kAccentCopper);
        g.fillRect(area.getX(), area.getBottom() - 2, area.getWidth(), 2);
    }

    g.setColour(ds::color::kBorderSubtle);
    g.drawVerticalLine(area.getRight() - 1, static_cast<float>(area.getY() + 4), static_cast<float>(area.getBottom() - 4));

    g.setFont(ds::uiFont(12.5f, front));
    g.setColour(front ? ds::color::kTextPrimary : ds::color::kTextSecondary);
    g.drawFittedText(button.getButtonText(), area.reduced(8, 2), juce::Justification::centred, 1);
}

void OmniLookAndFeel::drawButtonText(juce::Graphics& g,
                                     juce::TextButton& button,
                                     bool, bool)
{
    g.setFont(getTextButtonFont(button, button.getHeight()));
    const juce::Colour col = !button.isEnabled()
        ? ds::color::kTextMuted
        : button.findColour(button.getToggleState() ? juce::TextButton::textColourOnId
                                                    : juce::TextButton::textColourOffId);
    g.setColour(col);
    g.drawFittedText(button.getButtonText(),
                     button.getLocalBounds().reduced(6, 2),
                     juce::Justification::centred,
                     2);
}

void OmniLookAndFeel::drawTabAreaBehindFrontButton(juce::TabbedButtonBar&, juce::Graphics& g, int w, int h)
{
    // IMPORTANT: Never call g.fillAll() here — JUCE invokes this AFTER painting non-front tabs!
    g.setColour(ds::color::kBorder);
    g.drawHorizontalLine(h - 1, 0.0f, static_cast<float>(w));
}

void OmniLookAndFeel::drawScrollbar(juce::Graphics& g,
                                    juce::ScrollBar&,
                                    int x, int y, int width, int height,
                                    bool isScrollbarVertical,
                                    int thumbStartPosition,
                                    int thumbSize,
                                    bool isMouseOver,
                                    bool isMouseDown)
{
    g.setColour(ds::color::kBgInset);
    g.fillRect(x, y, width, height);

    if (thumbSize <= 0)
        return;

    juce::Rectangle<int> thumb = isScrollbarVertical
        ? juce::Rectangle<int>(x + 2, thumbStartPosition, width - 4, thumbSize)
        : juce::Rectangle<int>(thumbStartPosition, y + 2, thumbSize, height - 4);

    g.setColour(isMouseDown ? ds::color::kAccentCopper
                            : (isMouseOver ? ds::color::kBgElevatedHover : ds::color::kBorder));
    g.fillRoundedRectangle(thumb.toFloat(), 2.0f);
}
} // namespace omnitube::ui
