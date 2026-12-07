#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace omnitube::ui::ds
{
// Slate & Copper Studio Workstation Design Tokens (REDESIGN_SPEC.md §7, §8, ADR-0003)
namespace color
{
inline const juce::Colour kBgMain          { 0xff181a1b }; // Primary workspace canvas
inline const juce::Colour kBgInset         { 0xff131516 }; // Recessed meters, displays, waveforms
inline const juce::Colour kBgPanel         { 0xff232627 }; // Panels, sidebar, inspector, bottom strip
inline const juce::Colour kBgToolbar       { 0xff2d3031 }; // Top utility bar & section headers
inline const juce::Colour kBgElevated      { 0xff35393a }; // Interactive buttons, combos, raised controls
inline const juce::Colour kBgElevatedHover { 0xff3f4446 }; // Hover state on raised controls

inline const juce::Colour kBorder          { 0xff3c4142 }; // Primary 1 px hairline divider
inline const juce::Colour kBorderSubtle    { 0xff2c3031 }; // Subtle inner divider
inline const juce::Colour kBorderFocus     { 0xffc18b59 }; // Keyboard focus & active accent rim

inline const juce::Colour kTextPrimary     { 0xffe1e3df }; // High-contrast readable primary ink
inline const juce::Colour kTextSecondary   { 0xffa0a7a5 }; // Secondary labels & metadata
inline const juce::Colour kTextMuted       { 0xff707775 }; // Disabled & subtle ticks

inline const juce::Colour kAccentCopper    { 0xffc18b59 }; // Signature copper accent
inline const juce::Colour kAccentCopperHi  { 0xffd59f6d }; // Active hover copper
inline const juce::Colour kSelection       { 0xff504236 }; // Warm selected row / active tab fill

inline const juce::Colour kOkGreen         { 0xff86a878 }; // Semantic OK / in-tune / healthy signal
inline const juce::Colour kWarnAmber       { 0xffd4b16a }; // Semantic warning / headroom / caution
inline const juce::Colour kErrorRed        { 0xffc46d65 }; // Semantic error / clip / emergency mute
inline const juce::Colour kInfoBlue        { 0xff7296b1 }; // Technical info / secondary signal trace
} // namespace color

namespace metrics
{
inline constexpr float kRadius        = 3.0f; // Crisp desktop workstation corner radius (zero pills)
inline constexpr float kBorderWidth   = 1.0f;
inline constexpr int   kPadXs         = 4;
inline constexpr int   kPadSm         = 8;
inline constexpr int   kPadMd         = 12;
inline constexpr int   kPadLg         = 16;

inline constexpr int   kTopBarH       = 38;
inline constexpr int   kBottomBarH    = 52;
inline constexpr int   kSidebarW      = 186;
inline constexpr int   kSidebarSlimW  = 54;
inline constexpr int   kInspectorW    = 292;
} // namespace metrics

inline juce::Font uiFont(float sizePt, bool bold = false)
{
    return juce::Font(juce::FontOptions(bold ? "Segoe UI Semibold" : "Segoe UI",
                                        sizePt,
                                        bold ? juce::Font::bold : juce::Font::plain));
}

inline juce::Font monoFont(float sizePt, bool bold = false)
{
    return juce::Font(juce::FontOptions("Cascadia Mono",
                                        sizePt,
                                        bold ? juce::Font::bold : juce::Font::plain));
}
} // namespace omnitube::ui::ds
