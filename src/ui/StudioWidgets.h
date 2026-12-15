#pragma once

#include "ui/DesignSystem.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <vector>

namespace omnitube::ui
{
// Crisp vector icon paths (100% original juce::Path, zero emojis, zero external assets — REDESIGN_SPEC.md §8.2)
enum class StudioIconType
{
    rig,
    sounds,
    tuner,
    home,
    practice,
    tonelab,
    studio,
    settings,
    tabs,
    mute,
    bypass,
    audio,
    plugin,
    metronome,
    inspector,
    collapse
};

[[nodiscard]] juce::Path createStudioIconPath(StudioIconType type);

// Original OmniTube 5 forged guitar-pick emblem (matches assets/omnitube5.ico & assets/omnitube5_logo.png)
void drawOmniTubePickLogo(juce::Graphics& g, juce::Rectangle<float> bounds);
[[nodiscard]] juce::Image createOmniTubeAppIconImage(int sizePx);

// Compact top-left brand badge (pick emblem + OMNITUBE 5 wordmark)
class OmniBrandWidget final : public juce::Component
{
public:
    void paint(juce::Graphics& g) override;
};

// Real-time segmented LED audio meter with peak-hold and clickable CLIP latch (§8.3, §9.5)
class LevelMeterWidget final : public juce::Component,
                               public juce::SettableTooltipClient
{
public:
    explicit LevelMeterWidget(const juce::String& channelLabel);

    void updateLevel(float rmsLinear, float peakLinear, bool clipped);
    void resetClip();

    void paint(juce::Graphics& g) override;
    void mouseDown(const juce::MouseEvent&) override;

    std::function<void()> onClipResetClicked;

private:
    juce::String labelText;
    float currentRmsDb = -90.0f;
    float currentPeakDb = -90.0f;
    float peakHoldDb = -90.0f;
    int peakHoldFrames = 0;
    bool isClipped = false;
    float lastPaintedPeakDb = -120.0f;
    bool lastPaintedClip = false;
};

// Tactile studio rotary knob with copper value arc & tabular Cascadia Mono readout (§8.3, §10.2)
class StudioKnob final : public juce::Component,
                         public juce::SettableTooltipClient
{
public:
    StudioKnob(const juce::String& titleText,
               double minVal,
               double maxVal,
               double step,
               double defaultVal,
               const juce::String& suffixText = {});

    void setValue(double val, juce::NotificationType notif = juce::dontSendNotification);
    [[nodiscard]] double getValue() const noexcept { return slider.getValue(); }
    void setCustomValueFormatter(std::function<juce::String(double)> formatter);

    void resized() override;
    void paint(juce::Graphics& g) override;

    std::function<void(double)> onValueChanged;

private:
    void refreshReadout();

    juce::String title;
    juce::String suffix;
    juce::Slider slider;
    juce::Label valueLabel;
    std::function<juce::String(double)> customFormatter;
};

// Compact status pill with semantic dot/symbol + text (never relies on color alone — §7, §11.4)
class StatusPill final : public juce::Component,
                         public juce::SettableTooltipClient
{
public:
    enum class State { neutral, ok, warning, error, info };

    StatusPill(const juce::String& initialText, StudioIconType iconType = StudioIconType::audio);

    void setStatus(const juce::String& text, State newState, const juce::String& tooltipText = {});
    void setClickable(bool shouldBeClickable);

    void paint(juce::Graphics& g) override;
    void mouseEnter(const juce::MouseEvent&) override;
    void mouseExit(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;

    std::function<void()> onClick;

private:
    juce::String text;
    juce::String lastTooltip;
    State state = State::neutral;
    StudioIconType icon;
    bool clickable = false;
    bool hovered = false;
};

// Real signal-chain visualizer for Rig: [DI CH X] -> [AmpliTube 5 VST3] -> [Stereo Out] (§10.2)
// Strictly represents real active audio routing — zero invented pedals or amps.
class SignalChainWidget final : public juce::Component
{
public:
    struct ChainState
    {
        juce::String inputLabel { "DI CH 1" };
        float diPeakDb = -90.0f;
        bool pluginLoaded = false;
        bool pluginBypassed = false;
        juce::String pluginName { "AmpliTube 5 VST3" };
        juce::String pluginVersion;
        int pluginLatencySamples = 0;
        juce::String activeSceneName { "Ninguna" };
        bool emergencyMuted = true;
        bool softwareMonitoring = true;
        float outPeakDb = -90.0f;
    };

    void setState(const ChainState& newState);

    void paint(juce::Graphics& g) override;
    void mouseUp(const juce::MouseEvent& event) override;

    std::function<void()> onInputBlockClicked;
    std::function<void()> onPluginBlockClicked;
    std::function<void()> onOutputBlockClicked;

private:
    ChainState state;
    juce::Rectangle<int> inputRect;
    juce::Rectangle<int> pluginRect;
    juce::Rectangle<int> outputRect;
};

// Compact left navigation sidebar with vector icons & copper active bar (§9.2)
class SidebarNav final : public juce::Component,
                         public juce::SettableTooltipClient
{
public:
    struct NavItem
    {
        juce::String label;
        juce::String shortcutHint;
        StudioIconType icon;
    };

    SidebarNav();

    void setItems(const std::vector<NavItem>& newItems);
    void setSelectedIndex(int index);
    [[nodiscard]] int getSelectedIndex() const noexcept { return selectedIndex; }

    void setCollapsed(bool shouldCollapse);
    [[nodiscard]] bool isCollapsed() const noexcept { return collapsed; }

    void paint(juce::Graphics& g) override;
    void mouseMove(const juce::MouseEvent& e) override;
    void mouseExit(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent& e) override;

    std::function<void(int)> onModuleSelected;
    std::function<void(bool)> onCollapseToggled;

private:
    int hitTestRow(int y) const;

    std::vector<NavItem> items;
    int selectedIndex = 0;
    int hoveredIndex = -1;
    bool collapsed = false;
    bool collapseBtnHovered = false;
    juce::Rectangle<int> collapseButtonBounds;
};
} // namespace omnitube::ui
