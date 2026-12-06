#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace omnitube::ui
{
namespace colors
{
inline const juce::Colour kBackground     { 0xff121417 };
inline const juce::Colour kPanel          { 0xff1b1e23 };
inline const juce::Colour kPanelBorder    { 0xff2c313a };
inline const juce::Colour kTextPrimary    { 0xffeceff4 };
inline const juce::Colour kTextSecondary  { 0xff9aa3b2 };
inline const juce::Colour kAmber          { 0xffe59a28 };
inline const juce::Colour kCopper         { 0xffc66b3d };
inline const juce::Colour kOkGreen        { 0xff34b37a };
inline const juce::Colour kErrorRed       { 0xffe04848 };
} // namespace colors

class OmniLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    OmniLookAndFeel();
};
} // namespace omnitube::ui
