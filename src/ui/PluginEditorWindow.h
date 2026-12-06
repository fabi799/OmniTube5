#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>

namespace omnitube::ui
{
// Resizable native window hosting the official VST3 AudioProcessorEditor (e.g. AmpliTube 5).
// IMPORTANT: Owner MUST destroy this window BEFORE unloading the AudioPluginInstance.
class PluginEditorWindow final : public juce::DocumentWindow
{
public:
    PluginEditorWindow(const juce::String& title,
                       juce::AudioProcessorEditor* editor,
                       std::function<void()> onCloseRequested);
    ~PluginEditorWindow() override;

    void closeButtonPressed() override;

private:
    std::function<void()> closeCallback;
};
} // namespace omnitube::ui
