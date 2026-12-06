#include "ui/OmniLookAndFeel.h"

namespace omnitube::ui
{
OmniLookAndFeel::OmniLookAndFeel()
{
    setColour(juce::ResizableWindow::backgroundColourId, colors::kBackground);
    setColour(juce::Label::textColourId, colors::kTextPrimary);
    setColour(juce::TextButton::buttonColourId, colors::kPanel);
    setColour(juce::TextButton::buttonOnColourId, colors::kAmber);
    setColour(juce::TextButton::textColourOffId, colors::kTextPrimary);
    setColour(juce::TextButton::textColourOnId, colors::kBackground);
    setColour(juce::Slider::thumbColourId, colors::kAmber);
    setColour(juce::Slider::trackColourId, colors::kCopper);
    setColour(juce::Slider::backgroundColourId, colors::kPanelBorder);
}
} // namespace omnitube::ui
