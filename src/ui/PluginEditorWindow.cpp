#include "ui/PluginEditorWindow.h"
#include "ui/OmniLookAndFeel.h"

namespace omnitube::ui
{
PluginEditorWindow::PluginEditorWindow(const juce::String& title,
                                       juce::AudioProcessorEditor* editor,
                                       std::function<void()> onCloseRequested)
    : DocumentWindow(title,
                     colors::kBackground,
                     DocumentWindow::minimiseButton | DocumentWindow::closeButton),
      closeCallback(std::move(onCloseRequested))
{
    setUsingNativeTitleBar(true);

    if (editor != nullptr)
    {
        setContentOwned(editor, true);
        setResizable(editor->isResizable(), false);
        if (auto* constrainer = editor->getConstrainer())
            setConstrainer(constrainer);
    }

    centreWithSize(getWidth(), getHeight());
    setVisible(true);
    toFront(true);
}

PluginEditorWindow::~PluginEditorWindow()
{
    clearContentComponent();
}

void PluginEditorWindow::closeButtonPressed()
{
    if (closeCallback)
        closeCallback();
    else
        setVisible(false);
}
} // namespace omnitube::ui
